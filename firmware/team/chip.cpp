// One chip = one team.
// Both chips calculate the whole match. Ten times a second they swap what their
// five players want to do, by ESP-NOW radio (no router needed). Neither chip
// moves on until it has the other's message, so nobody gets a head start.
//
// A live match needs only a little of the chip's time. The rest goes to the
// learner, which plays practice matches in the background (see core/learner.h).
// Better brains are saved in flash and sent to the rival, who studies them.
//
// The C6 also shows the match live: on its own Wi-Fi network, and over Bluetooth.
#pragma GCC optimize("O3")
#include <Arduino.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_random.h>
#include <esp_wifi.h>

#include "core/learner.h"
#include "page.h"
#if CONFIG_IDF_TARGET_ESP32C6
#include "bluetooth.h"
#endif

#if CONFIG_IDF_TARGET_ESP32C3
#include "brains/c3.h"
#include "brains/c6.h"
constexpr int ME = 0;
static const cf::Brain &FACTORY = BRAIN_C3, &FACTORY_RIVAL = BRAIN_C6;
#elif CONFIG_IDF_TARGET_ESP32C6
#include "brains/c3.h"
#include "brains/c6.h"
constexpr int ME = 1;
static const cf::Brain &FACTORY = BRAIN_C6, &FACTORY_RIVAL = BRAIN_C3;
#else
#error "This sketch is for an ESP32-C3 or an ESP32-C6"
#endif

using namespace cf;

constexpr uint32_t MAGIC = 0x43463038;  // change when the messages or rules change
constexpr uint32_t RULES = 0x43463038;  // change when the rules change: ERASES learned brains
constexpr bool HOST = ME == 1;          // this chip serves the live page
constexpr const char* WIFI_NAME = "ChipFootball";
#if __has_include("wifi_password.h")
#include "wifi_password.h"  // yours, never committed: #define CF_WIFI_PASSWORD "at least 8 characters"
#else
#define CF_WIFI_PASSWORD "change-me-please"
#endif
constexpr const char* WIFI_PASSWORD = CF_WIFI_PASSWORD;
constexpr int CHANNEL = 1;
constexpr int TURN_MS = 1000 * TICKS_PER_DECISION / TICKS_PER_SEC;
constexpr int RESEND_MS = 20;
constexpr int LOST_MS = 3000;       // rival silent this long: look for it again
constexpr int FULL_TIME_MS = 8000;  // pause between matches
constexpr uint32_t LAST_TURN = MATCH_TICKS / TICKS_PER_DECISION;

enum Kind : uint8_t { HELLO, PLAY };

// Every message repeats the last four turns, so a lost one does no harm.
struct __attribute__((packed)) Packet {
  uint32_t magic;
  uint8_t kind, team;
  uint32_t nonce;     // random number picked by the sender for this match
  uint32_t heard;     // the rival's number, or 0 if not heard yet
  uint32_t turn;      // turn of act[0]; act[1] is the turn before, and so on
  uint32_t hashTurn;  // the sender's match at this turn...
  uint32_t hash;      // ...summarised as one number
  TeamAction act[4];
};
static_assert(sizeof(Packet) <= ESP_NOW_MAX_DATA_LEN, "message too long for ESP-NOW");

// Small memory of recent turns, indexed by turn number.
template <class T, int SIZE>
struct Recent {
  T value[SIZE];
  uint32_t turn[SIZE];
  void clear() {
    for (uint32_t& t : turn) t = UINT32_MAX;
  }
  void put(uint32_t t, const T& v) {
    value[t % SIZE] = v;
    turn[t % SIZE] = t;
  }
  const T* get(uint32_t t) const { return turn[t % SIZE] == t ? &value[t % SIZE] : nullptr; }
};

// What a chip has done since its teams were installed. Survives power cuts.
struct Career {
  uint32_t practice, exams, passed, won, drawn, lost;
  uint32_t games() const { return won + drawn + lost; }
};

// A brain is too long for one message, so it travels in pieces.
constexpr int PIECES = 5, PIECE = (sizeof(Brain) + PIECES - 1) / PIECES;
struct __attribute__((packed)) BrainPacket {
  uint32_t magic;
  uint8_t team, piece;
  uint32_t check;  // hash of the whole brain
  Career career;
  uint16_t version;
  uint8_t resting;
  uint8_t data[PIECE];
};
static_assert(sizeof(BrainPacket) <= ESP_NOW_MAX_DATA_LEN && sizeof(BrainPacket) != sizeof(Packet), "bad size");

static uint32_t hashBrain(const Brain& b) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < sizeof b; i++) h = (h ^ ((const uint8_t*)&b)[i]) * 16777619u;
  return h;
}

static uint32_t learnerMatches(), learnerExams(), learnerPassed();
static Brain playing;        // the brain used in the live match
static Brain latest;         // newest champion; plays from the next kick-off
static Brain rivalBrain;     // newest brain received from the rival
static uint32_t version, rivalCheck;
static Career before;             // up to the last restart
static uint32_t won, drawn, lost;  // since the last restart
static Career rivalCareer;
static uint16_t rivalVersion;
static bool rivalResting;
static Career career() {
  return {before.practice + learnerMatches(), before.exams + learnerExams(), before.passed + learnerPassed(),
          before.won + won, before.drawn + drawn, before.lost + lost};
}
static bool rivalIsNew;
static volatile bool resting;
static SemaphoreHandle_t brainLock;
static Learner learner;
static uint32_t learnerMatches() { return learner.matches; }
static uint32_t learnerExams() { return learner.exams; }
static uint32_t learnerPassed() { return learner.promotions; }
static Preferences flash;
static QueueHandle_t brainInbox;

static enum { LOBBY, PLAYING, FULL_TIME } state = LOBBY;
static Match match;
static uint32_t seed, turn, myNonce, rivalNonce;
static Recent<TeamAction, 8> mine, theirs;
static Recent<uint32_t, 8> myHash, theirHash;
static uint32_t nextTurnAt, lastSend, lastHeard, fullTimeAt, goalAt;
static int goalTeam;
static QueueHandle_t inbox;
// What the live page needs: the last few seconds, and every event so far.
constexpr int FRAMES = 64, FRAME_SIZE = 2 * PLAYERS + 5, MAX_EVENTS = 700;
static int16_t frames[HOST ? FRAMES : 1][FRAME_SIZE];
struct ShownEvent {
  int16_t tick;
  int8_t type, player, other;
  uint8_t score[2];
};
static ShownEvent shownEvents[HOST ? MAX_EVENTS : 1];
static int shownCount;
static uint32_t shownSeed, shownTurn;
static uint8_t recentResults[10][2];
static int recentCount;
static SemaphoreHandle_t showLock;

static const uint8_t EVERYONE[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

// Measurements, printed once a second.
static uint32_t thinkMax, thinkSum, thinkCount, received, lateTurns, waitMax;

static void onReceive(const esp_now_recv_info_t*, const uint8_t* data, int len) {
  if (len == sizeof(BrainPacket)) {
    BrainPacket b;
    memcpy(&b, data, sizeof b);
    if (b.magic == MAGIC && b.team == 1 - ME) xQueueSend(brainInbox, &b, 0);
    return;
  }
  if (len != sizeof(Packet)) return;
  Packet p;
  memcpy(&p, data, sizeof p);
  if (p.magic == MAGIC && p.team == 1 - ME) xQueueSend(inbox, &p, 0);
}

static void send() {
  Packet p = {};
  p.magic = MAGIC;
  p.team = ME;
  p.nonce = myNonce;
  p.heard = rivalNonce;
  p.kind = state == LOBBY ? HELLO : PLAY;
  if (state != LOBBY) {
    p.turn = state == PLAYING ? turn + 1 : LAST_TURN;
    for (uint32_t i = 0; i < 4 && i <= p.turn; i++)
      if (const TeamAction* a = mine.get(p.turn - i)) p.act[i] = *a;
    p.hashTurn = turn;
    if (const uint32_t* h = myHash.get(turn)) p.hash = *h;
  }
  esp_now_send(EVERYONE, (const uint8_t*)&p, sizeof p);
  lastSend = millis();
}

static void enterLobby(const char* why) {
  state = LOBBY;
  do myNonce = esp_random();
  while (myNonce == 0);
  rivalNonce = 0;
  Serial.printf("I,%s\n", why);
}

// Remember this moment of the match, decide the next move and send it.
static void startTurn() {
  myHash.put(turn, hashMatch(match));
  uint32_t t0 = micros();
  mine.put(turn + 1, think(lookFrom(match, ME), playing));
  uint32_t took = micros() - t0;
  thinkSum += took;
  thinkCount++;
  if (took > thinkMax) thinkMax = took;
  send();
}

static void show();
static void broadcast();

// T = one moment of the match, for the viewer. Positions in cm.
static void report() {
  show();
  broadcast();
  char line[240];
  int n = snprintf(line, sizeof line, "T,%lu,%ld,%08lx,%ld,%ld", (unsigned long)seed, (long)match.tick,
                   (unsigned long)hashMatch(match), (long)match.score[0], (long)match.score[1]);
  for (const Player& p : match.pl)
    n += snprintf(line + n, sizeof line - n, ",%ld,%ld", (long)p.pos.x / 10, (long)p.pos.y / 10);
  snprintf(line + n, sizeof line - n, ",%ld,%ld,%ld,%ld,%ld", (long)match.ball.x / 10, (long)match.ball.y / 10,
           (long)match.owner, (long)match.z / 10, (long)match.hands);
  Serial.println(line);
}

// Sends one piece of our newest brain. Repeats for ever, so none gets lost.
static void sendBrainPiece() {
  static uint8_t piece;
  BrainPacket b = {};
  b.magic = MAGIC;
  b.team = ME;
  b.piece = piece;
  b.career = career();
  b.version = version;
  b.resting = resting;
  xSemaphoreTake(brainLock, portMAX_DELAY);
  b.check = hashBrain(latest);
  size_t from = piece * PIECE;
  memcpy(b.data, (const uint8_t*)&latest + from, min((size_t)PIECE, sizeof(Brain) - from));
  xSemaphoreGive(brainLock);
  esp_now_send(EVERYONE, (const uint8_t*)&b, sizeof b);
  piece = (piece + 1) % PIECES;
}

static void receiveBrainPiece(const BrainPacket& b) {
  static Brain incoming;
  static uint32_t check, have;
  rivalCareer = b.career;
  rivalVersion = b.version;
  rivalResting = b.resting;
  // Both chips count the same derby. If the rival remembers more matches than
  // we do (we lost power before saving), take its count.
  if (state == PLAYING && turn > 100 && rivalCareer.games() > career().games()) {
    before.won = rivalCareer.lost, before.drawn = rivalCareer.drawn, before.lost = rivalCareer.won;
    won = drawn = lost = 0;
  }
  if (b.check == rivalCheck || b.piece >= PIECES) return;
  if (b.check != check) check = b.check, have = 0;
  size_t from = b.piece * PIECE;
  memcpy((uint8_t*)&incoming + from, b.data, min((size_t)PIECE, sizeof(Brain) - from));
  have |= 1u << b.piece;
  if (have != (1u << PIECES) - 1) return;
  have = 0;
  if (hashBrain(incoming) != check) return;
  xSemaphoreTake(brainLock, portMAX_DELAY);
  rivalBrain = incoming;
  rivalIsNew = true;
  xSemaphoreGive(brainLock);
  rivalCheck = check;
  Serial.println("I,studying the rival's new brain");
}

static void saveCareer() {
  Career c = career();
  flash.putBytes("career", &c, sizeof c);
}

// Runs for ever in the time the live match leaves free.
static void learnForever(void*) {
  for (;;) {
    while (resting) vTaskDelay(pdMS_TO_TICKS(500));
    bool better = learner.update();
    xSemaphoreTake(brainLock, portMAX_DELAY);
    if (better) {
      latest = learner.champion;
      version++;
    }
    if (rivalIsNew) learner.rival = rivalBrain, rivalIsNew = false;
    xSemaphoreGive(brainLock);
    if (better) {
      flash.putBytes("brain", &learner.champion, sizeof(Brain));
      flash.putUInt("version", version);
    }
    saveCareer();
  }
}

// A favourite who keeps winning rests, so that the underdog can catch up.
static void remember(int us, int them) {
  static uint8_t points[20];
  static int games;
  (us > them ? won : us == them ? drawn : lost)++;
  points[games++ % 20] = us > them ? 2 : (us == them ? 1 : 0);
  int n = min(games, 20), sum = 0;
  for (int i = 0; i < n; i++) sum += points[i];
  resting = n >= 10 && sum * 100 > 2 * n * 65;
  saveCareer();
}

// B = the brain used in this match, so the laptop can replay it exactly.
static void reportBrain() {
  static const char* hex = "0123456789abcdef";
  static char text[2 * sizeof(Brain) + 1];
  for (size_t i = 0; i < sizeof(Brain); i++) {
    uint8_t v = ((const uint8_t*)&playing)[i];
    text[2 * i] = hex[v >> 4];
    text[2 * i + 1] = hex[v & 15];
  }
  Serial.printf("B,%lu,%d,", (unsigned long)seed, ME);
  Serial.println(text);
}

static void kickOff() {
  xSemaphoreTake(brainLock, portMAX_DELAY);
  playing = latest;
  xSemaphoreGive(brainLock);
  // Both chips mix the two random numbers the same way, so both get this seed.
  uint32_t c3 = ME == 0 ? myNonce : rivalNonce, c6 = ME == 0 ? rivalNonce : myNonce;
  seed = (c3 * 2654435761u) ^ (c6 * 40503u + 0x5bd1e995u);
  startMatch(match, seed);
  turn = 0;
  mine.clear(), theirs.clear(), myHash.clear(), theirHash.clear();
  mine.put(0, TeamAction{});
  theirs.put(0, TeamAction{});
  state = PLAYING;
  lastHeard = millis();
  nextTurnAt = millis() + 1000;
  Serial.printf("I,kick-off\n");
  startTurn();
  reportBrain();
  report();
}

static void show() {
  if (!HOST) return;
  xSemaphoreTake(showLock, portMAX_DELAY);
  if (shownSeed != seed || turn == 0) shownSeed = seed, shownCount = 0;
  int16_t* f = frames[turn % FRAMES];
  for (const Player& p : match.pl) *f++ = p.pos.x / 10, *f++ = p.pos.y / 10;
  *f++ = match.ball.x / 10, *f++ = match.ball.y / 10, *f++ = match.owner, *f++ = match.z / 10, *f = match.hands;
  shownTurn = turn;
  xSemaphoreGive(showLock);
}

static void showEvent(const Event& e) {
  if (!HOST || shownCount >= MAX_EVENTS) return;
  xSemaphoreTake(showLock, portMAX_DELAY);
  shownEvents[shownCount++] = {(int16_t)match.tick, (int8_t)e.type, e.player, e.other,
                               {(uint8_t)match.score[0], (uint8_t)match.score[1]}};
  xSemaphoreGive(showLock);
}

#if CONFIG_IDF_TARGET_ESP32C6
// One moment for Bluetooth watchers: the positions, and the last few events
// every time, so a lost message loses no goal. Read by tools/bluetooth.py.
static void broadcast() {
  static struct __attribute__((packed)) {
    uint32_t seed, hash;
    uint16_t tick, firstEvent;
    uint8_t score[2];
    int16_t frame[FRAME_SIZE];
    ShownEvent events[10];
  } m;
  static_assert(sizeof(ShownEvent) == 8 && sizeof m == 144, "tools/bluetooth.py expects this size");
  if (!air::watchers || state == LOBBY) return;
  m.seed = seed, m.hash = hashMatch(match), m.tick = match.tick;
  m.score[0] = match.score[0], m.score[1] = match.score[1];
  xSemaphoreTake(showLock, portMAX_DELAY);
  int n = min(shownCount, 10);
  m.firstEvent = shownCount - n;
  memcpy(m.frame, frames[turn % FRAMES], sizeof m.frame);
  memcpy(m.events, shownEvents + shownCount - n, n * sizeof(ShownEvent));
  xSemaphoreGive(showLock);
  air::send(&m, sizeof m - (10 - n) * sizeof(ShownEvent));
}
#else
static void broadcast() {}
#endif

static bool agree(uint32_t t) {
  const uint32_t *a = myHash.get(t), *b = theirHash.get(t);
  if (!a || !b || *a == *b) return true;
  Serial.printf("X,%lu,%lu,%08lx,%08lx\n", (unsigned long)seed, (unsigned long)t, (unsigned long)*a, (unsigned long)*b);
  enterLobby("the two matches differ");
  return false;
}

static void handle(const Packet& p) {
  received++;
  if (state == LOBBY) {
    rivalNonce = p.nonce;
    // Start once the rival has heard my number too.
    if (p.heard == myNonce) kickOff();
    if (state == LOBBY || p.kind == HELLO) return;
  }
  if (p.nonce != rivalNonce) {
    // The rival restarted or is ready for the next match.
    if (p.kind == HELLO) {
      enterLobby("rival is ready for a new match");
      rivalNonce = p.nonce;
    }
    return;
  }
  lastHeard = millis();
  if (p.kind != PLAY || p.heard != myNonce) return;
  for (uint32_t i = 0; i < 4 && i <= p.turn; i++) {
    uint32_t t = p.turn - i;
    if (t >= turn && t <= turn + 2 && !theirs.get(t)) theirs.put(t, p.act[i]);
  }
  theirHash.put(p.hashTurn, p.hash);
  agree(p.hashTurn);
}

static void playTurn() {
  const TeamAction* rival = theirs.get(turn);
  uint32_t late = millis() - nextTurnAt;
  if (!rival) return;  // not here yet: wait, and keep resending ours
  if (late > 5) lateTurns++;
  if (late > waitMax) waitMax = late;
  const TeamAction a = *mine.get(turn), b = *rival;

  Events ev;
  for (int i = 0; i < TICKS_PER_DECISION; i++) {
    ME == 0 ? step(match, a, b, ev) : step(match, b, a, ev);
    for (int k = 0; k < ev.n; k++) {
      const Event& e = ev.e[k];
      showEvent(e);
      Serial.printf("E,%ld,%d,%d,%d,%ld,%ld\n", (long)match.tick, e.type, e.player, e.other, (long)match.score[0],
                    (long)match.score[1]);
    }
  }
  static int32_t seen[2];
  if (match.tick <= TICKS_PER_DECISION) seen[0] = seen[1] = 0;
  for (int t = 0; t < 2; t++)
    if (match.score[t] != seen[t]) {
      seen[t] = match.score[t];
      goalTeam = t;
      goalAt = millis();
    }

  turn++;
  nextTurnAt += TURN_MS;
  if (late > 3 * TURN_MS) nextTurnAt = millis() + TURN_MS;  // don't rush to catch up
  if (finished(match)) {
    myHash.put(turn, hashMatch(match));
    state = FULL_TIME;
    fullTimeAt = millis();
    send();
    report();
    reportBrain();  // again, for a laptop that joined after kick-off
    Serial.printf("R,%lu,%08lx,%ld,%ld\n", (unsigned long)seed, (unsigned long)hashMatch(match), (long)match.score[0],
                  (long)match.score[1]);
    remember(match.score[ME], match.score[1 - ME]);
    if (HOST) {
      xSemaphoreTake(showLock, portMAX_DELAY);
      memmove(recentResults[1], recentResults[0], sizeof recentResults - sizeof recentResults[0]);
      recentResults[0][0] = match.score[0], recentResults[0][1] = match.score[1];
      if (recentCount < 10) recentCount++;
      xSemaphoreGive(showLock);
    }
  } else {
    startTurn();
    report();
  }
  agree(turn);
}

// The board's light: dim in your team's colour, flashing when anyone scores.
static void light() {
#ifdef RGB_BUILTIN
  static uint32_t shown = 1;
  static const uint8_t COLOR[2][3] = {{60, 30, 0}, {0, 30, 60}};
  bool flashing = goalAt && millis() - goalAt < 2000;
  uint32_t look = flashing ? 10 + goalTeam * 2 + millis() / 120 % 2 : (state == LOBBY ? 2 : 3);
  if (look == shown) return;
  shown = look;
  const uint8_t* c = COLOR[flashing ? goalTeam : ME];
  int level = flashing ? (look % 2 ? 0 : 4) : (state == LOBBY ? 0 : 1);
  rgbLedWrite(RGB_BUILTIN, c[0] * level / 4, c[1] * level / 4, c[2] * level / 4);
#endif
}

// The live page. A browser asks "what is new since frame f and event e?".
static WebServer web(80);

static void answerLive() {
  static char out[11000];  // only used by the web task
  uint32_t f = web.arg("f").toInt();
  int e = web.arg("e").toInt(), n = 0;
  auto add = [&n](const char* format, auto... values) {
    if (n < (int)sizeof out) n += snprintf(out + n, sizeof out - n, format, values...);
  };
  auto addTeam = [&add](const Career& c, uint32_t v, bool rests) {
    add("{\"won\":%lu,\"drawn\":%lu,\"lost\":%lu,\"practice\":%lu,\"exams\":%lu,\"passed\":%lu,\"version\":%lu,\"resting\":%d}",
        (unsigned long)c.won, (unsigned long)c.drawn, (unsigned long)c.lost, (unsigned long)c.practice,
        (unsigned long)c.exams, (unsigned long)c.passed, (unsigned long)v, (int)rests);
  };
  xSemaphoreTake(showLock, portMAX_DELAY);
  if (strtoul(web.arg("seed").c_str(), nullptr, 10) != shownSeed) f = 0, e = 0;
  uint32_t oldest = shownTurn >= FRAMES ? shownTurn - FRAMES + 1 : 0;
  if (f < oldest) f = oldest;
  e = constrain(e, 0, shownCount);
  add("{\"seed\":%lu,\"first\":%lu,\"frames\":[", (unsigned long)shownSeed, (unsigned long)f);
  for (uint32_t t = f; shownSeed && t <= shownTurn && t < f + 40; t++) {
    add(t == f ? "[" : ",[");
    for (int i = 0; i < FRAME_SIZE; i++) add(i ? ",%d" : "%d", frames[t % FRAMES][i]);
    add("]");
  }
  add("],\"events\":[");
  for (int i = e; i < shownCount && i < e + 60; i++) {
    const ShownEvent& s = shownEvents[i];
    add("%s[%d,%d,%d,%d,%d,%d]", i == e ? "" : ",", s.tick, s.type, s.player, s.other, s.score[0], s.score[1]);
  }
  add("],\"results\":[");
  for (int i = 0; i < recentCount; i++) add("%s[%d,%d]", i ? "," : "", recentResults[i][0], recentResults[i][1]);
  xSemaphoreGive(showLock);
  add("],\"teams\":[");
  addTeam(rivalCareer, rivalVersion, rivalResting);
  add(",");
  addTeam(career(), version, resting);
  add("]}");
  web.sendHeader("Cache-Control", "no-store");
  if (n >= (int)sizeof out) web.send(500, "text/plain", "too long");
  else web.send(200, "application/json", out);
}

static void serveForever(void*) {
  web.on("/", [] {
    web.sendHeader("Content-Encoding", "gzip");
    web.send_P(200, "text/html; charset=utf-8", (const char*)PAGE, sizeof PAGE);
  });
  web.on("/live", answerLive);
  web.onNotFound([] { web.send(404, "text/plain", "The match is at http://192.168.4.1/"); });
  web.begin();
  for (;;) {
    web.handleClient();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

#ifdef TEST_WEB  // the C3 visits the page while it plays, like a phone would
#include <HTTPClient.h>
static void visitForever(void*) {
  WiFi.begin(WIFI_NAME, WIFI_PASSWORD, CHANNEL);
  for (int visit = 0;; visit++) {
    vTaskDelay(pdMS_TO_TICKS(250));
    if (WiFi.status() != WL_CONNECTED) continue;
    HTTPClient http;
    http.begin(visit % 40 == 0 ? "http://192.168.4.1/" : "http://192.168.4.1/live?seed=0");
    uint32_t t0 = millis();
    int code = http.GET();
    String body = http.getString();
    if (visit % 40 < 2)
      Serial.printf("W,%d,%u,%lu,%s\n", code, body.length(), (unsigned long)(millis() - t0),
                    visit % 40 ? body.c_str() : "page");
    http.end();
  }
}
#endif

void setup() {
  Serial.setTxBufferSize(6000);
  Serial.begin(115200);
  inbox = xQueueCreate(8, sizeof(Packet));
  brainInbox = xQueueCreate(4, sizeof(BrainPacket));
  brainLock = xSemaphoreCreateMutex();

  // Use the saved brain, unless the laptop has installed different teams.
  flash.begin("football");
  uint32_t base = hashBrain(FACTORY) ^ RULES;
  latest = FACTORY;
  if (flash.getUInt("base") == base) {
    // There is no saved brain until the first exam is passed.
    if (flash.getBytes("brain", &latest, sizeof(Brain)) == sizeof(Brain)) version = flash.getUInt("version");
    else latest = FACTORY;
    flash.getBytes("career", &before, sizeof before);
  } else {
    flash.clear();
    flash.putUInt("base", base);
  }
  playing = latest;
  rivalBrain = FACTORY_RIVAL;
  rivalCheck = hashBrain(FACTORY_RIVAL);
  showLock = xSemaphoreCreateMutex();
  WiFi.persistent(false);
  WiFi.mode(HOST ? WIFI_AP_STA : WIFI_STA);
  WiFi.setSleep(HOST ? WIFI_PS_MIN_MODEM : WIFI_PS_NONE);  // Wi-Fi must leave Bluetooth some radio time
  if (HOST) WiFi.softAP(WIFI_NAME, WIFI_PASSWORD, CHANNEL);
  else esp_wifi_set_channel(CHANNEL, WIFI_SECOND_CHAN_NONE);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, EVERYONE, 6);
  peer.channel = CHANNEL;
  if (esp_now_init() != ESP_OK || esp_now_register_recv_cb(onReceive) != ESP_OK || esp_now_add_peer(&peer) != ESP_OK) {
    Serial.println("I,radio failed, restarting");
    delay(1000);
    ESP.restart();
  }
#if CONFIG_IDF_TARGET_ESP32C6
  air::begin();
#endif
  enterLobby("looking for the other team");

  LearnerSettings s;
  s.attack = ME == 0 ? 160 : 80;
  s.defence = ME == 0 ? 60 : 130;
#ifdef TEST_LEARNING  // every tiny exam passes: tests saving and sharing brains
  s.pairs = 2, s.updates = 1, s.examMatches = 2, s.passMark = -100000, s.finalMatches = 0;
#endif
  learner.begin(latest, rivalBrain, s, esp_random());
  // The learner uses every spare moment, so the idle task rarely runs. The
  // watchdog must not mistake that for a crash.
  disableCore0WDT();
  xTaskCreate(learnForever, "learner", 8192, nullptr, 1, nullptr);
  if (HOST) xTaskCreate(serveForever, "web", 8192, nullptr, 2, nullptr);
#ifdef TEST_WEB
  if (!HOST) xTaskCreate(visitForever, "visitor", 8192, nullptr, 2, nullptr);
#endif
}

void loop() {
  BrainPacket b;
  while (xQueueReceive(brainInbox, &b, 0) == pdTRUE) receiveBrainPiece(b);
  static uint32_t pieceAt;
  if (millis() - pieceAt >= 250) {
    pieceAt = millis();
    sendBrainPiece();
  }
  Packet p;
  while (xQueueReceive(inbox, &p, 0) == pdTRUE) handle(p);

  uint32_t now = millis();
  if (state == PLAYING) {
    if ((int32_t)(now - nextTurnAt) >= 0) playTurn();
    if (state == PLAYING && millis() - lastHeard > LOST_MS) enterLobby("lost the other team");
  }
  static uint32_t againAt;  // the final whistle, again, in case it got lost
  if (state == FULL_TIME && now - againAt > 1000) againAt = now, broadcast();
  if (state == FULL_TIME && now - fullTimeAt > FULL_TIME_MS) enterLobby("looking for the other team");
  if (millis() - lastSend >= (state == PLAYING ? RESEND_MS : 100)) send();
  light();

  static uint32_t statsAt;
  if (now - statsAt >= 1000) {
    statsAt = now;
    Serial.printf("S,%d,%lu,%lu,%lu,%lu,%lu,%lu\n", (int)state, (unsigned long)(thinkCount ? thinkSum / thinkCount : 0),
                  (unsigned long)thinkMax, (unsigned long)received, (unsigned long)lateTurns, (unsigned long)waitMax,
                  (unsigned long)ESP.getFreeHeap());
    // L = learning: practice matches, exams, passed, last exam's gain, version,
    // resting, then derby matches won, drawn and lost.
    Career c = career();
    Serial.printf("L,%lu,%lu,%lu,%ld,%lu,%d,%lu,%lu,%lu\n", (unsigned long)c.practice, (unsigned long)c.exams,
                  (unsigned long)c.passed, (long)learner.lastExam, (unsigned long)version, (int)resting,
                  (unsigned long)c.won, (unsigned long)c.drawn, (unsigned long)c.lost);
    thinkMax = thinkSum = thinkCount = received = lateTurns = waitMax = 0;
  }
  delay(1);
}
