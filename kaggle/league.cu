// Trains both teams on Kaggle's two graphics cards: C3 on the first, C6 on the second.
//   league <hours> <pairs> <folder with c3.weights and c6.weights> [seed]
// Same method as tools/train.cpp (evolution strategies), with many more copies
// and a league of opponents: the rival now, the rival's past, his own past, coaches.
// Weights files always hold 12-neuron brains at the start; NEURONS can be bigger.
#include <algorithm>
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
#include <cuda_runtime.h>
#include "core/brain.h"
using namespace cf;

constexpr int N = BRAIN_SIZE, SCENARIOS = 16;
constexpr uint32_t EXAM_SEED = 900000000;
using Weights = std::vector<float>;

struct Job { int us, them, side, ticks; uint32_t seed; };  // them < 0: a coach
struct Result { int us, them, shots, passes; float territory; };
struct RawBrain { int16_t w[N]; int16_t back; };
static_assert(sizeof(RawBrain) == sizeof(Brain), "same layout");

__global__ void playAll(const Job* jobs, const RawBrain* raw, Result* out, int n) {
  int id = blockIdx.x * blockDim.x + threadIdx.x;
  if (id >= n) return;
  Job j = jobs[id];
  const Brain* brains = (const Brain*)raw;
  Match m;
  startMatch(m, j.seed);
  TeamAction now[2] = {}, next[2] = {};
  Events ev;
  Result r = {0, 0, 0, 0, 0};
  int64_t x = 0;
  while (m.tick < j.ticks) {
    if (m.tick % TICKS_PER_DECISION == 0)
      for (int t = 0; t < 2; t++) {
        now[t] = next[t];
        int who = t == j.side ? j.us : j.them;
        Mind mind;
        mind.brain = who >= 0 ? brains + who : nullptr;
        if (who == -2) mind.style = PATIENT; else if (who == -3) mind.style = SOLO; else mind.style = ATTACKING;
        next[t] = think(lookFrom(m, t), mind);
      }
    step(m, now[0], now[1], ev);
    for (int i = 0; i < ev.n; i++) {
      bool ours = teamOf(ev.e[i].player) == j.side;
      if (ours && ev.e[i].type == EV_SHOT) r.shots++;
      if (ours && ev.e[i].type == EV_PASS) r.passes++;
    }
    x += j.side ? PITCH_L / 2 - m.ball.x : m.ball.x - PITCH_L / 2;
  }
  r.us = m.score[j.side], r.them = m.score[1 - j.side];
  r.territory = (float)((double)x / j.ticks / (PITCH_L / 2));
  out[id] = r;
}

static int BATCH = 8192, BLOCK = 64;
static void check(cudaError_t e) { if (e) { fprintf(stderr, "CUDA: %s\n", cudaGetErrorString(e)); exit(1); } }
static std::vector<Result> play(int gpu, const std::vector<Job>& jobs, const std::vector<RawBrain>& brains) {
  check(cudaSetDevice(gpu));
  std::vector<Result> r(jobs.size());
  Job* j; RawBrain* b; Result* o;
  check(cudaMalloc(&b, brains.size() * sizeof(RawBrain)));
  check(cudaMemcpy(b, brains.data(), brains.size() * sizeof(RawBrain), cudaMemcpyHostToDevice));
  check(cudaMalloc(&j, jobs.size() * sizeof(Job)));
  check(cudaMemcpy(j, jobs.data(), jobs.size() * sizeof(Job), cudaMemcpyHostToDevice));
  check(cudaMalloc(&o, jobs.size() * sizeof(Result)));
  for (int at = 0; at < (int)jobs.size(); at += BATCH) {
    int n = std::min(BATCH, (int)jobs.size() - at);
    playAll<<<(n + BLOCK - 1) / BLOCK, BLOCK>>>(j + at, b, o + at, n);
    check(cudaGetLastError());
    check(cudaDeviceSynchronize());
  }
  check(cudaMemcpy(r.data(), o, r.size() * sizeof(Result), cudaMemcpyDeviceToHost));
  cudaFree(j), cudaFree(b), cudaFree(o);
  return r;
}

static RawBrain toBrain(const Weights& w, int back) {
  RawBrain b;
  b.back = (int16_t)back;
  for (int i = 0; i < N; i++) b.w[i] = (int16_t)std::lround(std::clamp(w[i], -60.f, 60.f) * 256);
  return b;
}

struct Squad {
  const char* name; float attack, defence; int back;
  Weights w = Weights(N), m = Weights(N), v = Weights(N);
  RawBrain today;
  std::vector<RawBrain> past;
  int steps = 0;
  std::mt19937 rng;
};

// Reads a 12-neuron brain. Extra neurons start connected to nothing, so it plays the same.
static void load(Squad& s, const std::string& path) {
  constexpr int OLD = 12;
  std::vector<float> f(OLD * (BALL_IN + 1) + BALL_IN + OLD * (MOVE_IN + 1) + MOVE_IN);
  FILE* p = fopen(path.c_str(), "rb");
  if (!p || fread(f.data(), 4, f.size(), p) != f.size()) { fprintf(stderr, "cannot read %s\n", path.c_str()); exit(1); }
  fclose(p);
  std::normal_distribution<float> gauss;
  size_t from = 0, to = 0;
  for (int in : {BALL_IN, MOVE_IN}) {
    for (int h = 0; h < HIDDEN; h++)
      for (int i = 0; i <= in; i++) s.w[to++] = h < OLD ? f[from++] : (i < in ? 0.3f * gauss(s.rng) : 0);
    for (int i = 0; i < in; i++) s.w[to++] = f[from++];
  }
}
static void save(const Squad& s, const std::string& tag) {
  FILE* p = fopen((std::string(s.name) + "-" + tag + ".weights").c_str(), "wb");
  fwrite(s.w.data(), 4, N, p);
  fclose(p);
}

static void learn(int gpu, Squad& s, const std::vector<RawBrain>& rivals, float progress, int pairs) {
  std::normal_distribution<float> gauss;
  float sigma = 0.1f - 0.05f * progress;
  std::vector<float> nudge((size_t)pairs * N);
  for (float& x : nudge) x = gauss(s.rng);
  std::vector<RawBrain> brains;
  Weights w(N);
  for (int c = 0; c < 2 * pairs; c++) {
    for (int i = 0; i < N; i++) w[i] = s.w[i] + (c % 2 ? -sigma : sigma) * nudge[(size_t)(c / 2) * N + i];
    brains.push_back(toBrain(w, s.back));
  }
  auto put = [&](RawBrain b) { brains.push_back(b); return (int)brains.size() - 1; };
  auto old = [&](const std::vector<RawBrain>& v) { return v[s.rng() % v.size()]; };
  RawBrain open = rivals.back();
  open.back = 0;
  int now = put(rivals.back()), lazy = put(open);
  int who[SCENARIOS] = {now, now, now, now, now, lazy, lazy, lazy, put(old(rivals)), put(old(rivals)), put(old(rivals)), put(old(rivals)), put(old(s.past)), -1, -2, -3};
  std::vector<Job> jobs;
  uint32_t seed[SCENARIOS];
  int side[SCENARIOS];
  for (int k = 0; k < SCENARIOS; k++) seed[k] = s.rng() % EXAM_SEED, side[k] = s.rng() & 1;
  for (int k = 0; k < SCENARIOS; k++)  // neighbours play the same opponent: faster on the card
    for (int c = 0; c < 2 * pairs; c++) jobs.push_back({c, who[k], side[k], HALF_TICKS, seed[k]});
  std::vector<Result> r = play(gpu, jobs, brains);
  std::vector<float> fit(2 * pairs), rank(2 * pairs);
  for (size_t i = 0; i < jobs.size(); i++) fit[jobs[i].us] += s.attack * r[i].us - s.defence * r[i].them + 0.3f * r[i].territory;
  std::vector<int> order(2 * pairs);
  std::iota(order.begin(), order.end(), 0);
  std::sort(order.begin(), order.end(), [&](int a, int b) { return fit[a] < fit[b]; });
  for (int i = 0; i < 2 * pairs; i++) rank[order[i]] = (float)i / (2 * pairs - 1) - 0.5f;
  s.steps++;
  float rate = 0.02f * (1 - 0.8f * progress);
  std::vector<float> g(N);
  for (int p = 0; p < pairs; p++) {
    float d = rank[2 * p] - rank[2 * p + 1];
    for (int i = 0; i < N; i++) g[i] += d * nudge[(size_t)p * N + i];
  }
  for (int i = 0; i < N; i++) {
    float x = g[i] / (2 * pairs * sigma) - 0.0005f * s.w[i];
    s.m[i] = 0.9f * s.m[i] + 0.1f * x;
    s.v[i] = 0.99f * s.v[i] + 0.01f * x * x;
    s.w[i] += rate * s.m[i] / (1 - std::pow(0.9f, s.steps)) / (std::sqrt(s.v[i] / (1 - std::pow(0.99f, s.steps))) + 1e-8f);
  }
}

// Full matches on fresh dice, every one played from both sides.
static void exam(int gpu, const char* what, RawBrain a, RawBrain b, int coach, int n, std::string& text) {
  std::vector<Job> jobs;
  for (int i = 0; i < n; i++) jobs.push_back({0, coach ? coach : 1, i & 1, MATCH_TICKS, EXAM_SEED + i / 2});
  std::vector<Result> r = play(gpu, jobs, {a, b});
  double win = 0, lose = 0, f = 0, c = 0, sq = 0, pass = 0, shots = 0;
  for (auto& x : r) { double d = x.us - x.them; win += d > 0, lose += d < 0, f += x.us, c += x.them, sq += d * d, pass += x.passes, shots += x.shots; }
  double gd = (f - c) / n;
  char line[200];
  snprintf(line, sizeof line, "  %-18s won %4.1f%% lost %4.1f%% goals %.2f-%.2f diff %+.3f +-%.3f shots %.1f passes %.0f\n", what, 100 * win / n, 100 * lose / n, f / n, c / n, gd, std::sqrt((sq / n - gd * gd) / n), shots / n, pass / n);
  text += line;
}

int main(int argc, char** argv) {
  double hours = atof(argv[1]);
  int pairs = atoi(argv[2]);
  std::string dir = argv[3];
  int seed = argc > 4 ? atoi(argv[4]) : 1;
  Squad q[2] = {{"c3", 1.6f, 0.6f, 2}, {"c6", 0.8f, 1.3f, 3}};
  for (int t = 0; t < 2; t++) {
    q[t].rng.seed(seed * 100 + t);
    load(q[t], dir + "/" + q[t].name + ".weights");
    q[t].today = toBrain(q[t].w, q[t].back);
    q[t].past.push_back(q[t].today);
  }
  auto begin = std::chrono::steady_clock::now();
  auto since = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count(); };
  printf("%d neurons, %d weights, %d copies x %d matches per team and generation\n", HIDDEN, N, 2 * pairs, SCENARIOS);
  {  // which way of filling the card is fastest here?
    std::vector<Job> jobs;
    for (int i = 0; i < 16384; i++) jobs.push_back({0, 1, i & 1, HALF_TICKS, (uint32_t)i + 1});
    double best = 1e9; int b0 = BATCH, b1 = BLOCK;
    for (int batch : {4096, 8192, 16384}) for (int block : {32, 128}) {
      BATCH = batch, BLOCK = block;
      double t0 = since(); play(0, jobs, {q[0].today, q[1].today}); double s = since() - t0;
      printf("batch %d block %d: %.0f halves/s\n", batch, block, 16384 / s); fflush(stdout);
      if (s < best) best = s, b0 = batch, b1 = block;
    }
    BATCH = b0, BLOCK = b1;
  }
  begin = std::chrono::steady_clock::now();
  double nextExam = 0, every = std::min(1200.0, hours * 3600 / 4);
  for (int g = 0;; g++) {
    float progress = (float)std::min(1.0, since() / (hours * 3600));
    bool last = progress >= 1;
    if (since() >= nextExam || last) {
      nextExam += every;
      RawBrain n3 = toBrain(q[0].w, q[0].back), n6 = toBrain(q[1].w, q[1].back);
      std::string a, b;
      int n = last ? 8192 : 2048;
      std::thread x([&] { exam(0, "new C3 v new C6", n3, n6, 0, n, a); exam(0, "new C3 v today C6", n3, q[1].today, 0, n, a); exam(0, "new C3 v today C3", n3, q[0].today, 0, n, a); });
      std::thread y([&] { exam(1, "new C6 v today C3", n6, q[0].today, 0, n, b); exam(1, "new C6 v today C6", n6, q[1].today, 0, n, b); exam(1, "new C6 v coach", n6, n6, -1, n, b); });
      x.join(), y.join();
      printf("gen %d, %.2f h\n%s%s", g, since() / 3600, a.c_str(), b.c_str());
      fflush(stdout);
      for (Squad& s : q) save(s, "g" + std::to_string(g)), save(s, "latest");
    }
    if (last) break;
    RawBrain now[2] = {toBrain(q[0].w, q[0].back), toBrain(q[1].w, q[1].back)};
    std::vector<RawBrain> r0 = q[1].past, r1 = q[0].past;
    r0.push_back(now[1]), r1.push_back(now[0]);
    std::thread x([&] { learn(0, q[0], r0, progress, pairs); });
    std::thread y([&] { learn(1, q[1], r1, progress, pairs); });
    x.join(), y.join();
    if (g % 25 == 24) for (int t = 0; t < 2; t++) q[t].past.push_back(now[t]);
  }
}
