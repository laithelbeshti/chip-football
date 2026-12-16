// Runs matches on the laptop.
//   sim --seed 7 --replay viewer/replay.js   play one match and save it
//       --teams learned|baby|coaches         who plays (default: learned)
//                                            baby = untrained brain vs trained C6
//       --c3 HEX --c6 HEX                    use brains reported by the chips
//   sim --test                               check the engine and the teams
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "../brains/baby.h"
#include "../brains/c3.h"
#include "../brains/c6.h"
#include "../core/brain.h"

using namespace cf;

// Change the team names here.
static const char* NAMES[2] = {"C3 United", "Sporting C6"};
static const Mind COACHES[2] = {coach(ATTACKING), coach(PATIENT)};
static const Mind LEARNED[2] = {learned(BRAIN_C3), learned(BRAIN_C6)};

// A pretend microcontroller: its own copy of the match, and one team's brain.
struct Chip {
  Match match;
  int team;
  Mind mind;
  TeamAction decide() const { return think(lookFrom(match, team), mind); }
};

struct Stats {
  int goals[2] = {}, shots[2] = {}, saves[2] = {}, tackles[2] = {};
  int passes[2] = {}, completed[2] = {};
  int possession[2] = {};
  bool drifted = false;
  uint32_t finalHash = 0;
};

static Stats play(uint32_t seed, const Mind& sa, const Mind& sb, FILE* out, int corruptAt = -1) {
  Chip chip[2] = {{{}, 0, sa}, {{}, 1, sb}};
  startMatch(chip[0].match, seed);
  startMatch(chip[1].match, seed);

  Stats st;
  Events ev, ev2;
  // Decisions take effect one turn (0.1 s) later. On the real chips that gap
  // is the time available for the radio message to arrive.
  TeamAction now[2] = {}, next[2] = {};
  std::string events;
  bool passed = false;  // the last kick was meant as a pass
  bool first = true;

  while (!finished(chip[0].match)) {
    const Match& m = chip[0].match;
    if (m.tick % TICKS_PER_DECISION == 0) {
      for (int t = 0; t < 2; t++) {
        now[t] = next[t];
        next[t] = chip[t].decide();
      }
      if (out) {
        fprintf(out, "%s[", first ? "" : ",\n");
        for (const Player& p : m.pl) fprintf(out, "%d,%d,", (int)p.pos.x / 10, (int)p.pos.y / 10);
        // Then the ball: where, who has it, how high, and 1 = in a keeper's hands.
        fprintf(out, "%d,%d,%d,%d,%d]", (int)m.ball.x / 10, (int)m.ball.y / 10, (int)m.owner, (int)m.z / 10, (int)m.hands);
        first = false;
      }
    }
    step(chip[0].match, now[0], now[1], ev);
    step(chip[1].match, now[0], now[1], ev2);
    if (m.tick == corruptAt) chip[1].match.ball.x ^= 1;
    if (hashMatch(chip[0].match) != hashMatch(chip[1].match)) {
      st.drifted = true;
      break;
    }
    if (m.owner >= 0) st.possession[teamOf(m.owner)]++;

    for (int i = 0; i < ev.n; i++) {
      const Event& e = ev.e[i];
      int t = teamOf(e.player);
      if (e.type == EV_PASS) st.passes[t]++;
      if (e.type == EV_SHOT) st.shots[t]++;
      if (e.type == EV_SAVE) st.saves[t]++;
      if (e.type == EV_TACKLE) st.tackles[t]++;
      if (e.type == EV_CONTROL && passed && e.player != e.other && t == teamOf(e.other)) st.completed[t]++;
      if (e.type != EV_HEADER && e.type != EV_VOLLEY) passed = e.type == EV_PASS;
      if (out) {
        static const char* kind[] = {"pass", "shot", "control", "tackle", "save", "goal", "goalkick", "kickin", "corner", "foul", "freekick", "indirect", "tenmetres", "penalty", "header", "volley"};
        char buf[120];
        snprintf(buf, sizeof buf, "%s{t:%d,k:\"%s\",p:%d,o:%d,s:[%d,%d]}", events.empty() ? "" : ",\n",
                 (int)m.tick, kind[e.type], e.player, e.other, (int)m.score[0], (int)m.score[1]);
        events += buf;
      }
    }
  }
  st.goals[0] = chip[0].match.score[0];
  st.goals[1] = chip[0].match.score[1];
  st.finalHash = hashMatch(chip[0].match);
  if (out) fprintf(out, "],\nevents:[%s]", events.c_str());
  return st;
}

static void printStats(const Stats& s) {
  int held = s.possession[0] + s.possession[1];
  int share = held ? 100 * s.possession[0] / held : 50;
  printf("  %s %d - %d %s\n", NAMES[0], s.goals[0], s.goals[1], NAMES[1]);
  printf("  shots        %d - %d\n", s.shots[0], s.shots[1]);
  printf("  saves        %d - %d\n", s.saves[0], s.saves[1]);
  printf("  tackles      %d - %d\n", s.tackles[0], s.tackles[1]);
  printf("  passes       %d/%d - %d/%d\n", s.completed[0], s.passes[0], s.completed[1], s.passes[1]);
  printf("  possession   %d%% - %d%%\n", share, 100 - share);
}

static int failures = 0;
static void check(bool ok, const char* what) {
  printf("  [%s] %s\n", ok ? "ok" : "FAIL", what);
  if (!ok) failures++;
}

struct Series {
  int win[2] = {}, draw = 0, drifted = 0;
  double goals[2] = {}, shots = 0, saves = 0, tackles = 0, passes = 0, completed = 0;
};
static Series series(int n, uint32_t firstSeed, const Mind& a, const Mind& b) {
  Series r;
  for (int i = 0; i < n; i++) {
    Stats s = play(firstSeed + i, a, b, nullptr);
    if (s.drifted) r.drifted++;
    if (s.goals[0] > s.goals[1]) r.win[0]++;
    else if (s.goals[1] > s.goals[0]) r.win[1]++;
    else r.draw++;
    for (int t = 0; t < 2; t++) {
      r.goals[t] += (double)s.goals[t] / n;
      r.shots += (double)s.shots[t] / n;
      r.saves += (double)s.saves[t] / n;
      r.tackles += (double)s.tackles[t] / n;
      r.passes += (double)s.passes[t] / n;
      r.completed += (double)s.completed[t] / n;
    }
  }
  return r;
}

static int runTests() {
  printf("Engine\n");
  bool same = true;
  uint32_t rnd = 12345;
  for (uint64_t i = 0; i < 2000000; i++) {
    uint64_t big = ((uint64_t)nextRandom(rnd) << 32 | nextRandom(rnd)) >> (2 + i % 60);
    uint64_t root = i % 60000;
    if (isqrt(big) != isqrtChip(big) || isqrt(i) != isqrtChip(i)) same = false;
    if (root && (isqrt(root * root - 1) != (int32_t)root - 1 || isqrtChip(root * root) != (int32_t)root)) same = false;
  }
  check(same, "laptop and chip square roots are identical");
  uint32_t h = play(5, COACHES[0], COACHES[1], nullptr).finalHash;
  check(h == play(5, COACHES[0], COACHES[1], nullptr).finalHash, "same seed gives exactly the same match");
  check(h != play(6, COACHES[0], COACHES[1], nullptr).finalHash, "different seeds give different matches");
  check(play(5, COACHES[0], COACHES[1], nullptr, 1000).drifted, "a 1 mm difference between chips is detected");

  printf("The futsal rules, 600 matches\n");
  int kicks = 0, close = 0, wrongSide = 0, cheap = 0, twice = 0, slow = 0, back = 0, backKicks = 0, count = 0, late = 0, seen[16] = {}, longest = 0, lost = 0;
  for (int i = 0; i < 600; i++) {
    Match m;
    startMatch(m, 3000 + i);
    TeamAction now[2] = {}, next[2] = {};
    Events ev;
    int fouls[2] = {}, stop = 0, kicker = -1, direct = 1, goals = 0;
    while (!finished(m)) {
      if (m.tick % TICKS_PER_DECISION == 0)
        for (int t = 0; t < 2; t++) {
          now[t] = next[t];
          next[t] = think(lookFrom(m, t), i % 3 == 2 ? COACHES[t] : LEARNED[t]);
        }
      Match old = m;
      step(m, now[0], now[1], ev);
      if (m.tick == HALF_TICKS) fouls[0] = fouls[1] = 0;
      stop = m.dead ? stop + 1 : 0;
      if (stop > longest) longest = stop;
      if (old.dead && !m.dead && m.tick != HALF_TICKS) {  // a restart was taken
        kicks++;
        int team = teamOf(old.taker);
        if (old.held > FOUR_SECONDS) late++;
        for (int p = 0; p < PLAYERS; p++) {
          if (!mayStand(old, p, old.pl[p].pos) && (old.dead == PENALTY || old.dead == TEN_METRES)) wrongSide++;
          if (teamOf(p) != team && !isKeeper(p) && old.dead != CLEARANCE && dist(old.pl[p].pos, old.ball) < KEEP_AWAY) close++;
        }
        kicker = old.taker;
        direct = old.dead != KICK_IN && old.dead != CLEARANCE && old.dead != INDIRECT_KICK;
      }
      if (m.owner >= 0 && m.hands && !m.dead && m.held > FOUR_SECONDS + 1) slow++;
      for (int t = 0; t < 2; t++)  // the keeper may not get it back from a teammate
        if (old.kept[t] && old.owner < 0 && !old.dead && teamOf(old.lastTouch) == t && old.lastTouch != t * TEAM) {
          if (m.owner == t * TEAM && !m.dead) back++;
          if (m.dead == INDIRECT_KICK && teamOf(m.taker) != t) backKicks++;
        }
      if (m.ball.x < 0 || m.ball.x > PITCH_L || m.ball.y < 0 || m.ball.y > PITCH_W || m.z < 0 || m.z > 12000) lost++;
      for (int k = 0; k < ev.n; k++) {
        const Event& e = ev.e[k];
        seen[e.type]++;
        bool restartKick = old.dead && !m.dead;
        if (e.type == EV_FOUL) {
          int bad = teamOf(e.player);
          bool box = inArea(old.ball, bad) || inArea(m.ball, bad);
          if (m.dead != PENALTY && m.dead != (++fouls[bad] > FREE_FOULS ? TEN_METRES : FREE_KICK) && !box) count++;
        }
        if (!restartKick && (e.type == EV_CONTROL || e.type == EV_PASS || e.type == EV_SHOT || e.type == EV_SAVE || e.type == EV_TACKLE)) {
          if (e.player == kicker && e.type != EV_TACKLE && old.barred == kicker) twice++;
          kicker = -1;
        }
        if (e.type == EV_GOAL && !direct && kicker >= 0 && old.barred == kicker) cheap++;
      }
      if (m.score[0] + m.score[1] > goals) goals++;
    }
  }
  printf("  %d restarts; kick-ins %d, corners %d, clearances %d, free kicks %d, sixth-foul kicks %d, penalties %d, headers %d\n", kicks,
         seen[EV_KICKIN], seen[EV_CORNER], seen[EV_GOALKICK], seen[EV_FREEKICK], seen[EV_TENMETRES], seen[EV_PENALTY], seen[EV_HEADER]);
  check(close == 0, "rivals stay 5 m away from a restart");
  check(wrongSide == 0, "penalties and 10 m kicks: everybody behind the ball");
  check(late == 0 && slow == 0, "nobody takes longer than four seconds");
  check(cheap == 0, "no goals straight from a kick-in or a clearance");
  check(twice == 0, "nobody plays his own restart twice");
  printf("  %d second back-passes punished\n", backKicks);
  check(back == 0, "a keeper never gets a second back-pass for free");
  check(count == 0, "fouls are counted, and the sixth costs a 10 m kick");
  check(longest < 20 * TICKS_PER_SEC && lost == 0, "play always goes on, and the ball stays in the hall");
  check(seen[EV_CORNER] && seen[EV_TENMETRES] && seen[EV_PENALTY] && seen[EV_HEADER], "everything really happens");

  const int N = 1000;
  printf("Fairness: the same brain on both sides, %d matches\n", N);
  Series f = series(N, 1, COACHES[0], COACHES[0]);
  int decided = f.win[0] + f.win[1];
  printf("  left wins %d, right wins %d, draws %d\n", f.win[0], f.win[1], f.draw);
  check(f.drifted == 0, "the two chips never disagreed");
  // Within about three standard deviations of a fair coin.
  double gap = f.win[0] - decided / 2.0;
  check(gap * gap < 9.0 * decided / 4.0, "neither side has an advantage");

  printf("Learning: each team against both hand-written coaches, %d matches each\n", N);
  for (int t = 0; t < 2; t++) {
    for (int c = 0; c < 2; c++) {
      Series r = t ? series(N, 5001, COACHES[c], LEARNED[t]) : series(N, 5001, LEARNED[t], COACHES[c]);
      printf("  %s vs %s coach: %d wins - %d draws - %d losses, goals %.1f - %.1f\n", NAMES[t],
             c ? "patient" : "attacking", r.win[t], r.draw, r.win[1 - t], r.goals[t], r.goals[1 - t]);
      check(r.drifted == 0 && r.win[t] > r.win[1 - t] * 2, "beats the coach at least twice as often as it loses");
    }
  }

  printf("Rivalry: %s vs %s, %d matches\n", NAMES[0], NAMES[1], N);
  Series r = series(N, 7001, LEARNED[0], LEARNED[1]);
  printf("  %d wins - %d draws - %d wins\n", r.win[0], r.draw, r.win[1]);
  printf("  per match: goals %.1f - %.1f, shots %.1f, saves %.1f, tackles %.1f, passes %.0f (%.0f%% completed)\n",
         r.goals[0], r.goals[1], r.shots, r.saves, r.tackles, r.passes, 100 * r.completed / r.passes);
  check(r.drifted == 0, "the two chips never disagreed");
  check(r.win[0] > N / 10 && r.win[1] > N / 10, "both teams can win");

  if (failures) printf("%d check(s) FAILED\n", failures);
  else printf("All checks passed\n");
  return failures ? 1 : 0;
}

static bool fromHex(const char* hex, Brain& b) {
  if (strlen(hex) != 2 * sizeof b) return false;
  for (size_t i = 0; i < sizeof b; i++) {
    unsigned v;
    if (sscanf(hex + 2 * i, "%2x", &v) != 1) return false;
    ((uint8_t*)&b)[i] = (uint8_t)v;
  }
  return true;
}

int main(int argc, char** argv) {
  Brain custom[2];
  bool useCustom[2] = {};
  uint32_t seed = 1;
  const char* replay = nullptr;
  const char* teams = "learned";
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--test")) return runTests();
    if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = strtoul(argv[++i], nullptr, 10);
    else if (!strcmp(argv[i], "--replay") && i + 1 < argc) replay = argv[++i];
    else if ((!strcmp(argv[i], "--c3") || !strcmp(argv[i], "--c6")) && i + 1 < argc) {
      int t = argv[i][3] == '6';
      if (!fromHex(argv[++i], custom[t])) {
        fprintf(stderr, "not a brain\n");
        return 1;
      }
      useCustom[t] = true;
    }
    else if (!strcmp(argv[i], "--teams") && i + 1 < argc) teams = argv[++i];
  }
  Mind a = LEARNED[0], b = LEARNED[1];
  if (!strcmp(teams, "baby")) a = learned(BRAIN_BABY);
  if (!strcmp(teams, "coaches")) a = COACHES[0], b = COACHES[1];
  if (useCustom[0]) a = learned(custom[0]);
  if (useCustom[1]) b = learned(custom[1]);
  FILE* out = nullptr;
  if (replay) {
    out = fopen(replay, "w");
    if (!out) {
      perror(replay);
      return 1;
    }
    fprintf(out, "window.REPLAY={seed:%u,names:[\"%s\",\"%s\"],tps:%d,tpf:%d,ticks:%d,frames:[\n", (unsigned)seed,
            NAMES[0], NAMES[1], TICKS_PER_SEC, TICKS_PER_DECISION, (int)MATCH_TICKS);
  }
  Stats s = play(seed, a, b, out);
  if (out) {
    fprintf(out, "};\n");
    if (fclose(out) != 0) {
      perror(replay);
      return 1;
    }
  }
  printf("Match %u\n", (unsigned)seed);
  printStats(s);
  printf("  hash %08x\n", (unsigned)s.finalHash);
  if (s.drifted) printf("  WARNING: the two copies of the match disagreed\n");
  return s.drifted ? 1 : 0;
}
