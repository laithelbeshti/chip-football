// Teaches a newborn brain to copy a coach: watch, predict his choice, correct.
//   copy attacking|patient OUT.weights
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>
struct Seen { int option; int32_t in[18]; };
static std::vector<Seen> seen;
#define SPY(o, x) do { Seen q; q.option = o; for (int z = 0; z < 18; z++) q.in[z] = x[z]; seen.push_back(q); } while (0)
#include "../core/brain.h"
using namespace cf;
struct Example { int n, best; std::vector<float> x; };
static double cosine(double ax, double ay, double bx, double by) { double l = hypot(ax, ay) * hypot(bx, by); return l < 1e-6 ? -1 : (ax * bx + ay * by) / l; }
struct Net {
  int in; std::vector<double> w, m, v; long t = 0;
  Net(int i, std::mt19937& r) : in(i), w(netSize(i)), m(w.size()), v(w.size()) { std::normal_distribution<double> g(0, .3); for (auto& x : w) x = g(r); }
  double fwd(const float* x, double* h) { double o = 0; const double* p = w.data(); for (int k = 0; k < HIDDEN; k++) { double s = 0; for (int i = 0; i < in; i++) s += *p++ * x[i]; h[k] = s; o += std::fmax(-1, std::fmin(1, s)) * *p++; } for (int i = 0; i < in; i++) o += *p++ * x[i]; return o; }
  double train(const std::vector<Example*>& batch, double rate) {
    std::vector<double> g(w.size()); double hit = 0;
    for (auto* e : batch) {
      std::vector<double> s(e->n), h(e->n * HIDDEN); double mx = -1e9, z = 0; int am = 0;
      for (int o = 0; o < e->n; o++) { s[o] = fwd(&e->x[o * in], &h[o * HIDDEN]); if (s[o] > mx) mx = s[o], am = o; }
      hit += am == e->best;
      for (auto& q : s) z += q = std::exp(q - mx);
      for (int o = 0; o < e->n; o++) { double d = s[o] / z - (o == e->best); const float* x = &e->x[o * in]; double* p = g.data(); const double* q = w.data();
        for (int k = 0; k < HIDDEN; k++) { double a = h[o * HIDDEN + k], vv = q[k * (in + 1) + in]; if (std::fabs(a) < 1) for (int i = 0; i < in; i++) p[k * (in + 1) + i] += d * vv * x[i]; p[k * (in + 1) + in] += d * std::fmax(-1, std::fmin(1, a)); }
        for (int i = 0; i < in; i++) p[HIDDEN * (in + 1) + i] += d * x[i]; }
    }
    t++;
    for (size_t i = 0; i < w.size(); i++) { double q = g[i] / batch.size() + 1e-4 * w[i]; m[i] = .9 * m[i] + .1 * q; v[i] = .999 * v[i] + .001 * q * q; w[i] -= rate * (m[i] / (1 - std::pow(.9, t))) / (std::sqrt(v[i] / (1 - std::pow(.999, t))) + 1e-8); }
    return hit / batch.size();
  }
};
int main(int argc, char** argv) {
  if (argc < 3) return 1;
  Style s = !strcmp(argv[1], "patient") ? PATIENT : ATTACKING; std::mt19937 r(s.line);
  Net ball(BALL_IN, r), move(MOVE_IN, r); std::vector<Example> eb, em;
  auto brain = [&] { Brain b; for (int i = 0; i < BRAIN_SIZE; i++) { double x = i < netSize(BALL_IN) ? ball.w[i] : move.w[i - netSize(BALL_IN)]; b.w[i] = (int16_t)std::lround(std::fmax(-60, std::fmin(60, x)) * 256); } return b; };
  for (int round = 0; round < 14; round++) {
    Brain now = brain(); double gf = 0, ga = 0; const int games = 40;
    for (int i = 0; i < games; i++) {
      Match m; startMatch(m, 7000 + round * 100 + i); Events ev; TeamAction a[2] = {}, b[2] = {};
      while (!finished(m)) {
        if (m.tick % 2 == 0) {
          View v = lookFrom(m, 0); TeamAction want = think(v, s); a[0] = b[0]; a[1] = b[1];
          seen.clear(); TeamAction mine = think(v, now);
          b[0] = round == 0 || r() % 4 == 0 ? want : mine; b[1] = think(lookFrom(m, 1), i % 3 ? ATTACKING : PATIENT);
          if (m.pause) { a[0] = b[0]; }
          Vec go = insidePitch({v.ball.x + v.ballVel.x * 6, v.ball.y + v.ballVel.y * 6});
          for (size_t q = 0; q + 9 < seen.size() && !m.pause; q += 10) {  // players without the ball
            if (r() % 8) continue;
            int idx = 0, me = 0; for (int j = 1; j < TEAM; j++) if (v.owner != j) { if (idx == (int)(q / 10)) me = j; idx++; }
            const PlayerAction& w = want.p[me]; Vec p = v.me[me]; int best = 8;
            if (hypot(w.mx, w.my) > 20) { double bc = -2; for (int o = 0; o < 8; o++) { double c = cosine(w.mx, w.my, COMPASS[o].x, COMPASS[o].y); if (c > bc) bc = c, best = o; } if (cosine(w.mx, w.my, go.x - p.x, go.y - p.y) > .985 && hypot(w.mx, w.my) > 110) best = 9; }
            Example e; e.n = 10; e.best = best; for (int o = 0; o < 10; o++) for (int z = 0; z < MOVE_IN; z++) e.x.push_back(seen[q + o].in[z] / 1024.f); em.push_back(e);
          }
          int me = v.owner;
          if (me >= 0 && me < TEAM && !m.pause && v.held >= 2) {
            const PlayerAction& w = want.p[me]; Example e; e.n = 0; e.best = -1; double bc = -2;
            auto add = [&](OptionType t, Vec to, double fit) { int32_t in[BALL_IN]; ballInputs(v, me, t, to, in); for (int z : in) e.x.push_back(z / 1024.f); if (fit > bc) bc = fit, e.best = e.n; e.n++; };
            bool kick = w.power > 0, shoot = w.power == 255;
            if (me == 0) { if (v.held < KEEPER_HOLD / 3) add(RUN, v.me[0], kick ? -1.5 : 1); }
            else { for (Vec d : COMPASS) add(RUN, insideZone(insidePitch({v.me[me].x + d.x * 3, v.me[me].y + d.y * 3}), me), kick ? -1.5 : cosine(w.mx, w.my, d.x, d.y));
              for (int side = -1; side <= 1 && dist(v.ball, GOAL_THEIRS) < SHOT_RANGE; side += 2) { Vec c = {PITCH_L, PITCH_W / 2 + side * (GOAL_HALF - 400)}; add(SHOOT, c, shoot ? cosine(w.kx, w.ky, c.x - v.ball.x, c.y - v.ball.y) + 1 : -1.5); } }
            for (int j = 1; j < TEAM; j++) if (j != me) { Vec t = insidePitch({v.me[j].x + v.meVel[j].x * 8, v.me[j].y + v.meVel[j].y * 8}); add(PASS, t, kick && !shoot ? cosine(w.kx, w.ky, t.x - v.ball.x, t.y - v.ball.y) + 1 : -1.5); }
            if (kick || me) eb.push_back(e);
          }
        }
        step(m, a[0], a[1], ev);
      }
      gf += m.score[0]; ga += m.score[1];
    }
    double hb = 0, hm = 0; int steps = 1500;
    for (int k = 0; k < steps; k++) { std::vector<Example*> x, y; for (int j = 0; j < 64; j++) x.push_back(&eb[r() % eb.size()]), y.push_back(&em[r() % em.size()]); double rate = .01 * (1 - .9 * (round + (double)k / steps) / 14); hb += ball.train(x, rate); hm += move.train(y, rate); }
    printf("round %2d: score %.1f-%.1f, guesses the coach: with ball %.0f%%, without %.0f%%\n", round, gf / games, ga / games, 100 * hb / steps, 100 * hm / steps); fflush(stdout);
  }
  std::vector<float> f; for (double x : ball.w) f.push_back(x); for (double x : move.w) f.push_back(x);
  FILE* o = fopen(argv[2], "wb"); fwrite(f.data(), 4, f.size(), o); fclose(o);
}
