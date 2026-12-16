// Measures how much the game looks like real football.
//   g++ -std=c++17 -O2 -o build/stats tools/stats.cpp && ./build/stats
#include <cmath>
#include <cstdio>
#ifndef C3
#define C3 "../brains/c3.h"
#define C6 "../brains/c6.h"
#endif
#include C3
#include C6
using namespace cf;
#ifdef COACHES
#define MIND3 ATTACKING
#define MIND6 PATIENT
#else
#define MIND3 BRAIN_C3
#define MIND6 BRAIN_C6
#endif
int main() {
  const int n = 300;
  double goals = 0, shots = 0, onT = 0, saves = 0, shotD = 0, far = 0, tackles = 0, inter = 0, passes = 0, done = 0, passL = 0, kPass = 0, kDone = 0, wall = 0, gk = 0;
  double kHold = 0, oHold = 0, loose = 0, play = 0, path = 0, turn = 0, moving = 0, sprint = 0, still = 0, crowd = 0, ballV = 0, width = 0, len = 0, spells = 0, hold1 = 0;
  double gAfterPass = 0, flips = 0, fastPass = 0, nil = 0, gap[2] = {};
  long outSamples = 0, teamSamples = 0;
  double cnt[16] = {}, lobs = 0, air = 0, all = 0, dead = 0;
  for (int i = 0; i < n; i++) {
    Match m; startMatch(m, 40000 + i); Events ev;
    TeamAction now[2] = {}, next[2] = {};
    bool passed = false, fp = false, kp = false, shot = false; Vec from{}; int own = -1, spell = 0; Vec old[PLAYERS] = {};
    while (!finished(m)) {
      if (m.tick % 2 == 0) { now[0] = next[0], now[1] = next[1]; next[0] = think(lookFrom(m, 0), MIND3); next[1] = think(lookFrom(m, 1), MIND6); }
      int pz = m.pause; 
      step(m, now[0], now[1], ev);
      for (int k = 0; k < ev.n; k++) { cnt[ev.e[k].type]++; lobs += ev.e[k].type == EV_PASS && m.vz > 200; }
      all++; dead += m.dead != 0; air += m.z > 0;
      if (pz > 0) { fp = passed = shot = false; continue; }
      if (m.dead) { if (ev.n) fp = passed = false; for (int k = 0; k < ev.n; k++) tackles += ev.e[k].type == EV_TACKLE, gk += ev.e[k].type == EV_GOALKICK, wall += ev.e[k].type == EV_KICKIN; own = -1; continue; }
      play++;
      if (m.owner < 0) { loose++; ballV += length(m.ballVel); }
      else (isKeeper(m.owner) ? kHold : oHold)++;
      if (m.owner != own) { if (own >= 0 && !isKeeper(own)) { spells++; hold1 += spell; } own = m.owner; spell = 0; } else spell++;
      int near = 0;
      for (int p = 0; p < PLAYERS; p++) {
        if (dist(m.pl[p].pos, m.ball) < 3000) near++;
        if (isKeeper(p)) continue;
        int v = length(m.pl[p].vel); outSamples++; path += v; sprint += v > 250; still += v < 40;
        if (m.tick % 4 == 0) { Vec a = old[p], b = m.pl[p].vel; if (length(a) > 100 && length(b) > 100) { moving++; double an = fabs(atan2((double)a.x * b.y - (double)a.y * b.x, (double)a.x * b.x + (double)a.y * b.y)) * 57.3; turn += an; flips += an > 90; } old[p] = b; }
      }
      crowd += near;
      if (m.tick % 10 == 0) for (int t = 0; t < 2; t++) { int x0 = 1 << 30, x1 = 0, y0 = 1 << 30, y1 = 0; for (int j = 1; j < TEAM; j++) { Vec p = m.pl[t * TEAM + j].pos; if (p.x < x0) x0 = p.x; if (p.x > x1) x1 = p.x; if (p.y < y0) y0 = p.y; if (p.y > y1) y1 = p.y; } len += x1 - x0; width += y1 - y0; teamSamples++; }
      for (int k = 0; k < ev.n; k++) {
        const Event& e = ev.e[k]; int t = teamOf(e.player); bool mate = e.player != e.other && t == teamOf(e.other);
        if (e.type == EV_PASS) { passed = true; from = m.ball; kp = isKeeper(e.player); passes++; kPass += kp; fastPass += length(m.ballVel) >= FAST_BALL; }
        if (e.type == EV_SHOT) { shots++; int d = dist(m.ball, {t ? 0 : PITCH_L, PITCH_W / 2}); shotD += d; far += d > 12000; passed = false; shot = true; }
        if (e.type == EV_SAVE) { saves++; onT++; }
        if (e.type == EV_GOAL) { goals++; onT++; gAfterPass += fp; }
        if (e.type == EV_TACKLE) tackles++;
        if (e.type == EV_GOALKICK) gk++;
        if (e.type == EV_KICKIN) { wall++; fp = passed = false; continue; }
        if (e.type == EV_CONTROL && e.player != e.other) { if (passed && mate) { done++; kDone += kp; passL += dist(from, m.ball); fp = true; } else { fp = false; if (!mate) inter++; } }
        if (e.type == EV_TACKLE || e.type == EV_SAVE || e.type == EV_GOALKICK) fp = false;
        if (e.type != EV_PASS && e.type != EV_SHOT) passed = false;
      }
    }
    nil += m.score[0] + m.score[1] == 0; gap[0] += m.score[0]; gap[1] += m.score[1];
  }
  double min = n * 4.0;
  printf("GOALS     %.1f a match (%.1f - %.1f), %.2f a minute, 0-0 in %.0f%%\n", goals / n, gap[0] / n, gap[1] / n, goals / min, 100 * nil / n);
  printf("SHOTS     %.1f a match, %.0f%% on target, %.0f%% scored, keepers save %.0f%% of those on target, from %.1f m, %.0f%% beyond 12 m\n", shots / n, 100 * onT / shots, 100 * goals / shots, 100 * saves / onT, shotD / shots / 1000, 100 * far / shots);
  printf("PASSES    %.1f a match, %.0f%% completed; outfield %.1f, %.0f%% completed; length %.1f m; %.0f%% too fast to control; %.0f%% of goals after one\n", passes / n, 100 * done / passes, (passes - kPass) / n, 100 * (done - kDone) / (passes - kPass), passL / done / 1000, 100 * fastPass / passes, 100 * gAfterPass / goals);
  printf("BALL      with outfield %.0f%%, with keepers %.0f%%, loose %.0f%% (average %.1f m/s); kick-ins %.1f, missed shots %.1f a match\n", 100 * oHold / play, 100 * kHold / play, 100 * loose / play, ballV / loose / 50, wall / n, gk / n);
  printf("DUELS     tackles %.1f, interceptions %.1f a match; a player keeps the ball %.2f s\n", tackles / n, inter / n, hold1 / spells / 20);
  printf("RUNNING   %.0f m a minute each, %.0f%% of the time sprinting, %.0f%% standing; turns %.0f degrees every 0.2 s, %.1f%% of them over 90\n", path / outSamples * 1.2, 100 * sprint / outSamples, 100 * still / outSamples, turn / moving, 100 * flips / moving);
  printf("SHAPE     team length %.1f m, width %.1f m, %.1f players within 3 m of the ball\n", len / teamSamples / 1000, width / teamSamples / 1000, crowd / play);
  printf("FUTSAL    fouls %.1f, sixth-foul kicks %.2f, penalties %.2f, corners %.1f, kick-ins %.1f, clearances %.1f, indirect free kicks %.2f a match\n", cnt[EV_FOUL] / n, cnt[EV_TENMETRES] / n, cnt[EV_PENALTY] / n, cnt[EV_CORNER] / n, cnt[EV_KICKIN] / n, cnt[EV_GOALKICK] / n, cnt[EV_INDIRECT] / n);
  printf("AIR       lobs %.1f, headers %.1f, volleys %.2f a match; ball in the air %.0f%%; dead %.0f%% of the time\n", lobs / n, cnt[EV_HEADER] / n, cnt[EV_VOLLEY] / n, 100 * air / all, 100 * dead / all);
}
