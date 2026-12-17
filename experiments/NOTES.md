# Why don't they pass? (15 December 2026)

None of these are on the boards. 300 derbies each. "Outfield" = completed passes
between two outfield players per match ("-" = not measured).

| Try | Idea | Passes | Outfield | Goals after a pass |
|---|---|---|---|---|
| boards (night 1) | | 20 (19 by keepers) | - | 5% |
| Q1 | quick passes accurate, goals after a pass count double | 18 | - | 2% |
| Q2 | Q1 + lose the ball after running 2 s | 48 | - | 4% |
| Q3 | Q1 + reward for completed passes, fading | 22 | 0.0 | 12% |
| R1 | Q2 + Q3 | 110 | - | 1% |
| R2 | R1, slower fade: C3 passes 549 times and loses every match | 549 | - | 16% |
| S1 | from Q3, reward for ground gained by passing | 19 | 1.6 | 2% |
| S2 | from R1, the same | 25 | 3.9 | 3% |
| T1 | from Q3, S + reward for an open teammate ahead; end of rewards | 37 | 15.1 | 7% |
| T1 | after 40% more training without the rewards | 7 | 0.0 | 0% |
| T2 | T1 but from R1; end of rewards / after | 23 / 18 | 0.5 / 0.3 | 2% / 0% |

- The player with the ball has a teammate ahead 7% of the time, an open one under 1%
  (coaches: 59% and 9%). No reward moved the second number above 1%.
- About 80% of goals come right after winning the ball. Everyone crowds the ball.
- Conclusion: under these rules going alone wins. Stop tuning rewards, change the rules.

(The code of these tries was thrown away on 2026-12-16. What they taught is above.)

## Season 3 (zones) did NOT work: the numbers were wrong

I reported 16 completed outfield passes a match. Those were full-power shots that
happened to hit a teammate. Passes that a player *chose* (power below 255): 0.
All the "Passes" and "Outfield" figures above are inflated in the same way.

## The real cause: the rules made passing lose

`real/duel.cpp` needs no training. A coach that passes plays the same coach
without passing. Season 3 rules: the passing coach wins 18, loses 366. No reward
can teach a losing habit. Always run the duel before training.

## What worked (season 4)

- Rules: slower with the ball, fewer lucky tackles, keepers better from far and
  able to smother, passes can be cut out, no shots beyond 16 m, players get tired,
  kick-ins, goal kicks, walking back after a goal. The passing coach now wins easily.
- Start: new brains copy the coaches (`tools/copy.cpp`), then evolve as usual with
  no reward for passing. Passing survives.
- `make realism` compares the game with real football. It counts chosen passes only.

Trap: after a simulated night on the chips (`real/nightfall.cpp`) the game died, in
the worst case to 0.2 goals a match with players holding the ball for 13 s. Pressing
was a choice; once a team stopped, standing still was safe. Now the player who can
get nearest to the ball always presses (instinct, like the keeper's saves).
Run nightfall again after every change to rules or brains.

## Nobody defended (season 4, second part)

I saw it while watching: teams defended with one player. Nobody was closer to the goal than
the ball in 86-95% of rival attacks (`real/defending.cpp`). Getting back lost matches
(C6 with 3 back: 15 won, 338 lost against itself), so evolution dropped it.

What fixed it, together:
- Tackles are easy from the goal side (300), hard from behind (40); bodies block shots.
- Free one-on-ones score more often (keeper 600 instead of 850 up close).
- Training against a rival who never gets back, to learn to punish that.
- `Brain.back`: the coach's order, not learned. C3 drops 2 players, C6 drops 3.
  They drop early, into a block, instead of following the ball.

`real/defence-duel.cpp` checks that getting back pays. Tried and dropped: making the
presser run to the goal side of the ball (less pressure, attackers passed through).

## Looking for better brains (15 December, evening)

Each judged over 2,000 matches against the installed teams (luck: about 1 point).

| Idea | Result |
|---|---|
| See 2 s ahead, every option, 4+ dice (season 5 version: `futsal/ahead5.cpp`) | C3 35 -> 48% wins, C6 41 -> 53%. About 10x too slow for the chips |
| Light versions of that (1-2 dice, or thinking half as often) | same or worse |
| Passes into space | no gain |
| Learning by gradient from imagined futures | both teams worse |
| Knowing whether a defender is in front | no clear gain |
| Twice the neurons | no clear gain |
| 1 / 2 / 4 nights of practice | small gains |

Speed: the same football, twice as fast (`speed/`: a simulated RISC-V chip that counts
cycles). Network sums shared between options,
table square roots, no 64-bit division, -O2 (set through
`compiler.optimization_flags`: in `extra_flags` the board's own -Os wins). Answers are identical, so RULES did not change.

Measured on the boards (`speed/measure.py`): C3 15.6 -> 46.5 and C6 24.1 -> 54.4 practice
matches a minute; a decision 2.4 -> 0.55 ms and 1.9 -> 0.52 ms. The faster code alone gave
only 20%: it ran from flash and no longer fitted the cache. `CF_HOT` puts it in fast RAM
(67 KB). Looking ahead is now about 2-3x too slow, not 10x.

## The exam on the chips was too easy (2026-12-16)

The first real night made both brains worse (C3 -0.23, C6 -0.16 goals a match,
8,000 matches each), although they passed 4 of 67 and 6 of 76 exams. One standard
error over 100 matches is a pass by luck about one time in six.

Simulated nights, 40,000 practice matches each, against a rival that does not
learn (`nights/`, change in goals a match, each checked on 2,000 matches):

| exam | C3 | C6 | nights worse / better / same |
|---|---|---|---|
| as now | -0.06 | -0.18 | 6 / 2 / 0 |
| plus a second one: 400 fresh matches, 2 standard errors | +0.10 | 0 | 0 / 2 / 6 |
| the same, and batches four times bigger | 0 | 0 | 0 / 0 / 8 |

Use the second exam, with the batches as they are. Not on the boards yet.

## Season 5, futsal rules (2026-12-16)

- Lobs were far too good at first (81-97 a match, ball in the air 45% of the time).
  Bringing one down now fails more often, and the brains start out disliking them: 1.7 a match.
- Passing early beat passing late in the duel (before training).
- Fouls: 3.4 a match at first, 7.4 after raising the chances.
- Brains: season 4 weights, two new inputs (lob, high shot), 80 + 100 generations.
  The back-pass rule and the strict 5 m wait came after training; results did not move.
- Derby: C3 364, draws 201, C6 435. Goals 2.0-2.3.
- Still dropping back: C3 does best with 2 back, C6 with 2 or 3 (about equal).
- Four simulated nights, strict exam: 1 pass (C3) in 96 exams. Checked on 8,000 matches:
  +0.09 goals against C6, but -0.18 against its old self. So: better against the rival it
  trains on, not better at everything.
- On the boards: C3 46, C6 55 practice matches a minute, as fast as season 4.
- The last 100 generations still helped: against the rival of today, the older C3 does
  0.07 and the older C6 0.15 goals a match worse (3,000 matches, luck about 0.03; rules changed a little too).
- Looking 2 s ahead, 4 dice, 240 matches (`futsal/ahead5.cpp`, log below), so about 3 points of luck:
      C3 as it is                 won  30% lost  46%, goals 1.9-2.2, passes 31
      C3 looking ahead            won  43% lost  39%, goals 2.1-2.1, passes 38 | changed 25%: from run/shot/pass 86/3/9 to run/shot/pass/through 57/12/30/0
      C6 as it is                 won  46% lost  30%, goals 2.2-1.9, passes 43
      C6 looking ahead            won  31% lost  49%, goals 1.7-2.1, passes 55 | changed 16%: from run/shot/pass 90/1/7 to run/shot/pass/through 58/11/30/0

## Does passing still pay in season 5? (2026-12-16, `real/duel.cpp`, 400 matches each)

| rules | passes late: won - lost | passes early: won - lost |
|---|---|---|
| season 4 | 280 - 39 | 218 - 62 |
| season 5 | 131 - 157 | 116 - 186 |

Passing lost most of its advantage with the futsal rules. Cause unknown. The trained teams
still pass (74 a match), but watch the passes in the Kaggle brains: C3 made 31 a match in the trial.

## Eleven hours on Kaggle (2026-12-16 to 17)

Two runs, same start and same seeds: 12 hidden neurons (as before) and 24.

| | Small (12) | Big (24) |
|---|---|---|
| C3 against the old C6, at the end | 83% won | 80% won |
| C6 against the old C3, at the end | 88% won | 19% won: passes the ball round, 1.7 shots a match |

The final small pair was lopsided (C6 won 57-22), so C3 is round 5879 and C6 round 5135:
413 C3 wins, 233 draws and 354 C6 wins in 1000 new matches. Goals 4.2 -> 7.4 a match, because
52% of shots go in instead of 25%. Looked like a loophole, wasn't: they shoot 1 s after a
control instead of 1.7 s, with the keeper 1.9 m from the middle instead of 1.4 m.

Still weak: nobody is goal-side in 45% of attacks against C3. Ordering 3 players back instead
of 2 doesn't fix it without new training: 10%, but matches dry up (1.9 goals, C6 wins 12%).
