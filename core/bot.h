// Chip Football: hand-written team brain.
// This is the "coach" the learning teams will have to beat in step 2.
#pragma once
#include "match.h"

namespace cf {

// A team's personality. ATTACKING presses in pairs and shoots from far out.
// PATIENT holds a high line, presses with one player and waits for a closer shot.
struct Style {
  int pressers;         // how many players chase the ball
  int32_t shootRange;   // furthest distance for a shot
  int32_t pressure;     // passes when an opponent is this close
  int32_t forwardBias;  // how much it prefers forward passes (0-100)
  int32_t line;         // pushes the whole team up (+) or back (-)
};

constexpr Style ATTACKING = {2, 13000, 2600, 70, 2000};
constexpr Style PATIENT = {2, 11000, 3600, 40, 3000};
constexpr Style SOLO = {2, 13000, 0, 70, 2000};  // never passes: a habit worth punishing

constexpr Vec GOAL_THEIRS = {PITCH_L, PITCH_W / 2};
constexpr Vec GOAL_MINE = {0, PITCH_W / 2};

// A kick over the rivals' heads that comes down at the target, about 1.3 s later.
constexpr int LOB_TICKS = 26;
CF_HOT void lobTo(PlayerAction& a, Vec from, Vec to);
// Restarts that go straight at goal, and restarts that may not.
CF_HOT bool mustShoot(const View& v) { return v.dead == PENALTY || v.dead == TEN_METRES; }
CF_HOT bool mayShoot(const View& v) { return v.dead != KICK_IN && v.dead != CLEARANCE && v.dead != INDIRECT_KICK; }

CF_HOT void aim(int8_t& x, int8_t& y, Vec dir, int32_t size) {
  Vec d = withLength(dir, size);
  x = (int8_t)d.x;
  y = (int8_t)d.y;
}

CF_HOT void runTo(PlayerAction& a, Vec from, Vec to) {
  Vec d = to - from;
  int32_t l = length(d);
  aim(a.mx, a.my, d, l > 900 ? 127 : l * 127 / 900);  // slow down on arrival
}

// Nobody sprints all match: away from the ball, players jog into position.
CF_HOT void jog(const View& v, PlayerAction& a, Vec me) {
  int32_t far = dist(me, v.ball);
  if (far < 6000) return;
  int32_t effort = far > 14000 ? 40 : (far > 10000 ? 55 : 75);  // % of full speed
  a.mx = (int8_t)(a.mx * effort / 100);
  a.my = (int8_t)(a.my * effort / 100);
}

CF_HOT void kickTo(PlayerAction& a, Vec from, Vec to, int32_t power) {
  aim(a.kx, a.ky, to - from, 127);
  a.power = (uint8_t)clampi(power, 1, 255);
}

CF_HOT void lobTo(PlayerAction& a, Vec from, Vec to) {
  kickTo(a, from, to, clampi(dist(from, to) * 106 / 100 / LOB_TICKS * 255 / KICK_SPEED, 1, 250));
  a.loft = LOB_TICKS * GRAVITY / 4;
}

// A shot. `high` aims under the crossbar.
CF_HOT void shootAt(PlayerAction& a, Vec from, Vec to, bool high) {
  kickTo(a, from, to, 255);
  if (!high) return;
  int32_t ticks = dist(from, to) / KICK_SPEED + 1;
  a.loft = (uint8_t)clampi((1400 / ticks + GRAVITY * ticks / 2) / 2, 1, 255);
}

// How far the nearest opponent is from the line a-b. Bigger = safer.
CF_HOT int32_t laneSpace(const View& v, Vec a, Vec b, bool ignoreKeeper = false) {
  int64_t best = INT64_MAX;
  for (int i = ignoreKeeper ? 1 : 0; i < TEAM; i++) {
    int64_t d = distToSegment2(v.opp[i], a, b);
    if (d < best) best = d;
  }
  return isqrt((uint64_t)best);
}

CF_HOT int32_t nearestOpp(const View& v, Vec p, int* who = nullptr) {
  int64_t best = INT64_MAX;
  for (int i = 0; i < TEAM; i++) {
    int64_t d = dist2(v.opp[i], p);
    if (d < best) {
      best = d;
      if (who) *who = i;
    }
  }
  return isqrt((uint64_t)best);
}

CF_HOT bool tryPass(const View& v, const Style& s, int from, int32_t minSpace, PlayerAction& a) {
  int32_t bestScore = -99999;
  Vec bestTarget = {0, 0};
  for (int i = 1; i < TEAM; i++) {
    if (i == from) continue;
    Vec target = v.me[i];
    target.x = clampi(target.x + v.meVel[i].x * 8, 500, PITCH_L - 500);
    target.y = clampi(target.y + v.meVel[i].y * 8, 500, PITCH_W - 500);
    int32_t d = dist(v.ball, target);
    if (d < 3000 || d > 22000) continue;
    int32_t space = laneSpace(v, v.ball, target);
    if (space < minSpace) continue;
    int32_t score = clampi(space, 0, 4000) + (target.x - v.ball.x) * s.forwardBias / 100;
    if (score > bestScore) {
      bestScore = score;
      bestTarget = target;
    }
  }
  if (bestScore == -99999) return false;
  // The ball loses about 1 mm/tick for every 32 mm it rolls.
  int32_t speed = dist(v.ball, bestTarget) / 32 + 260;
  kickTo(a, v.ball, bestTarget, clampi(speed * 255 / KICK_SPEED, 1, 250));
  return true;
}

// The teammate with most room around him.
CF_HOT Vec freest(const View& v, int from) {
  Vec best = {PITCH_L / 2, PITCH_W / 2};
  int32_t room = -1;
  for (int i = 1; i < TEAM; i++) {
    int32_t d = dist(v.ball, v.me[i]);
    if (i == from || d < 2500) continue;
    int32_t r = nearestOpp(v, v.me[i]) - (d > 16000 ? d - 16000 : 0);
    if (r > room) room = r, best = {v.me[i].x + v.meVel[i].x * 12, v.me[i].y + v.meVel[i].y * 12};
  }
  return {clampi(best.x, 800, PITCH_L - 800), clampi(best.y, 800, PITCH_W - 800)};
}

// Instinct for a ball in the air: if it is about to reach him, what does he do
// with it? Heads or volleys at goal from close, heads it clear near his own goal,
// and otherwise heads it to the teammate with most room.
CF_HOT void inTheAir(const View& v, TeamAction& out) {
  if (v.owner >= 0 || v.dead || v.z + v.vz < FOOT_HIGH) return;
  Vec soon = v.ball + v.ballVel;
  for (int i = 1; i < TEAM; i++) {
    if (i == v.barred || dist2(v.me[i], soon) > 1800 * 1800) continue;
    PlayerAction& a = out.p[i];
    int32_t goal = dist(soon, GOAL_THEIRS);
    if (goal < 9000) {
      int32_t side = v.opp[0].y > PITCH_W / 2 ? -1 : 1;
      kickTo(a, soon, {PITCH_L, PITCH_W / 2 + side * (GOAL_HALF - 500)}, 255);
      continue;
    }
    if (v.z < CHEST_HIGH - 200 && v.vz <= 0) continue;  // better to bring it down
    Vec best = {PITCH_L, soon.y};
    int32_t room = -1;
    for (int j = 1; j < TEAM; j++) {
      int32_t far = dist(soon, v.me[j]);
      if (j == i || far < 2500 || far > 11000 || v.me[j].x < soon.x - 6000) continue;
      int32_t s = nearestOpp(v, v.me[j]) + (v.me[j].x - soon.x) / 4;
      if (s > room) room = s, best = v.me[j];
    }
    kickTo(a, soon, best, 130);
    a.loft = 20;
  }
}

CF_HOT void withBall(const View& v, const Style& s, int i, PlayerAction& a) {
  Vec me = v.me[i];
  if (i == 0) {
    if (tryPass(v, s, i, 1800, a)) return;
    runTo(a, me, {3000, PITCH_W / 2});
    if (v.held > 40) lobTo(a, v.ball, freest(v, i));  // the four seconds are running out
    return;
  }
  if (mustShoot(v)) {
    int32_t side = v.opp[0].y > PITCH_W / 2 ? -1 : 1;
    shootAt(a, v.ball, {PITCH_L, PITCH_W / 2 + side * (GOAL_HALF - 350)}, v.ball.y & 1);
    return;
  }
  // Shoot at the corner the keeper has left open.
  int32_t goalDist = dist(v.ball, GOAL_THEIRS);
  if (goalDist < s.shootRange && mayShoot(v)) {
    int32_t side = v.opp[0].y > PITCH_W / 2 ? -1 : 1;
    Vec corner = {PITCH_L, PITCH_W / 2 + side * (GOAL_HALF - 400)};
    if (goalDist < 6000 || laneSpace(v, v.ball, corner, true) > 800) {
      kickTo(a, v.ball, corner, 255);
      return;
    }
  }
  if (v.dead) {
    if (v.held < SET_UP) return;
    if (!tryPass(v, s, i, 900, a)) lobTo(a, v.ball, freest(v, i));
    return;
  }
  int who = 0;
  int32_t near = nearestOpp(v, me, &who);
  if (near < s.pressure && tryPass(v, s, i, 1200, a)) return;

  // Dribble at goal, curving away from the closest opponent.
  Vec dir = withLength(GOAL_THEIRS - me, 1000);
  if (near < 3000) {
    Vec away = withLength(me - v.opp[who], (3000 - near) / 2);
    dir = dir + away;
  }
  runTo(a, me, me + withLength(dir, 3000));
}

CF_HOT void keeper(const View& v, PlayerAction& a) {
  Vec me = v.me[0];
  // Come out to make the goal look small, further when an attacker is near.
  int32_t away = dist(v.ball, GOAL_MINE);
  Vec out = withLength(v.ball - GOAL_MINE, v.owner >= TEAM && away < 10000 ? clampi(away - 1500, 800, 3000) : 1500);
  Vec target = {clampi(out.x, 400, 3000), PITCH_W / 2 + out.y};
  if (v.owner < 0) {
    if (v.ballVel.x < -200 && v.ball.x > me.x) {
      // Shot coming: get to where the ball will cross.
      int32_t ticks = (v.ball.x - me.x) / -v.ballVel.x;
      int32_t y = v.ball.y + v.ballVel.y * clampi(ticks, 0, 60);
      target = {me.x, clampi(y, PITCH_W / 2 - 1800, PITCH_W / 2 + 1800)};
    } else if (v.ball.x < 5500 && ((!v.ballVel.x && !v.ballVel.y) || dist(me, v.ball) < nearestOpp(v, v.ball))) {
      target = v.ball;
    }
  }
  runTo(a, me, target);
}

CF_HOT TeamAction think(const View& v, const Style& s) {
  TeamAction out = {};
  static const Vec shape[TEAM] = {
      {0, 0}, {11000, 10000}, {20000, 3500}, {20000, 16500}, {28000, 10000}};
  bool mine = v.owner >= 0 && v.owner < TEAM;

  if (v.owner == 0)
    withBall(v, s, 0, out.p[0]);
  else
    keeper(v, out.p[0]);

  // Choose who chases the ball: the closest players to where it is going.
  Vec goingTo = {clampi(v.ball.x + v.ballVel.x * 6, 0, PITCH_L),
                 clampi(v.ball.y + v.ballVel.y * 6, 0, PITCH_W)};
  bool chasing[TEAM] = {};
  if (!mine) {
    for (int n = 0; n < s.pressers; n++) {
      if (n > 0 && v.ball.x > 24000) break;  // only hunt in pairs near our own goal
      int best = -1;
      for (int i = 1; i < TEAM; i++)
        if (!chasing[i] && i != v.barred && (best < 0 || dist(v.me[i], goingTo) < dist(v.me[best], goingTo)))
          best = i;
      chasing[best] = true;
    }
  }

  for (int i = 1; i < TEAM; i++) {
    PlayerAction& a = out.p[i];
    if (v.owner == i) {
      withBall(v, s, i, a);
      continue;
    }
    if (chasing[i]) {
      runTo(a, v.me[i], goingTo);
      continue;
    }
    // Keep the team's shape, sliding up and down the pitch with the ball.
    Vec spot = shape[i];
    spot.x += (v.ball.x - PITCH_L / 2) / 2 + s.line + (mine ? 4000 : -4000);
    spot.y += (v.ball.y - PITCH_W / 2) / (mine ? 8 : 4);
    if (mine) {
      // Attack: pick the nearby spot that is easiest to pass to.
      static const Vec tryAt[5] = {{0, 0}, {3000, 0}, {-3000, 0}, {0, 3000}, {0, -3000}};
      Vec best = spot;
      int32_t bestSpace = -1;
      for (Vec t : tryAt) {
        Vec c = {clampi(spot.x + t.x, 2000, PITCH_L - 2500), clampi(spot.y + t.y, 1500, PITCH_W - 1500)};
        int32_t space = clampi(laneSpace(v, v.ball, c), 0, 3500) - dist(v.me[i], c) / 8;
        if (space > bestSpace) {
          bestSpace = space;
          best = c;
        }
      }
      spot = best;
    } else {
      // Defend: move towards the closest opponent, on the goal side.
      int who = 0;
      if (nearestOpp(v, spot, &who) < 6000) {
        Vec mark = v.opp[who] + withLength(GOAL_MINE - v.opp[who], 1500);
        spot = {(spot.x + mark.x) / 2, (spot.y * 2 + mark.y) / 3};
      }
    }
    spot = {clampi(spot.x, 2000, PITCH_L - 2000), clampi(spot.y, 1000, PITCH_W - 1000)};
    runTo(a, v.me[i], spot);
    jog(v, a, v.me[i]);
  }
  inTheAir(v, out);
  return out;
}

}  // namespace cf
