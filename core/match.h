// Chip Football: rules and physics.
// Integer maths only, so every chip computes exactly the same match.
// Distances are millimetres. Speeds are millimetres per tick.
#pragma once
#include <stdint.h>

// On the chips, code normally runs from slow flash memory through a small cache.
// CF_HOT functions live in fast memory instead.
#if defined(ESP_PLATFORM)
#define CF_TEXT2(n) #n
#define CF_TEXT(n) CF_TEXT2(n)
#define CF_HOT inline __attribute__((section(".iram1." CF_TEXT(__COUNTER__))))
#else
#define CF_HOT inline
#endif

namespace cf {

constexpr int TEAM = 5;  // player 0 of each team is the keeper
constexpr int PLAYERS = 2 * TEAM;

constexpr int32_t PITCH_L = 40000;
constexpr int32_t PITCH_W = 20000;
constexpr int32_t GOAL_HALF = 1500;  // goal is 3 m wide

constexpr int TICKS_PER_SEC = 20;
constexpr int TICKS_PER_DECISION = 2;  // brains decide 10 times a second
constexpr int32_t HALF_TICKS = 120 * TICKS_PER_SEC;
constexpr int32_t MATCH_TICKS = 2 * HALF_TICKS;

constexpr int32_t RUN_SPEED = 300;      // 6 m/s
constexpr int32_t JOG_SPEED = 110;      // 2.2 m/s: faster than this is tiring
constexpr int TIRED_LOSS = 50;          // an exhausted player loses this % of his speed
constexpr int32_t RUN_ACCEL = 40;
constexpr int32_t KICK_SPEED = 1100;    // 22 m/s at full power
constexpr int32_t FAST_BALL = 700;      // above this the ball is hard to control
constexpr int32_t TACKLE_REACH = 1000;
constexpr int TACKLE_FRONT = 300;    // out of 1000, per tick in reach: from the goal side
constexpr int TACKLE_BEHIND = 40;  // the same, chasing from behind
constexpr int BLOCK_SHOT = 900;      // out of 1000: a body in the way stops a shot
constexpr int32_t SMOTHER_REACH = 1800;  // the same for keepers
constexpr int SMOTHER_CHANCE = 150;
constexpr int CARRY_SPEED = 75;     // % of full speed when running with the ball
constexpr int32_t KEEPER_REACH = 1250;
constexpr int CLOSE_SAVE = 600;          // out of 1000: keeper holds a shot from 4 m or less
constexpr int FAR_SAVE = 970;          // out of 1000: keeper holds a shot from 14 m or more
constexpr int CUT_PASS = 400;           // out of 1000: an opponent cuts out a moving pass
constexpr int32_t SHOT_RANGE = 16000;    // nobody shoots from further away
constexpr int32_t KEEPER_MAX_X = 6000;  // keepers stay near their own goal
constexpr int CONTROL_TICKS = 5;   // a player needs this long before kicking
constexpr int SETTLED_TICKS = 12;  // kicks get more accurate until this point
constexpr int GOAL_PAUSE = 5 * TICKS_PER_SEC;  // celebrate, then walk back
constexpr int WALK_BACK = 4 * TICKS_PER_SEC;
constexpr int KEEPER_HOLD = 3 * TICKS_PER_SEC;
// Season 5: the futsal rules (FIFA Futsal Laws of the Game 2025-26).
constexpr int FOUR_SECONDS = 4 * TICKS_PER_SEC;  // to take a restart, or for a keeper to release the ball
constexpr int32_t GRAVITY = 25;          // mm per tick, every tick
constexpr int32_t GOAL_HIGH = 2000;      // crossbar
constexpr int32_t KEEP_AWAY = 5000;      // opponents at a restart
constexpr int32_t AREA = 6000;           // penalty area: 6 m from the posts; penalty mark 6 m out
constexpr int32_t LONG_KICK = 10000;     // from the sixth foul of a half: 10 m mark, no wall
constexpr int FREE_FOULS = 5;
constexpr int32_t FOOT_HIGH = 500;       // up to here a ball is played as if it rolled
constexpr int32_t CHEST_HIGH = 1300;     // up to here it can be controlled or volleyed
constexpr int32_t HEAD_HIGH = 2150;      // up to here it can be headed, or caught by a keeper
constexpr int32_t HEADER_SPEED = 620;    // 12 m/s
constexpr int32_t THROW_SPEED = 800;     // 16 m/s: keepers throw
constexpr int FOUL_FRONT = 14;           // out of 1000, per tick of challenging
constexpr int FOUL_BEHIND = 42;
constexpr int FOUL_KEEPER = 16;
constexpr int POKED_AWAY = 350;         // out of 1000: a tackle knocks the ball loose
constexpr int PARRY = 350;              // out of 1000: a hard shot is pushed away, not held
constexpr int SET_UP = 14;               // ticks between reaching a dead ball and kicking it

struct Vec {
  int32_t x, y;
};
CF_HOT Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y}; }
CF_HOT Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }

CF_HOT int32_t clampi(int32_t v, int32_t lo, int32_t hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

// Whole-number square root, rounded down. This version runs on the chips.
// Square roots of 64-255, times 16: a first guess that is right to 1 in 200.
struct RootTable {
  uint8_t of[192];
  constexpr RootTable() : of() {
    for (int i = 0; i < 192; i++) {
      int r = 128;
      while (r < 255 && (r + 1) * (r + 1) <= (i + 64) * 256 + 128) r++;
      of[i] = (uint8_t)r;
    }
  }
};
constexpr RootTable ROOTS;

CF_HOT __attribute__((noinline)) int32_t isqrtChip(uint64_t n) {
  if (n == 0) return 0;
  if (n <= UINT32_MAX) {  // nearly always, and much faster on a 32-bit chip
    uint32_t a = (uint32_t)n;
    if (a < 65536) {  // small: one bit at a time
      uint32_t r = 0;
      for (uint32_t bit = 1u << 14; bit; bit >>= 2) {
        uint32_t t = r + bit;
        r >>= 1;
        if (a >= t) a -= t, r += bit;
      }
      return (int32_t)r;
    }
    // Guess from the table, improve once, then correct the last step.
    int shift = (24 - __builtin_clz(a) + 1) & ~1;
    uint32_t r = ((uint32_t)ROOTS.of[(a >> shift) - 64] << (shift / 2)) >> 4;
    r = (r + a / r) >> 1;
    if (r > 65535) r = 65535;
    while (r * r > a) r--;
    while (r < 65535 && (r + 1) * (r + 1) <= a) r++;
    return (int32_t)r;
  }
  uint64_t r = 0, bit = 1ULL << ((63 - __builtin_clzll(n)) & ~1);
  while (bit) {
    if (n >= r + bit) {
      n -= r + bit;
      r = (r >> 1) + bit;
    } else {
      r >>= 1;
    }
    bit >>= 2;
  }
  return (int32_t)r;
}

// The laptop has a fast square root in hardware. The result is corrected to be
// identical to the chip version (`make test` compares them).
CF_HOT int32_t isqrt(uint64_t n) {
#if defined(__x86_64__)
  uint64_t r = (uint64_t)__builtin_sqrt((double)n);
  while (r * r > n) r--;
  while ((r + 1) * (r + 1) <= n) r++;
  return (int32_t)r;
#else
  return isqrtChip(n);
#endif
}

CF_HOT int32_t length(Vec v) {
  return isqrt((uint64_t)((int64_t)v.x * v.x + (int64_t)v.y * v.y));
}
CF_HOT int32_t dist(Vec a, Vec b) { return length(a - b); }
// Squared distance: enough for comparing, and skips the slow square root.
CF_HOT int64_t dist2(Vec a, Vec b) {
  Vec d = a - b;
  return (int64_t)d.x * d.x + (int64_t)d.y * d.y;
}

CF_HOT Vec withLength(Vec v, int32_t len) {
  int32_t l = length(v);
  if (l == 0) return {0, 0};
  if (l <= 46340 && len >= 0 && len <= 46340) return {v.x * len / l, v.y * len / l};  // no 64-bit maths: slow on a chip
  return {(int32_t)((int64_t)v.x * len / l), (int32_t)((int64_t)v.y * len / l)};
}
CF_HOT Vec limitLength(Vec v, int32_t max) {
  return length(v) > max ? withLength(v, max) : v;
}

// Closest distance from point p to the line a-b. `along` is 0 at a, 1024 at b.
// part * 1024 / whole, for part < whole. Long division, ten bits: the chips have
// no 64-bit division.
CF_HOT int32_t share1024(int64_t part, int64_t whole) {
  if (whole > INT32_MAX) return (int32_t)(part * 1024 / whole);
  uint32_t left = (uint32_t)part, all = (uint32_t)whole, q = 0;
  for (int i = 0; i < 10; i++) {
    left <<= 1;
    q <<= 1;
    if (left >= all) left -= all, q++;
  }
  return (int32_t)q;
}
CF_HOT int64_t distToSegment2(Vec p, Vec a, Vec b, int32_t* along = nullptr) {
  Vec d = b - a, q = p - a;
  int64_t len2 = (int64_t)d.x * d.x + (int64_t)d.y * d.y;
  int64_t t = 0;
  if (len2 > 0) {
    t = (int64_t)q.x * d.x + (int64_t)q.y * d.y;
    t = t <= 0 ? 0 : (t >= len2 ? 1024 : share1024(t, len2));
  }
  if (along) *along = (int32_t)t;
  Vec c = {a.x + (int32_t)(d.x * t / 1024), a.y + (int32_t)(d.y * t / 1024)};
  return dist2(p, c);
}
CF_HOT int32_t distToSegment(Vec p, Vec a, Vec b, int32_t* along = nullptr) {
  return isqrt((uint64_t)distToSegment2(p, a, b, along));
}

CF_HOT uint32_t nextRandom(uint32_t& s) {
  s ^= s << 13;
  s ^= s >> 17;
  s ^= s << 5;
  return s;
}

// What one player wants to do. This is all that travels by radio.
struct PlayerAction {
  int8_t mx, my;  // run direction and effort, -127..127
  int8_t kx, ky;  // kick direction
  uint8_t power;  // 0 = don't kick
  uint8_t loft;   // upwards speed of the kick, in 2 mm per tick; 0 = along the floor
};
struct TeamAction {
  PlayerAction p[TEAM];
};
static_assert(sizeof(TeamAction) == 30, "radio message size changed");

struct Player {
  Vec pos, vel, face;
  int32_t cooldown;  // ticks until this player can touch the ball again
  int32_t tired;     // 0 = fresh, 1000 = exhausted
};

struct Match {
  Player pl[PLAYERS];
  Vec ball, ballVel;
  int32_t owner;      // player holding the ball, or -1
  int32_t lastTouch;  // last player to play it
  int32_t outBy;      // last player it came off, for deciding who gets it when it goes out
  int32_t held;       // ticks the owner has had the ball
  int32_t shot;       // while a shot is on its way: how far out it was taken, in dm
  int32_t score[2];
  int32_t tick;
  int32_t pause;      // ticks left of the break after a goal
  int32_t starter;    // team that kicked off the match
  int32_t kickoff;    // team that takes the next kick-off
  int32_t z, vz;      // height of the ball, and its upwards speed
  int32_t hands;      // 1 while a keeper holds the ball in his hands
  int32_t dead;       // a restart is being taken: see Dead
  int32_t taker;      // who takes it
  int32_t wait;       // how long he has been on his way to the ball
  int32_t barred;     // took the restart: may not touch it again yet, or -1
  int32_t indirect;   // 1 = a goal would not count yet
  int32_t fouls[2];   // in this half
  int32_t kept[2];    // 1 = this keeper has played the ball, and no rival has touched it since
  uint32_t rng;
};
enum Dead { PLAY_ON, KICK_IN, CORNER, CLEARANCE, FREE_KICK, INDIRECT_KICK, TEN_METRES, PENALTY };

enum EventType : uint8_t { EV_PASS, EV_SHOT, EV_CONTROL, EV_TACKLE, EV_SAVE, EV_GOAL, EV_GOALKICK, EV_KICKIN,
  EV_CORNER, EV_FOUL, EV_FREEKICK, EV_INDIRECT, EV_TENMETRES, EV_PENALTY, EV_HEADER, EV_VOLLEY };
struct Event {
  EventType type;
  int8_t player;
  int8_t other;  // previous touch, or the player who was tackled
};
struct Events {
  Event e[8];
  int n = 0;
  void add(EventType t, int p, int o) {
    if (n < 8) e[n++] = {t, (int8_t)p, (int8_t)o};
  }
};

CF_HOT int teamOf(int player) { return player / TEAM; }
CF_HOT bool isKeeper(int player) { return player % TEAM == 0; }
CF_HOT Vec rotate(Vec p) { return {PITCH_L - p.x, PITCH_W - p.y}; }

// Every player has a zone, as in table football, seen from his own team.
// Without zones everyone crowds the ball and nobody is free for a pass.
struct Zone {
  int32_t x0, x1, y0, y1;
};
constexpr Zone ZONE[TEAM] = {
    {300, KEEPER_MAX_X, 300, PITCH_W - 300},    // keeper: near his own goal
    {300, 24000, 300, PITCH_W - 300},           // defender: own half and a little more
    {300, PITCH_L - 300, 300, 7000},            // left winger: his own side
    {300, PITCH_L - 300, 13000, PITCH_W - 300},  // right winger
    {16000, PITCH_L - 300, 300, PITCH_W - 300},  // striker: the rival's half and a little more
};
CF_HOT Vec insideZone(Vec p, int player) {
  const Zone& z = ZONE[player % TEAM];
  return {clampi(p.x, z.x0, z.x1), clampi(p.y, z.y0, z.y1)};
}

CF_HOT Vec kickoffSpot(const Match& m, int i) {
  static const Vec home[TEAM] = {
      {1500, 10000}, {9000, 10000}, {15000, 4500}, {15000, 15500}, {17000, 10000}};
  Vec p = home[i % TEAM];
  if (i == m.kickoff * TEAM + 4) p = {PITCH_L / 2 - 400, PITCH_W / 2};
  return teamOf(i) ? rotate(p) : p;
}

CF_HOT void placeForKickoff(Match& m) {
  for (int i = 0; i < PLAYERS; i++) {
    m.pl[i].pos = kickoffSpot(m, i);
    m.pl[i].vel = {0, 0};
    m.pl[i].face = {teamOf(i) ? -400 : 400, 0};
    m.pl[i].cooldown = 0;
  }
  m.ball = {PITCH_L / 2, PITCH_W / 2};
  m.ballVel = {0, 0};
  m.owner = m.lastTouch = m.outBy = m.kickoff * TEAM + 4;
  m.held = 0;
  m.shot = 0;
  m.pause = 0;
  m.z = m.vz = m.hands = m.dead = m.indirect = 0;
  m.kept[0] = m.kept[1] = 0;
  m.barred = -1;
}

CF_HOT void startMatch(Match& m, uint32_t seed) {
  m = Match{};
  m.rng = seed * 2654435761u ^ 0x9E3779B9u;
  if (m.rng == 0) m.rng = 1;
  for (int i = 0; i < 8; i++) nextRandom(m.rng);
  m.starter = m.kickoff = nextRandom(m.rng) >> 31;
  placeForKickoff(m);
}

CF_HOT bool chance(Match& m, uint32_t perThousand) {
  return (nextRandom(m.rng) >> 8) % 1000 < perThousand;
}
CF_HOT int32_t noise(Match& m, int32_t range) {
  return (int32_t)((nextRandom(m.rng) >> 8) % (uint32_t)(2 * range + 1)) - range;
}

// Somebody played the ball: the restart is over.
CF_HOT void touched(Match& m, int player) {
  m.lastTouch = m.outBy = player;
  if (m.barred != player) m.barred = -1, m.indirect = 0;
  m.kept[1 - teamOf(player)] = 0;
}

CF_HOT void giveBall(Match& m, int player) {
  touched(m, player);
  m.owner = player;
  m.ballVel = {0, 0};
  m.z = m.vz = m.hands = 0;
  m.held = 0;
  m.shot = 0;
}

CF_HOT bool inArea(Vec p, int defending) {
  if (defending) p = rotate(p);
  int32_t y = p.y - PITCH_W / 2;
  y = y < -GOAL_HALF ? y + GOAL_HALF : (y > GOAL_HALF ? y - GOAL_HALF : 0);
  return (int64_t)p.x * p.x + (int64_t)y * y <= (int64_t)AREA * AREA;
}

// Stops play and puts the ball down for `team`.
CF_HOT void restart(Match& m, int dead, int team, Vec spot, Events& ev) {
  static const EventType shown[] = {EV_KICKIN, EV_KICKIN, EV_CORNER, EV_GOALKICK, EV_FREEKICK, EV_INDIRECT, EV_TENMETRES, EV_PENALTY};
  int prev = m.lastTouch;
  m.ball = spot;
  m.ballVel = {0, 0};
  m.owner = m.barred = -1;
  m.z = m.vz = m.hands = m.held = m.shot = m.wait = m.indirect = 0;
  m.dead = dead;
  m.taker = team * TEAM;
  if (dead == TEN_METRES || dead == PENALTY) {
    m.taker = team * TEAM + 4;  // the striker
  } else if (dead != CLEARANCE) {
    int64_t best = INT64_MAX;
    for (int i = team * TEAM + 1; i < team * TEAM + TEAM; i++) {
      int64_t d = dist2(m.pl[i].pos, spot);
      if (d < best) best = d, m.taker = i;
    }
  }
  ev.add(shown[dead], m.taker, prev);
}

CF_HOT void foul(Match& m, int by, int on, Events& ev) {
  int bad = teamOf(by), good = 1 - bad;
  Vec spot = m.ball;
  ev.add(EV_FOUL, by, on);
  if (inArea(spot, bad)) {  // not counted as one of the five
    restart(m, PENALTY, good, {bad ? PITCH_L - AREA : AREA, PITCH_W / 2}, ev);
    return;
  }
  if (++m.fouls[bad] <= FREE_FOULS) {
    restart(m, FREE_KICK, good, spot, ev);
    return;
  }
  // From the sixth on: from the 10 m mark, or from where it happened if that is closer.
  int32_t out = bad ? PITCH_L - spot.x : spot.x;
  restart(m, TEN_METRES, good, out < LONG_KICK ? spot : Vec{bad ? PITCH_L - LONG_KICK : LONG_KICK, PITCH_W / 2}, ev);
}

// The ball leaves player k. `mess`: how much wilder than a normal kick, in %.
CF_HOT void kickBall(Match& m, int k, Vec dir, int32_t power, int32_t loft, int32_t mess, EventType type, Events& ev) {
  int32_t speed = KICK_SPEED * power / 255;
  if (m.hands && speed > THROW_SPEED) speed = THROW_SPEED;
  if (type == EV_HEADER && speed > HEADER_SPEED) speed = HEADER_SPEED;
  Vec v = withLength(dir, speed);
  // Harder kicks are less accurate, and so are rushed ones.
  // Hard kicks go from wild (speed / 4) right after a touch to steadier
  // (speed / 10). Gentle ones, like most passes, are always accurate.
  int32_t err = speed < FAST_BALL ? speed / 18 : speed / clampi(m.held, 4, 10);
  err = err * mess / 100;
  int32_t ex = noise(m, err), ey = noise(m, err);
  v = v + Vec{ex, ey};
  m.ballVel = v;
  m.vz = loft * 2;
  if (loft) m.vz += noise(m, 4 + m.vz / 12 * mess / 100);
  if (m.hands) m.z = 900;
  if (m.dead) {
    m.barred = k;
    m.indirect = m.dead == KICK_IN || m.dead == CLEARANCE || m.dead == INDIRECT_KICK;
    m.dead = PLAY_ON;
  } else {
    touched(m, k);
  }
  m.lastTouch = m.outBy = k;
  m.kept[1 - teamOf(k)] = 0;
  if (isKeeper(k)) m.kept[teamOf(k)] = 1;
  m.hands = 0;
  m.owner = -1;
  m.pl[k].cooldown = 8;

  // It counts as a shot if it is hard, in the attacking half and on target-ish.
  bool right = teamOf(k) == 0;
  int32_t toGoal = right ? PITCH_L - m.ball.x : m.ball.x;
  int32_t vx = right ? v.x : -v.x;
  m.shot = 0;
  if (speed > 800 && toGoal < PITCH_L / 2 && vx > 0) {
    int32_t y = m.ball.y + (int32_t)((int64_t)v.y * toGoal / vx);
    int32_t off = y - PITCH_W / 2;
    if (off > -2 * GOAL_HALF && off < 2 * GOAL_HALF) m.shot = 1 + toGoal / 100;
  }
  // Passes are never hit at full power, so this is what the player meant.
  if (type != EV_PASS) ev.add(type, k, k);  // a header or a volley, and then what it was for
  ev.add(power == 255 ? EV_SHOT : EV_PASS, k, k);
}

CF_HOT void movePlayers(Match& m, const PlayerAction* act) {
  for (int i = 0; i < PLAYERS; i++) {
    Player& p = m.pl[i];
    if (p.cooldown > 0) p.cooldown--;
    int32_t max = m.owner == i ? RUN_SPEED * CARRY_SPEED / 100 : RUN_SPEED;
    max = max * (1000 - p.tired * TIRED_LOSS / 100) / 1000;
    Vec want = limitLength({act[i].mx * max / 127, act[i].my * max / 127}, max);
    p.vel = p.vel + limitLength(want - p.vel, RUN_ACCEL);
    p.pos = p.pos + p.vel;
    // Sprinting costs energy. Walking and jogging give it back.
    int32_t effort = length(p.vel) - JOG_SPEED;
    p.tired = clampi(p.tired + effort / (effort > 0 ? 25 : 14), 0, 1000);
    if (length(p.vel) > 60) p.face = withLength(p.vel, 400);
  }
  // Players cannot stand inside each other. Pushes are summed first so the
  // order of the loop gives nobody an advantage.
  Vec push[PLAYERS] = {};
  for (int i = 0; i < PLAYERS; i++)
    for (int j = i + 1; j < PLAYERS; j++) {
      Vec d = m.pl[i].pos - m.pl[j].pos;
      int32_t l = length(d);
      if (l > 0 && l < 600) {
        Vec half = withLength(d, (600 - l) / 2);
        push[i] = push[i] + half;
        push[j] = push[j] - half;
      }
    }
  for (int i = 0; i < PLAYERS; i++) {
    Player& p = m.pl[i];
    Vec q = p.pos + push[i];
    if (teamOf(i)) q = rotate(q);
    if (!m.dead || m.taker != i) q = insideZone(q, i);
    p.pos = teamOf(i) ? rotate(q) : q;
  }
}

CF_HOT void carryBall(Match& m) {
  m.ball = m.pl[m.owner].pos + m.pl[m.owner].face;
  m.ball.x = clampi(m.ball.x, 0, PITCH_L);
  m.ball.y = clampi(m.ball.y, 0, PITCH_W);
}

CF_HOT void ballWithPlayer(Match& m, const PlayerAction* act, Events& ev) {
  int o = m.owner;
  m.held++;
  carryBall(m);

  Vec dir = {act[o].kx, act[o].ky};
  if (act[o].power > 0 && m.held >= CONTROL_TICKS && (dir.x || dir.y)) {
    kickBall(m, o, dir, act[o].power, act[o].loft, 100, EV_PASS, ev);
    return;
  }
  if (isKeeper(o)) {  // keepers cannot be tackled, but cannot waste time
    bool ownHalf = teamOf(o) ? m.ball.x > PITCH_L / 2 : m.ball.x < PITCH_L / 2;
    if (m.held > FOUR_SECONDS && ownHalf) {
      Vec p = m.ball;  // never inside the area: on its line
      int32_t line = AREA + 100;
      if (inArea(p, teamOf(o))) p.x = teamOf(o) ? PITCH_L - line : line;
      restart(m, INDIRECT_KICK, 1 - teamOf(o), p, ev);
    }
    return;
  }
  int first = teamOf(o) ? 0 : TEAM;
  for (int i = first; i < first + TEAM; i++) {
    bool hands = isKeeper(i);  // a keeper dives at the feet of anyone who comes close
    if (m.pl[i].cooldown || dist(m.pl[i].pos, m.ball) > (hands ? SMOTHER_REACH : TACKLE_REACH)) continue;
    // Standing between the ball and your goal makes a tackle much easier.
    Vec goal = {teamOf(i) ? PITCH_L : 0, PITCH_W / 2};
    bool front = dist(m.pl[i].pos, goal) < dist(m.ball, goal);
    if (chance(m, hands ? FOUL_KEEPER : (front ? FOUL_FRONT : FOUL_BEHIND))) {
      foul(m, i, o, ev);
      return;
    }
    if (chance(m, hands ? SMOTHER_CHANCE : (front ? TACKLE_FRONT : TACKLE_BEHIND))) {
      m.pl[o].cooldown = 12;
      if (!hands && chance(m, POKED_AWAY)) {
        touched(m, i);
        m.owner = -1;
        m.held = m.shot = 0;
        m.pl[i].cooldown = 4;
        m.ballVel = {noise(m, 420), noise(m, 420)};
        ev.add(EV_TACKLE, i, o);
        return;
      }
      giveBall(m, i);
      m.hands = hands && inArea(m.ball, teamOf(i));
      ev.add(EV_TACKLE, i, o);
      return;
    }
  }
}

CF_HOT void ballFree(Match& m, const PlayerAction* act, Events& ev) {
  Vec from = m.ball, to = m.ball + m.ballVel;
  int32_t speed = length(m.ballVel);

  // Who reaches the ball first along its path this tick?
  int best = -1;
  int32_t bestKey = 0;
  for (int i = 0; i < PLAYERS; i++) {
    if (m.pl[i].cooldown || i == m.barred) continue;
    bool hands = isKeeper(i);
    if (m.z > HEAD_HIGH + (hands ? 150 : 0)) continue;  // over everybody's head
    int32_t along, d = distToSegment(m.pl[i].pos, from, to, &along);
    if (d > (hands ? KEEPER_REACH : (m.z > CHEST_HIGH ? 600 : 800))) continue;
    int32_t key = along * 4 + d;
    if (best < 0 || key < bestKey || (key == bestKey && chance(m, 500))) {
      best = i;
      bestKey = key;
    }
  }
  if (best >= 0) {
    const PlayerAction& a = act[best];
    bool hands = isKeeper(best), high = m.z > CHEST_HIGH && !hands;
    // In the air: head it, or hit it before it lands, if that is what he wants.
    if (!hands && m.z > FOOT_HIGH && a.power > 0 && (a.kx || a.ky) && (high || a.power == 255)) {
      if (chance(m, high ? 700 : 550)) {
        kickBall(m, best, {a.kx, a.ky}, a.power, a.loft, high ? 170 : 160, high ? EV_HEADER : EV_VOLLEY, ev);
        return;
      }
      m.pl[best].cooldown = 5;  // mistimed
    } else if (high) {
      // Too high to control, and he does not want to head it: let it go.
    } else {
      uint32_t control = speed < FAST_BALL ? 1000 : (hands ? (m.shot ? clampi(CLOSE_SAVE + (FAR_SAVE - CLOSE_SAVE) * (m.shot - 40) / 100, CLOSE_SAVE, FAR_SAVE) : 720) : 350);
      if (m.z > CHEST_HIGH) control = control * 80 / 100;  // a high shot is harder to hold
      else if (!hands && (m.z > FOOT_HIGH || m.vz < -150)) control = control * 45 / 100;  // bringing down a lob is hard
      if (!m.shot && speed > 250 && teamOf(best) != teamOf(m.lastTouch) && !hands) control = control * CUT_PASS / 1000;
      if (chance(m, control)) {
        int prev = m.lastTouch;
        bool save = m.shot && hands && teamOf(prev) != teamOf(best);
        if (hands && prev != best && teamOf(prev) == teamOf(best) && m.kept[teamOf(best)]) {
          // A second back-pass before a rival has touched it: indirect free kick,
          // on the line of the area if he was inside it.
          int t = teamOf(best);
          Vec spot = m.ball;
          if (inArea(spot, t)) spot = {t ? PITCH_L - AREA - 100 : AREA + 100, PITCH_W / 2};
          ev.add(EV_CONTROL, best, prev);
          restart(m, INDIRECT_KICK, 1 - t, spot, ev);
          return;
        }
        if (save && speed > FAST_BALL && chance(m, PARRY)) {
          touched(m, best);  // pushed to the side, often for a corner
          m.pl[best].cooldown = 8;
          m.shot = 0;
          int32_t side = m.ball.y > m.pl[best].pos.y ? 1 : -1;
          m.ballVel = {m.ballVel.x / 4 + noise(m, 200), side * (speed * 45 / 100) + noise(m, 150)};
          m.vz = 40;
          ev.add(EV_SAVE, best, prev);
          return;
        }
        giveBall(m, best);
        carryBall(m);
        // By the rules he may not pick up a teammate's pass, or handle outside his area.
        m.hands = hands && teamOf(prev) != teamOf(best) && inArea(m.ball, teamOf(best));
        ev.add(save ? EV_SAVE : EV_CONTROL, best, prev);
        return;
      }
      m.pl[best].cooldown = 5;  // got a touch, or just missed it
      if (m.shot && !hands && m.z < 1900 && teamOf(best) != teamOf(m.lastTouch) && chance(m, BLOCK_SHOT)) {
        // Blocked: the ball bounces off him, back where it came from.
        int32_t ex = noise(m, 150), ey = noise(m, 150);
        m.ballVel = {-m.ballVel.x / 4 + ex, -m.ballVel.y / 4 + ey};
        touched(m, best);
        m.shot = 0;
      } else if (speed >= FAST_BALL) {
        int32_t ex = noise(m, hands ? 130 : 60), ey = noise(m, hands ? 130 : 60);
        m.ballVel = {m.ballVel.x * 8 / 10 + ex, m.ballVel.y * 8 / 10 + ey};
        m.outBy = best;
        m.kept[1 - teamOf(best)] = 0;
        m.barred = -1, m.indirect = 0;
      }
      to = m.ball + m.ballVel;
    }
  }

  // Over the goal line: a goal, a goal clearance or a corner.
  if (to.x < 0 || to.x > PITCH_L) {
    int32_t line = to.x < 0 ? 0 : PITCH_L;
    int32_t dx = to.x - from.x;
    int32_t y = from.y + (dx ? (int32_t)((int64_t)(to.y - from.y) * (line - from.x) / dx) : 0);
    int32_t high = m.z + (dx ? (int32_t)((int64_t)m.vz * (line - from.x) / dx) : 0);
    int32_t off = y - PITCH_W / 2;
    int defending = line ? 1 : 0;
    // Straight from a kick-in or a clearance it does not count, and neither does
    // a restart kicked straight into your own goal.
    bool counts = !m.indirect && !(m.barred >= 0 && teamOf(m.barred) == defending);
    if (off > -GOAL_HALF && off < GOAL_HALF && high < GOAL_HIGH && counts) {
      int scorer = 1 - defending;
      m.score[scorer]++;
      m.ball = {line, y};
      m.ballVel = {0, 0};
      m.z = clampi(high, 0, GOAL_HIGH);
      m.vz = 0;
      m.shot = 0;
      m.pause = GOAL_PAUSE;
      m.kickoff = defending;
      ev.add(EV_GOAL, m.lastTouch, m.lastTouch);
      return;
    }
    if (teamOf(m.outBy) == defending)
      restart(m, CORNER, 1 - defending, {line, off < 0 ? 0 : PITCH_W}, ev);
    else
      restart(m, CLEARANCE, defending, {line ? PITCH_L - 1500 : 1500, PITCH_W / 2}, ev);
    return;
  }
  if (to.y < 0 || to.y > PITCH_W) {
    int32_t line = to.y < 0 ? 0 : PITCH_W;
    int32_t dy = to.y - from.y;
    int32_t x = from.x + (dy ? (int32_t)((int64_t)(to.x - from.x) * (line - from.y) / dy) : 0);
    restart(m, KICK_IN, 1 - teamOf(m.outBy), {clampi(x, 0, PITCH_L), line}, ev);
    return;
  }
  m.ball = to;
  // Gravity, and a futsal ball that hardly bounces.
  m.z += m.vz;
  if (m.z > 0) {
    m.vz -= GRAVITY;
    m.ballVel = {m.ballVel.x * 254 / 256, m.ballVel.y * 254 / 256};
  } else {
    m.z = 0;
    m.vz = m.vz < -70 ? -m.vz * 45 / 100 : 0;
    m.ballVel = {m.ballVel.x * 248 / 256, m.ballVel.y * 248 / 256};
  }
}

// Where player i may stand while a restart is taken.
CF_HOT bool mayStand(const Match& m, int i, Vec p) {
  int team = teamOf(m.taker), rivals = 1 - team;
  if (i == m.taker) return true;
  if (m.dead == CLEARANCE) return teamOf(i) == team || !inArea(p, team);
  if (m.dead == TEN_METRES || m.dead == PENALTY) {
    int32_t out = rivals ? PITCH_L - p.x : p.x, ball = rivals ? PITCH_L - m.ball.x : m.ball.x;
    if (i == rivals * TEAM) return out <= (m.dead == PENALTY ? 300 : clampi(ball - KEEP_AWAY, 300, KEEPER_MAX_X));
    if (isKeeper(i)) return true;
    return out >= ball + KEEP_AWAY;  // behind the ball, 5 m away, outside the area
  }
  return teamOf(i) == team || isKeeper(i) || dist2(p, m.ball) >= (int64_t)KEEP_AWAY * KEEP_AWAY;
}
// The way to a place where he may stand.
CF_HOT Vec wayOut(const Match& m, int i) {
  Vec p = m.pl[i].pos;
  int team = teamOf(m.taker), rivals = 1 - team;
  auto fromGoal = [](int defending, int32_t out) { return defending ? PITCH_L - out : out; };
  if (m.dead == CLEARANCE) return {fromGoal(team, AREA + 900), p.y};
  if (m.dead == TEN_METRES || m.dead == PENALTY) {
    if (isKeeper(i)) return {fromGoal(rivals, 0), PITCH_W / 2};
    return {fromGoal(rivals, (rivals ? PITCH_L - m.ball.x : m.ball.x) + KEEP_AWAY + 900), p.y};
  }
  Vec q = m.ball + withLength(p - m.ball, KEEP_AWAY + 900);
  if (q.x < 300 || q.x > PITCH_L - 300 || q.y < 300 || q.y > PITCH_W - 300)
    q = m.ball + withLength(Vec{PITCH_L / 2, PITCH_W / 2} - m.ball, KEEP_AWAY + 900);
  return q;
}

// A restart: the taker walks to the ball, the rivals keep their distance, and
// then he has four seconds to play it.
CF_HOT void setPiece(Match& m, PlayerAction* act, Events& ev) {
  int t = m.taker, team = teamOf(t);
  bool ready = m.owner == t, legal = true;
  auto go = [&](int i, Vec to) {
    Vec d = to - m.pl[i].pos;
    int32_t l = length(d);
    Vec a = withLength(d, l > 900 ? 127 : l * 127 / 900);
    act[i].mx = (int8_t)a.x, act[i].my = (int8_t)a.y;
  };
  Vec old[PLAYERS];
  bool fine[PLAYERS];
  for (int i = 0; i < PLAYERS; i++) {
    old[i] = m.pl[i].pos;
    fine[i] = mayStand(m, i, old[i]);
    if (!fine[i]) go(i, wayOut(m, i));
  }
  if (ready) act[t].mx = act[t].my = 0;
  else go(t, m.ball);
  movePlayers(m, act);
  for (int i = 0; i < PLAYERS; i++) {
    bool ok = mayStand(m, i, m.pl[i].pos);
    if (fine[i] && !ok) m.pl[i].pos = old[i], m.pl[i].vel = {0, 0}, ok = true;
    if (!ok) legal = false;
  }

  if (!ready) {
    if (dist(m.pl[t].pos, m.ball) > 450 && ++m.wait < 8 * TICKS_PER_SEC) return;
    m.owner = t;
    m.held = m.wait = 0;
    m.hands = m.dead == CLEARANCE;
    m.pl[t].vel = {0, 0};
    Vec goal = {team ? 0 : PITCH_L, PITCH_W / 2};
    m.pl[t].face = withLength(goal - m.ball, 400);
    return;
  }
  m.pl[t].vel = {0, 0};
  m.pl[t].pos = m.ball - m.pl[t].face;
  bool atGoal = m.dead == TEN_METRES || m.dead == PENALTY;
  // The referee waits until everybody is where he should be.
  if (legal) m.held++;
  else if (++m.wait > 8 * TICKS_PER_SEC)  // blocked by others: the referee puts him there
    for (int i = 0; i < PLAYERS; i++)
      if (!mayStand(m, i, m.pl[i].pos)) m.pl[i].pos = wayOut(m, i);
  Vec dir = {act[t].kx, act[t].ky};
  if (act[t].power > 0 && (dir.x || dir.y) && m.held >= (atGoal ? 2 * SET_UP : SET_UP)) {
    kickBall(m, t, dir, act[t].power, act[t].loft, 100, EV_PASS, ev);
    return;
  }
  if (m.held <= FOUR_SECONDS) return;
  if (m.dead == KICK_IN) restart(m, KICK_IN, 1 - team, m.ball, ev);
  else if (m.dead == CORNER) restart(m, CLEARANCE, 1 - team, {team ? 1500 : PITCH_L - 1500, PITCH_W / 2}, ev);
  else if (m.dead == CLEARANCE) restart(m, INDIRECT_KICK, 1 - team, {team ? PITCH_L - AREA - 100 : AREA + 100, PITCH_W / 2}, ev);
  else restart(m, INDIRECT_KICK, 1 - team, m.ball, ev);
}

CF_HOT bool finished(const Match& m) { return m.tick >= MATCH_TICKS; }

// Advance one tick (1/20 s). Each team's action is from its own point of view.
CF_HOT void step(Match& m, const TeamAction& a, const TeamAction& b, Events& ev) {
  ev.n = 0;
  if (finished(m)) return;
  m.tick++;
  if (m.tick == HALF_TICKS) {
    m.fouls[0] = m.fouls[1] = 0;
    m.kickoff = 1 - m.starter;
    placeForKickoff(m);
    for (Player& p : m.pl) p.tired = 0;
    return;
  }
  if (m.pause > 0) {
    if (m.pause <= WALK_BACK)  // back to the kick-off spots, arriving just in time
      for (int i = 0; i < PLAYERS; i++) {
        Player& p = m.pl[i];
        Vec way = kickoffSpot(m, i) - p.pos;
        p.vel = {way.x / m.pause, way.y / m.pause};
        p.pos = p.pos + p.vel;
        p.tired = clampi(p.tired - 5, 0, 1000);
      }
    if (--m.pause == 0) placeForKickoff(m);
    return;
  }
  PlayerAction act[PLAYERS];
  // -(-128) does not fit in an int8, so treat it as 127.
  auto flip = [](int8_t v) { return (int8_t)(v == -128 ? 127 : -v); };
  for (int i = 0; i < TEAM; i++) {
    const PlayerAction& r = b.p[i];
    act[i] = a.p[i];
    act[TEAM + i] = {flip(r.mx), flip(r.my), flip(r.kx), flip(r.ky), r.power, r.loft};
  }
  if (m.dead) {
    setPiece(m, act, ev);
    return;
  }
  movePlayers(m, act);
  if (m.owner >= 0)
    ballWithPlayer(m, act, ev);
  else
    ballFree(m, act, ev);
}

// One number that summarises the match. Chips compare it to detect drift.
CF_HOT uint32_t hashMatch(const Match& m) {
  uint32_t h = 2166136261u;
  auto mix = [&h](int32_t v) {
    for (int i = 0; i < 4; i++) {
      h ^= ((uint32_t)v >> (8 * i)) & 0xFF;
      h *= 16777619u;
    }
  };
  for (const Player& p : m.pl) {
    mix(p.pos.x), mix(p.pos.y), mix(p.vel.x), mix(p.vel.y);
    mix(p.face.x), mix(p.face.y), mix(p.cooldown), mix(p.tired);
  }
  mix(m.ball.x), mix(m.ball.y), mix(m.ballVel.x), mix(m.ballVel.y);
  mix(m.owner), mix(m.lastTouch), mix(m.held), mix(m.shot);
  mix(m.score[0]), mix(m.score[1]), mix(m.tick), mix(m.pause);
  mix(m.starter), mix(m.kickoff), mix((int32_t)m.rng);
  mix(m.z), mix(m.vz), mix(m.hands), mix(m.dead), mix(m.taker), mix(m.wait);
  mix(m.barred), mix(m.indirect), mix(m.outBy), mix(m.fouls[0]), mix(m.fouls[1]);
  mix(m.kept[0]), mix(m.kept[1]);
  return h;
}

// What a brain sees: its own team always attacks to the right.
struct View {
  Vec me[TEAM], meVel[TEAM], opp[TEAM];
  Vec ball, ballVel;
  int owner;  // -1 nobody, 0-4 mine, 5-9 theirs
  int held;   // ticks the owner has had the ball
  int32_t z, vz;  // height of the ball
  int dead;       // a restart: the owner is whoever takes it
  int barred;     // my player who may not touch the ball yet, or -1
  bool theirs;    // the other side touched the ball last
  int myScore, oppScore;
  int32_t ticksLeft;
};

CF_HOT View lookFrom(const Match& m, int team) {
  View v;
  auto pos = [team](Vec p) { return team ? rotate(p) : p; };
  auto vel = [team](Vec p) { return team ? Vec{-p.x, -p.y} : p; };
  for (int i = 0; i < TEAM; i++) {
    v.me[i] = pos(m.pl[team * TEAM + i].pos);
    v.meVel[i] = vel(m.pl[team * TEAM + i].vel);
    v.opp[i] = pos(m.pl[(1 - team) * TEAM + i].pos);
  }
  v.ball = pos(m.ball);
  v.ballVel = vel(m.ballVel);
  int owner = m.dead ? m.taker : m.owner;
  v.owner = owner < 0 ? -1 : (owner + team * TEAM) % PLAYERS;
  v.held = m.held;
  v.z = m.z, v.vz = m.vz;
  v.dead = m.dead;
  v.barred = m.barred >= 0 && teamOf(m.barred) == team ? m.barred % TEAM : -1;
  v.theirs = teamOf(m.dead ? m.taker : m.lastTouch) != team;
  v.myScore = m.score[team];
  v.oppScore = m.score[1 - team];
  v.ticksLeft = MATCH_TICKS - m.tick;
  return v;
}

}  // namespace cf
