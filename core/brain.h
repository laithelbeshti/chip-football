// Chip Football: the learning brain.
// Every player lists its options (pass, shoot, run somewhere...), a small neural
// network gives each option a score, and the player takes the best one.
// Integer maths only: 1024 means 1.0 for signals, 256 means 1.0 for weights.
#pragma once
#include "bot.h"

namespace cf {

constexpr int HIDDEN = 12;
constexpr int BALL_IN = 18;  // what a player with the ball knows about an option
constexpr int MOVE_IN = 18;  // what a player without the ball knows about a spot
constexpr int netSize(int inputs) { return HIDDEN * (inputs + 1) + inputs; }
constexpr int BRAIN_SIZE = netSize(BALL_IN) + netSize(MOVE_IN);

struct Brain {
  int16_t w[BRAIN_SIZE];
  int16_t back = 0;  // style: how many players get behind the ball to defend
};

constexpr int32_t ONE = 1024;
CF_HOT int32_t signal(int32_t value, int32_t full) { return clampi(value * ONE / full, -ONE, ONE); }

// One hidden layer, plus a direct connection from each input to the score.
CF_HOT int32_t score(const int16_t* w, const int32_t* in, int n) {
  int32_t out = 0;
  for (int h = 0; h < HIDDEN; h++) {
    int32_t sum = 0;
    for (int i = 0; i < n; i++) sum += *w++ * in[i];
    out += clampi(sum / 256, -ONE, ONE) * *w++;
  }
  for (int i = 0; i < n; i++) out += *w++ * in[i];
  return out;
}

// The same score, for many options that share some inputs: those are added up
// once, and inputs that are zero are skipped.
template <int N>
struct Scorer {
  const int16_t* w;
  int32_t base[HIDDEN], direct = 0;
  uint32_t shared = 0;
  Scorer(const int16_t* weights, const int32_t* in, uint32_t sharedInputs) : w(weights), shared(sharedInputs) {
    for (int h = 0; h < HIDDEN; h++) base[h] = 0;
    for (int i = 0; i < N; i++) {
      if (!(shared >> i & 1) || !in[i]) continue;
      for (int h = 0; h < HIDDEN; h++) base[h] += w[h * (N + 1) + i] * in[i];
      direct += w[HIDDEN * (N + 1) + i] * in[i];
    }
  }
  int32_t operator()(const int32_t* in) const {
    int32_t sum[HIDDEN], out = direct;
    for (int h = 0; h < HIDDEN; h++) sum[h] = base[h];
    for (int i = 0; i < N; i++) {
      int32_t x = in[i];
      if ((shared >> i & 1) || !x) continue;
      const int16_t* p = w + i;
      for (int h = 0; h < HIDDEN; h += 4, p += 4 * (N + 1)) {
        sum[h] += p[0] * x;
        sum[h + 1] += p[N + 1] * x;
        sum[h + 2] += p[2 * (N + 1)] * x;
        sum[h + 3] += p[3 * (N + 1)] * x;
      }
      out += *p * x;
    }
    const int16_t* v = w + N;
    for (int h = 0; h < HIDDEN; h++, v += N + 1) out += clampi(sum[h] / 256, -ONE, ONE) * *v;
    return out;
  }
};
static_assert(HIDDEN % 4 == 0, "Scorer works in fours");

constexpr Vec COMPASS[8] = {{1000, 0}, {707, 707}, {0, 1000}, {-707, 707},
                            {-1000, 0}, {-707, -707}, {0, -1000}, {707, -707}};

CF_HOT Vec insidePitch(Vec p) { return {clampi(p.x, 500, PITCH_L - 500), clampi(p.y, 500, PITCH_W - 500)}; }
CF_HOT int32_t absi(int32_t v) { return v < 0 ? -v : v; }

enum OptionType { SHOOT, PASS, RUN, LOB, HIGH_SHOT };

CF_HOT void ballInputs(const View& v, int me, OptionType kind, Vec target, int32_t* out) {
  // A lob is a kind of pass, and a high shot a kind of shot.
  OptionType type = kind == LOB ? PASS : (kind == HIGH_SHOT ? SHOOT : kind);
  int32_t space = laneSpace(v, kind == LOB ? target : v.ball, target, type == SHOOT);
  // A decision takes effect one turn later.
  int32_t rushed = signal(clampi(SETTLED_TICKS - v.held - TICKS_PER_DECISION, 0, SETTLED_TICKS), SETTLED_TICKS);
  int32_t in[BALL_IN] = {
      ONE,
      type == SHOOT ? ONE : 0,
      type == PASS ? ONE : 0,
      me == 0 ? ONE : 0,
      signal(target.x - v.ball.x, 20000),
      signal(target.x, PITCH_L),
      signal(absi(target.y - PITCH_W / 2), PITCH_W / 2),
      signal(space, 4000),
      signal(nearestOpp(v, target), 6000),
      signal(nearestOpp(v, v.me[me]), 4000),
      signal(dist(v.ball, target), 20000),
      signal(dist(v.ball, GOAL_THEIRS), 20000),
      type == SHOOT ? signal(absi(v.opp[0].y - target.y), 3000) : 0,
      signal(dist(target, GOAL_THEIRS), 20000),
      // How rushed this kick would be. Lets it learn to settle the ball first.
      type == SHOOT ? rushed : 0,
      kind == PASS && dist(v.ball, target) / 32 + 260 >= FAST_BALL ? rushed : 0,
      kind == LOB ? ONE : 0,
      kind == HIGH_SHOT ? ONE : 0,
  };
  for (int i = 0; i < BALL_IN; i++) out[i] = in[i];
}

CF_HOT int32_t scoreBallOption(const View& v, const Brain& b, int me, OptionType type, Vec target) {
  int32_t in[BALL_IN];
  ballInputs(v, me, type, target, in);
  return Scorer<BALL_IN>(b.w, in, 0)(in);
}

CF_HOT void brainWithBall(const View& v, const Brain& b, int me, PlayerAction& a) {
  int32_t best = INT32_MIN;
  auto consider = [&](OptionType type, Vec target) {
    int32_t s = scoreBallOption(v, b, me, type, target);
    if (s <= best) return false;
    best = s;
    a = {};
    return true;
  };

  if (me == 0) {
    if (v.held < KEEPER_HOLD / 3) consider(RUN, v.me[0]);  // keeper: hold on to it for a moment
  } else if (v.dead) {
    if (v.held < SET_UP) return;
    if (mustShoot(v)) {
      withBall(v, ATTACKING, me, a);
      return;
    }
    for (int side = -1; side <= 1 && mayShoot(v) && dist(v.ball, GOAL_THEIRS) < SHOT_RANGE; side += 2) {
      Vec corner = {PITCH_L, PITCH_W / 2 + side * (GOAL_HALF - 400)};
      if (consider(SHOOT, corner)) shootAt(a, v.ball, corner, false);
      if (consider(HIGH_SHOT, corner)) shootAt(a, v.ball, corner, true);
    }
  } else {
    for (Vec dir : COMPASS) {
      Vec t = insideZone(insidePitch({v.me[me].x + dir.x * 3, v.me[me].y + dir.y * 3}), me);
      if (consider(RUN, t)) runTo(a, v.me[me], t);
    }
    for (int side = -1; side <= 1 && dist(v.ball, GOAL_THEIRS) < SHOT_RANGE; side += 2) {
      Vec corner = {PITCH_L, PITCH_W / 2 + side * (GOAL_HALF - 400)};
      if (consider(SHOOT, corner)) shootAt(a, v.ball, corner, false);
      if (consider(HIGH_SHOT, corner)) shootAt(a, v.ball, corner, true);
    }
  }
  for (int i = 1; i < TEAM; i++) {
    if (i == me) continue;
    Vec t = insidePitch({v.me[i].x + v.meVel[i].x * 8, v.me[i].y + v.meVel[i].y * 8});
    if (consider(PASS, t)) kickTo(a, v.ball, t, clampi((dist(v.ball, t) / 32 + 260) * 255 / KICK_SPEED, 1, 250));
    int32_t far = dist(v.ball, t);
    if (far > 5000 && far < 22000 && consider(LOB, t)) lobTo(a, v.ball, t);
  }
}

CF_HOT void brainWithoutBall(const View& v, const Brain& b, int me, Vec goingTo, PlayerAction& a) {
  Vec pos = v.me[me];
  int closer = 0;  // how many teammates are closer to the ball
  int64_t mine = dist2(pos, goingTo);
  for (int i = 1; i < TEAM; i++)
    if (i != me && dist2(v.me[i], goingTo) < mine) closer++;
  bool ours = v.owner >= 0 && v.owner < TEAM, theirs = v.owner >= TEAM;

  int32_t best = INT32_MIN;
  const int32_t none[MOVE_IN] = {};
  Scorer<MOVE_IN> scorer(b.w + netSize(BALL_IN), none, 0);
  for (int option = 0; option < 10; option++) {  // 8 directions, stay, go to the ball
    Vec t = pos;
    if (option < 8) t = insidePitch({pos.x + COMPASS[option].x * 3, pos.y + COMPASS[option].y * 3});
    if (option == 9) t = goingTo;
    t = insideZone(t, me);
    int64_t mate = INT64_MAX;
    for (int i = 1; i < TEAM; i++)
      if (i != me && dist2(v.me[i], t) < mate) mate = dist2(v.me[i], t);
    Vec way = t - pos;
    int32_t in[MOVE_IN] = {
        ONE,
        ours ? ONE : 0,
        theirs ? ONE : 0,
        option == 9 ? ONE : 0,
        option == 9 && closer == 0 ? ONE : 0,
        option == 9 && closer == 1 ? ONE : 0,
        signal(closer, 3),
        signal(t.x, PITCH_L),
        signal(absi(t.y - PITCH_W / 2), PITCH_W / 2),
        signal(t.x - v.ball.x, 20000),
        signal(dist(t, goingTo), 20000),
        signal(isqrt((uint64_t)mate), 10000),
        signal(nearestOpp(v, t), 8000),
        signal(laneSpace(v, v.ball, t), 4000),
        signal(distToSegment(t, v.ball, GOAL_MINE), 10000),
        signal(dist(t, GOAL_MINE), 20000),
        signal(dist(t, GOAL_THEIRS), 20000),
        0,
    };
    // Is this the way I am already running? Lets it learn not to dither.
    int64_t along = (int64_t)way.x * v.meVel[me].x + (int64_t)way.y * v.meVel[me].y;
    in[MOVE_IN - 1] = clampi((int32_t)(along / 1000), -900, 900) * ONE / 900;
#ifdef SPY
    SPY(option, in);
#endif
    if (option == 0) scorer = Scorer<MOVE_IN>(b.w + netSize(BALL_IN), in, 0b1000111);  // the same for every option
    int32_t s = scorer(in);
    if (s > best) {
      best = s;
      a = {};
      runTo(a, pos, t);
      if (option < 8) jog(v, a, pos);
    }
  }
}

// Getting back: when the rivals attack, `count` players get between the ball and
// our goal. One covers the player who presses, the others take the most dangerous
// free attackers. They drop early, so that they are waiting when the attack comes.
// Each job goes to whoever is closest to it.
CF_HOT void getBack(const View& v, int count, int presser, bool* busy, TeamAction& out) {
  bool marked[TEAM] = {};
  for (int job = 0; job < count; job++) {
    Vec spot;
    if (job == 0) {
      spot = v.ball + withLength(GOAL_MINE - v.ball, clampi(dist(v.ball, GOAL_MINE) / 2, 1500, 4000));
    } else {
      int who = 0;
      int32_t danger = INT32_MAX;
      for (int o = 1; o < TEAM; o++) {
        if (marked[o] || v.owner == TEAM + o) continue;
        int32_t d = dist(v.opp[o], GOAL_MINE);
        if (d < danger) danger = d, who = o;
      }
      marked[who] = true;
      spot = v.opp[who] + withLength(GOAL_MINE - v.opp[who], 1200);
      int32_t line = clampi(v.ball.x - 3000, 3500, 14000);
      if (spot.x > line) spot.x = line;
    }
    spot.x = spot.x < 3500 ? 3500 : spot.x;
    int best = 0;
    int64_t bestD = INT64_MAX;
    for (int i = 1; i < TEAM; i++) {
      if (busy[i] || i == presser) continue;
      int64_t d = dist(v.me[i], insideZone(spot, i)) + 4 * (int64_t)dist(insideZone(spot, i), spot);
      if (d < bestD) bestD = d, best = i;
    }
    if (!best) return;
    busy[best] = true;
    spot = insideZone(spot, best);
    runTo(out.p[best], v.me[best], spot);
    if (v.me[best].x < v.ball.x) jog(v, out.p[best], v.me[best]);
  }
}

CF_HOT TeamAction think(const View& v, const Brain& b) {
  TeamAction out = {};
  Vec goingTo = insidePitch({v.ball.x + v.ballVel.x * 6, v.ball.y + v.ballVel.y * 6});
  // Closing down the ball is instinct too: the player who can get nearest to it
  // always goes. Left to choose, both teams ended up standing and watching.
  int presser = 0;
  if (v.owner < 0 || v.owner >= TEAM) {
    int64_t best = INT64_MAX;
    for (int i = 1; i < TEAM; i++) {
      if (i == v.barred) continue;
      int64_t d = dist(v.me[i], goingTo) + 4 * (int64_t)dist(insideZone(goingTo, i), goingTo);
      if (d < best) best = d, presser = i;
    }
  }
  bool busy[TEAM] = {};
  if (v.theirs && v.owner != 0) getBack(v, b.back, presser, busy, out);
  for (int i = 0; i < TEAM; i++) {
    if (busy[i]) continue;
    if (v.owner == i)
      brainWithBall(v, b, i, out.p[i]);
    else if (i == 0)
      keeper(v, out.p[0]);  // shot-stopping is instinct, not learned
    else if (i == presser)
      runTo(out.p[i], v.me[i], insideZone(goingTo, i));
    else
      brainWithoutBall(v, b, i, goingTo, out.p[i]);
  }
  inTheAir(v, out);
  return out;
}

// Either a learned brain or a hand-written coach.
struct Mind {
  const Brain* brain;
  Style style;
};
CF_HOT Mind coach(const Style& s) { return {nullptr, s}; }
CF_HOT Mind learned(const Brain& b) { return {&b, ATTACKING}; }
CF_HOT TeamAction think(const View& v, const Mind& m) { return m.brain ? think(v, *m.brain) : think(v, m.style); }

}  // namespace cf
