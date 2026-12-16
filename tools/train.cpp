// Trains both teams on the laptop with evolution strategies.
//   train [generations] [--resume]
// Writes brains/c3.h, brains/c6.h, the untrained brains/baby.h, and a log of
// the results against the coaches and each other in brains/progress.csv.
// To keep the derby close, a clear favourite rests while the underdog trains,
// and the two brains are only saved together, when they are evenly matched.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "../core/brain.h"

using namespace cf;

constexpr int N = BRAIN_SIZE;
constexpr int PAIRS = 64;      // each nudge is tried in both directions
constexpr int SCENARIOS = 8;   // matches played by every copy
constexpr float SIGMA = 0.1f;  // size of the random nudges
constexpr float SHOT_COST = 0.0f;   // style: don't waste shots...
constexpr float PASS_BONUS = 0.0f;  // ...and keep the ball moving
constexpr uint32_t EXAM_SEED = 900000000;  // exam matches are never trained on

struct Result {
  int us = 0, them = 0, shotsUs = 0, shotsThem = 0, passes = 0;
  double territory = 0;  // -1 ball always at our end, +1 always at theirs
};

static Result playMatch(const Mind& us, const Mind& them, int side, uint32_t seed, int ticks) {
  Match m;
  startMatch(m, seed);
  Events ev;
  TeamAction now[2] = {}, next[2] = {};
  Result r;
  int64_t ballX = 0;
  while (m.tick < ticks) {
    if (m.tick % TICKS_PER_DECISION == 0)
      for (int t = 0; t < 2; t++) {
        now[t] = next[t];
        next[t] = think(lookFrom(m, t), t == side ? us : them);
      }
    step(m, now[0], now[1], ev);
    for (int i = 0; i < ev.n; i++) {
      const Event& e = ev.e[i];
      bool ours = teamOf(e.player) == side;
      if (e.type == EV_SHOT) (ours ? r.shotsUs : r.shotsThem)++;
      if (e.type == EV_CONTROL && ours && e.player != e.other && teamOf(e.other) == side) r.passes++;
    }
    ballX += side ? PITCH_L / 2 - m.ball.x : m.ball.x - PITCH_L / 2;
  }
  r.us = m.score[side];
  r.them = m.score[1 - side];
  r.territory = (double)ballX / ticks / (PITCH_L / 2);
  return r;
}

template <class F>
static void parallel(int n, F job) {
  std::atomic<int> next{0};
  std::vector<std::thread> pool;
  unsigned count = std::max(1u, std::thread::hardware_concurrency());
  for (unsigned t = 0; t < count; t++)
    pool.emplace_back([&] {
      for (int i; (i = next++) < n;) job(i);
    });
  for (auto& t : pool) t.join();
}

using Weights = std::vector<float>;
static Brain toBrain(const Weights& w, int back) {
  Brain b;
  b.back = (int16_t)back;
  for (int i = 0; i < N; i++) b.w[i] = (int16_t)std::lround(std::clamp(w[i], -60.f, 60.f) * 256);
  return b;
}

struct Squad {
  const char* file;
  const char* symbol;
  float attack, defence;  // personality: value of a goal scored / conceded
  int back = 0;           // and how many get behind the ball to defend
  Weights w = Weights(N), m = Weights(N), v = Weights(N);
  std::vector<Brain> past;
  int steps = 0;
  bool strong = false;  // beats the coaches; only a strong team may rest
};

static void learn(Squad& s, const Brain& rival, float progress, std::mt19937& rng) {
  std::normal_distribution<float> gauss;
  std::vector<Weights> nudge(PAIRS, Weights(N));
  for (auto& n : nudge)
    for (float& x : n) x = gauss(rng);

  // Everyone plays the same opponents with the same dice, so it is a fair test.
  Mind opponents[SCENARIOS];
  // A rival who never gets back: they must learn to punish that.
  Brain open = rival;
  open.back = 0;
  uint32_t seeds[SCENARIOS];
  int sides[SCENARIOS];
  for (int k = 0; k < SCENARIOS; k++) {
    seeds[k] = rng() % EXAM_SEED;
    sides[k] = rng() & 1;
    const Brain& old = s.past[rng() % s.past.size()];
    Mind menu[4] = {coach(ATTACKING), coach(PATIENT), learned(rival), learned(old)};
    if (s.strong) menu[k < 4 ? 0 : 1] = learned(rival);  // the coaches are easy now: study the rival
    opponents[k] = k == 5 ? coach(SOLO) : (k == 2 || k == 6 || k == 7 ? learned(open) : menu[k % 4]);
  }

  float help = std::max(0.f, 1 - 2 * progress);  // hints fade out by half way
  std::vector<float> fit(2 * PAIRS);
  parallel(2 * PAIRS, [&](int c) {
    Weights w = s.w;
    float sign = c % 2 ? -SIGMA : SIGMA;
    for (int i = 0; i < N; i++) w[i] += sign * nudge[c / 2][i];
    Brain b = toBrain(w, s.back);
    float total = 0;
    for (int k = 0; k < SCENARIOS; k++) {
      Result r = playMatch(learned(b), opponents[k], sides[k], seeds[k], HALF_TICKS);
      total += s.attack * r.us - s.defence * r.them;
      total += 0.05f * help * (r.shotsUs - r.shotsThem) + (0.3f + 2 * help) * r.territory;
      total += (1 - help) * (PASS_BONUS * r.passes - SHOT_COST * r.shotsUs);
    }
    fit[c] = total;
  });

  // Use rankings, not raw scores, so one lucky 8-0 cannot dominate.
  std::vector<int> order(2 * PAIRS);
  std::iota(order.begin(), order.end(), 0);
  std::sort(order.begin(), order.end(), [&](int a, int b) { return fit[a] < fit[b]; });
  std::vector<float> rank(2 * PAIRS);
  for (int i = 0; i < 2 * PAIRS; i++) rank[order[i]] = (float)i / (2 * PAIRS - 1) - 0.5f;

  s.steps++;
  float rate = 0.04f * (1 - 0.75f * progress);
  for (int i = 0; i < N; i++) {
    float g = 0;
    for (int p = 0; p < PAIRS; p++) g += (rank[2 * p] - rank[2 * p + 1]) * nudge[p][i];
    g = g / (2 * PAIRS * SIGMA) - 0.002f * s.w[i];
    s.m[i] = 0.9f * s.m[i] + 0.1f * g;
    s.v[i] = 0.99f * s.v[i] + 0.01f * g * g;
    float mh = s.m[i] / (1 - std::pow(0.9f, s.steps)), vh = s.v[i] / (1 - std::pow(0.99f, s.steps));
    s.w[i] += rate * mh / (std::sqrt(vh) + 1e-8f);
  }
}

struct Exam {
  double win = 0, draw = 0, scored = 0, conceded = 0;
};
static Exam exam(const Mind& us, const Mind& them, int n, uint32_t seed) {
  std::vector<Result> r(n);
  parallel(n, [&](int i) { r[i] = playMatch(us, them, i % 2, seed + i / 2, MATCH_TICKS); });
  Exam e;
  for (auto& x : r) {
    e.win += x.us > x.them;
    e.draw += x.us == x.them;
    e.scored += x.us;
    e.conceded += x.them;
  }
  e.win /= n, e.draw /= n, e.scored /= n, e.conceded /= n;
  return e;
}

static void writeBrain(const std::string& path, const char* symbol, const Weights& w, int back, const char* note) {
  FILE* f = fopen(path.c_str(), "w");
  if (!f) {
    perror(path.c_str());
    exit(1);
  }
  Brain b = toBrain(w, back);
  fprintf(f, "// Written by tools/train.cpp. %s\n#pragma once\n#include \"../core/brain.h\"\n", note);
  fprintf(f, "static const cf::Brain %s = {{", symbol);
  for (int i = 0; i < N; i++) fprintf(f, "%s%d,", i % 16 ? "" : "\n    ", b.w[i]);
  fprintf(f, "\n}, %d};\n", b.back);
  fclose(f);
}

static bool state(Squad& s, bool save) {
  std::string path = std::string("brains/") + s.file + ".weights";
  FILE* f = fopen(path.c_str(), save ? "wb" : "rb");
  if (!f) return false;
  size_t n = save ? fwrite(s.w.data(), sizeof(float), N, f) : fread(s.w.data(), sizeof(float), N, f);
  fclose(f);
  return n == (size_t)N;
}

int main(int argc, char** argv) {
  int generations = argc > 1 ? atoi(argv[1]) : 400;
  bool resume = argc > 2 && !strcmp(argv[2], "--resume");
  std::mt19937 rng(resume ? 77 : 2026);
  std::normal_distribution<float> gauss;

  Squad squad[2];
  squad[0].file = "c3", squad[0].symbol = "BRAIN_C3", squad[0].attack = 1.6f, squad[0].defence = 0.6f, squad[0].back = 2;
  squad[1].file = "c6", squad[1].symbol = "BRAIN_C6", squad[1].attack = 0.8f, squad[1].defence = 1.3f, squad[1].back = 3;
  for (Squad& s : squad) {
    for (float& x : s.w) x = 0.3f * gauss(rng);
    if (resume && !state(s, false)) {
      fprintf(stderr, "nothing to resume for %s\n", s.file);
      return 1;
    }
    s.past.push_back(toBrain(s.w, s.back));
  }
  if (!resume) writeBrain("brains/baby.h", "BRAIN_BABY", squad[0].w, 0, "Untrained: random weights.");
  FILE* log = fopen("brains/progress.csv", resume ? "a" : "w");
  if (!log) {
    perror("brains/progress.csv");
    return 1;
  }
  if (!resume) fprintf(log, "generation,team,win_vs_attacking,win_vs_patient,scored,conceded,derby\n");

  printf("%d weights per brain, %u threads\n", N, std::thread::hardware_concurrency());
  int resting = -1;  // which team is the clear favourite, if any
  double bestGap = 1, bestWeakest = 0;
  bool anyStrong = false;
  auto begin = std::chrono::steady_clock::now();
  for (int g = 0; g <= generations; g++) {
    Brain now[2] = {toBrain(squad[0].w, squad[0].back), toBrain(squad[1].w, squad[1].back)};
    double derby = 0.5;  // share of points C3 takes against C6
    if (g % 5 == 0 || g == generations) {
      Exam d = exam(learned(now[0]), learned(now[1]), 200, EXAM_SEED + 2000);
      derby = d.win + d.draw / 2;
      resting = derby > 0.57 ? 0 : (derby < 0.43 ? 1 : -1);
    }
    if (g % 20 == 0 || g == generations) {
      double weakest = 1;
      double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
      printf("gen %4d %5.0fs", g, sec);
      for (Squad& s : squad) {
        Brain b = toBrain(s.w, s.back);
        Exam a = exam(learned(b), coach(ATTACKING), 200, EXAM_SEED);
        Exam p = exam(learned(b), coach(PATIENT), 200, EXAM_SEED + 1000);
        double worst = std::min(a.win + a.draw / 2, p.win + p.draw / 2);
        weakest = std::min(weakest, worst);
        s.strong = worst > 0.85;
        double scored = (a.scored + p.scored) / 2, conceded = (a.conceded + p.conceded) / 2;
        fprintf(log, "%d,%s,%.3f,%.3f,%.2f,%.2f,%.3f\n", g, s.file, a.win, p.win, scored, conceded,
                &s == squad ? derby : 1 - derby);
        printf(" | %s wins %3.0f%% / %3.0f%%  goals %.1f-%.1f", s.file, 100 * a.win, 100 * p.win, scored, conceded);
        s.past.push_back(b);
        writeBrain(std::string("build/") + s.file + "-latest.h", s.symbol, s.w, s.back, "Latest, not matched.");
        writeBrain(std::string("build/") + s.file + "-g" + std::to_string(g) + ".h", s.symbol, s.w, s.back, "Snapshot.");
      }
      // Save the newest strong pair that is close, or the closest pair so far.
      // Until there is a strong pair: the best one so far, so a short run is never wasted.
      double gap = std::abs(derby - 0.5);
      bool strong = weakest > 0.85;
      bool keep = g == 0 || (strong ? !anyStrong || gap < 0.08 || gap < bestGap : !anyStrong && weakest > bestWeakest);
      if (keep) {
        if (strong && g > 0) bestGap = gap;
        if (strong) anyStrong = true;
        bestWeakest = weakest;
        for (Squad& s : squad) {
          writeBrain(std::string("brains/") + s.file + ".h", s.symbol, s.w, s.back, "Saved as an evenly matched pair.");
          state(s, true);
        }
      }
      printf(" | derby %2.0f-%2.0f%s\n", 100 * derby, 100 - 100 * derby, keep ? " saved" : "");
      fflush(stdout);
      fflush(log);
    }
    if (g == generations) break;
    for (int t = 0; t < 2; t++)
      if (t != resting || !squad[t].strong) learn(squad[t], now[1 - t], resume ? 0.5f + 0.5f * g / generations : (float)g / generations, rng);
  }
  fclose(log);
}
