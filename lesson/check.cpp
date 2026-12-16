// Prints a hash for every match, made from every tick. check.js must print the same.
#include <cstdio>
#include "../core/brain.h"
using namespace cf;
int main() {
  static Brain b[5];
  FILE* f = fopen("../build/lesson-brains.txt", "r");
  for (Brain& x : b) { int v; for (int i = 0; i < BRAIN_SIZE; i++) { if (fscanf(f, "%d", &v) != 1) return 1; x.w[i] = (int16_t)v; } if (fscanf(f, "%d", &v) != 1) return 1; x.back = (int16_t)v; }
  static_assert(sizeof(Match) == 108 * 4, "108 numbers");
  Mind minds[7] = {learned(b[0]), learned(b[1]), learned(b[2]), learned(b[3]), learned(b[4]), coach(ATTACKING), coach(PATIENT)};
  int seen[16] = {};
  for (int k = 0; k < 196; k++) {
    Match m; startMatch(m, 1000 + k * 7919u * (k % 3 ? 1 : 400000u));
    TeamAction now[2] = {}, next[2] = {}; Events ev; uint32_t h = 2166136261u;
    while (!finished(m)) {
      if (m.tick % 2 == 0) for (int t = 0; t < 2; t++) { now[t] = next[t]; next[t] = think(lookFrom(m, t), minds[t ? k / 7 % 7 : k % 7]); }
      step(m, now[0], now[1], ev); h = (h ^ hashMatch(m)) * 16777619u;
      for (int i = 0; i < ev.n; i++) seen[ev.e[i].type]++;
    }
    printf("%d %d-%d %08x %08x\n", k, (int)m.score[0], (int)m.score[1], hashMatch(m), h);
  }
  for (int n : seen) printf("%d ", n);
  puts("");
}
