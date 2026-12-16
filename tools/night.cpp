// Simulates nights of on-chip learning on the laptop.
//   night [practice matches per night]
// Tries several settings, each on separate simulated nights, and then measures
// the new brain on matches it has never seen. The rival does not learn here, so
// any gain comes from the learning.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <vector>

#include "../brains/c3.h"
#include "../brains/c6.h"
#include "../core/learner.h"

using namespace cf;

struct Score {
  double points = 0, goals = 0;
};

// Full matches of `brain` (playing as `team`) against a fixed opponent.
static Score measure(const Brain& brain, const Mind& opponent, int team, int n) {
  Score s;
  for (int i = 0; i < n; i++) {
    Match m;
    startMatch(m, 700000000u + i);
    Events ev;
    TeamAction now[2] = {}, next[2] = {};
    while (!finished(m)) {
      if (m.tick % TICKS_PER_DECISION == 0)
        for (int t = 0; t < 2; t++) {
          now[t] = next[t];
          next[t] = t == team ? think(lookFrom(m, t), brain) : think(lookFrom(m, t), opponent);
        }
      step(m, now[0], now[1], ev);
    }
    int d = m.score[team] - m.score[1 - team];
    s.points += d > 0 ? 1 : (d == 0 ? 0.5 : 0);
    s.goals += d;
  }
  s.points /= n, s.goals /= n;
  return s;
}

int main(int argc, char** argv) {
  uint32_t night = argc > 1 ? atoi(argv[1]) : 5000;
  struct Option {
    const char* name;
    int pairs, nudge, stride, updates, examMatches, passMark;
  };
  const std::vector<Option> options = {
      {"small steps ", 24, 26, 6, 8, 100, 10},
      {"medium steps", 24, 26, 12, 8, 100, 10},
      {"big steps   ", 24, 26, 24, 8, 100, 10},
      {"big nudges  ", 24, 50, 12, 8, 100, 10},
      {"large batch ", 64, 26, 24, 4, 100, 10},
  };
  constexpr int NIGHTS = 4, CHECK = 400;
  const Brain* brains[2] = {&BRAIN_C3, &BRAIN_C6};
  Score before[2];
  struct Run {
    Score after;
    uint32_t exams, promotions;
  };
  std::vector<Run> runs(options.size() * 2 * NIGHTS);

  std::atomic<int> next{0};
  auto worker = [&] {
    for (int j; (j = next++) < (int)runs.size() + 2;) {
      if (j < 2) {
        before[j] = measure(*brains[j], learned(*brains[1 - j]), j, CHECK);
        continue;
      }
      int k = j - 2, team = k / NIGHTS % 2;
      const Option& o = options[k / (2 * NIGHTS)];
      LearnerSettings s;
      s.pairs = o.pairs, s.nudge = o.nudge, s.stride = o.stride;
      s.updates = o.updates, s.examMatches = o.examMatches, s.passMark = o.passMark;
      s.attack = team ? 80 : 160, s.defence = team ? 130 : 60;
      auto l = std::make_unique<Learner>();
      l->begin(*brains[team], *brains[1 - team], s, 1000 + k * 7919);
      while (l->matches < night) l->update();
      runs[k] = {measure(l->champion, learned(*brains[1 - team]), team, CHECK), l->exams, l->promotions};
    }
  };
  std::vector<std::thread> pool;
  for (unsigned t = 0; t < std::thread::hardware_concurrency(); t++) pool.emplace_back(worker);
  for (auto& t : pool) t.join();

  printf("One night = %u practice matches. Derby points: 50%% means even.\n", night);
  printf("Before: C3 United %.0f%%, Sporting C6 %.0f%%\n", 100 * before[0].points, 100 * before[1].points);
  for (size_t o = 0; o < options.size(); o++)
    for (int team = 0; team < 2; team++) {
      printf("%s %s after each night:", options[o].name, team ? "Sporting C6" : "C3 United  ");
      double mean = 0;
      int passed = 0, sat = 0;
      for (int n = 0; n < NIGHTS; n++) {
        const Run& r = runs[(o * 2 + team) * NIGHTS + n];
        printf(" %3.0f%%", 100 * r.after.points);
        mean += r.after.points / NIGHTS;
        passed += r.promotions, sat += r.exams;
      }
      printf("   average %+.0f, exams passed %d of %d\n", 100 * (mean - before[team].points), passed, sat);
    }
}
