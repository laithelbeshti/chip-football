// Chip Football: learning small enough to run on the chip itself.
// 1. Nudge the brain a little in a random direction, and in the opposite one.
// 2. Both versions play the same practice matches. Remember which did better.
// 3. After a batch of these, move the student towards what worked.
// 4. Now and then the student sits an exam against the current champion, on
//    fresh matches. One pass can be luck (about one in six), so then comes a
//    second, longer and stricter exam. Only passing both replaces the champion.
#pragma once
#include "brain.h"

namespace cf {

struct LearnerSettings {
  int pairs = 24;         // nudges per update
  int nudge = 26;         // size of a nudge (256 = 1.0)
  int stride = 6;         // average size of an update, per weight
  int updates = 8;        // updates between exams
  int examMatches = 100;  // exam matches for each of student and champion
  int passMark = 10;      // how clear the win must be: tenths of a standard error
  int finalMatches = 400; // the second exam
  int finalMark = 20;
  int attack = 100, defence = 100;  // personality: value of a goal for / against
};

class Learner {
 public:
  LearnerSettings set;
  Brain champion, student, rival;
  uint32_t matches = 0, exams = 0, promotions = 0;
  int32_t lastExam = 0;  // last result: average gain per match, in goals x 100

  void begin(const Brain& mine, const Brain& theirs, const LearnerSettings& s, uint32_t seed) {
    set = s;
    champion = student = mine;
    rival = theirs;
    rng = seed ? seed : 1;
    count = 0;
  }

  // Does one batch of practice. True if there is a new champion.
  bool update() {
    for (int32_t& p : pull) p = 0;
    for (int i = 0; i < set.pairs; i++) {
      uint32_t noise = nextRandom(rng), seed = nextRandom(rng);
      int32_t plus = practice(nudged(noise, set.nudge), seed, i);
      int32_t minus = practice(nudged(noise, -set.nudge), seed, i);
      int32_t diff = clampi(plus - minus, -400, 400);  // no single match decides
      uint32_t n = noise;
      for (int32_t& p : pull) p += nextRandom(n) & 0x10000 ? diff : -diff;
    }
    int64_t total = 0;
    for (int32_t p : pull) total += p < 0 ? -p : p;
    int32_t average = (int32_t)(total / BRAIN_SIZE);
    if (average > 0)
      for (int i = 0; i < BRAIN_SIZE; i++) {
        int32_t move = (int32_t)((int64_t)pull[i] * set.stride / average);
        student.w[i] = (int16_t)clampi(student.w[i] + move, -15360, 15360);
      }
    if (++count < set.updates) return false;
    count = 0;
    return exam();
  }

  // Plays half a match and says how well `brain` did, in goals x 100.
  int32_t playHalf(const Brain& brain, const Mind& opponent, int side, uint32_t seed) {
    startMatch(match, seed);
    TeamAction now[2] = {}, next[2] = {};
    Events ev;
    int32_t territory = 0;
    while (match.tick < HALF_TICKS - 1) {
      if (match.tick % TICKS_PER_DECISION == 0)
        for (int t = 0; t < 2; t++) {
          now[t] = next[t];
          next[t] = t == side ? think(lookFrom(match, t), brain) : think(lookFrom(match, t), opponent);
        }
      step(match, now[0], now[1], ev);
      territory += (side ? PITCH_L / 2 - match.ball.x : match.ball.x - PITCH_L / 2) / 1000;
    }
    matches++;
    return set.attack * match.score[side] - set.defence * match.score[1 - side] + territory / 1600;
  }

 private:
  uint32_t rng = 1;
  int count = 0;
  Match match;
  Brain trial;
  int32_t pull[BRAIN_SIZE];  // which way each weight wants to move

  const Brain& nudged(uint32_t noise, int size) {
    trial.back = student.back;  // the team's shape is the coach's order, not learned
    for (int i = 0; i < BRAIN_SIZE; i++)
      trial.w[i] = (int16_t)(student.w[i] + (nextRandom(noise) & 0x10000 ? size : -size));
    return trial;
  }

  // Mostly the rival, sometimes a coach, so they don't forget the basics.
  // Adding old brains to the mix was tried, and made a night less useful.
  int32_t practice(const Brain& b, uint32_t seed, int i) {
    Mind opponent = i % 8 == 3 ? coach(ATTACKING) : (i % 8 == 7 ? coach(PATIENT) : learned(rival));
    return playHalf(b, opponent, i & 1, seed);
  }

  // Average gain per match of the student over the champion, in goals x 100.
  int32_t compare(int n, int32_t& error) {
    int64_t sum = 0, squares = 0;
    for (int i = 0; i < n; i++) {
      uint32_t seed = nextRandom(rng);
      int32_t gain = practice(student, seed, i) - practice(champion, seed, i);
      sum += gain;
      squares += (int64_t)gain * gain;
    }
    error = isqrt((uint64_t)(squares / n) / n);  // standard error of the average
    return (int32_t)(sum / n);
  }

  bool exam() {
    int32_t error;
    lastExam = compare(set.examMatches, error);
    bool pass = lastExam * 10 > error * set.passMark;
    if (pass && set.finalMatches) {
      lastExam = compare(set.finalMatches, error);
      pass = lastExam * 10 > error * set.finalMark;
    }
    if (pass) {
      champion = student;
      promotions++;
    } else if (lastExam < -error) {
      student = champion;  // clearly worse: start again from the champion
    }
    exams++;  // counted last, so that a reader never sees half a result
    return pass;
  }
};

}  // namespace cf
