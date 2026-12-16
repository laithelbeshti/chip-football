# Chip Football

Two microcontrollers, two teams. An ESP32-C3 is the brain of one side and an
ESP32-C6 is the brain of the other. They play 5-a-side against each other by
radio and learn between matches. An iTag is the referee's whistle.

## The three big ideas

**1. Both chips play the whole match (lockstep).**
Neither chip is "the server", because that one would have an advantage. Each
chip runs its own full copy of the match. The only thing sent by radio is what
its five players want to do: 25 bytes, 10 times a second.

Example: the C3 sends "player 4 runs right, player 2 kicks at 30 degrees".
Both chips apply that to their own copy, so both copies stay identical.

**2. Whole numbers only.**
If one chip rounded a decimal differently, the copies would slowly drift apart.
So the match uses integers: positions are in millimetres, and the dice rolls
come from a shared seed. After every step each chip turns its match into one
number (a hash). Same number = same match. Different number = stop.

**3. A brain only sees its own point of view.**
The pitch is rotated so that every team thinks it is attacking to the right.
A brain can then play for either side, or against a copy of itself.

## Steps

- [x] **1. Match on the laptop.** Engine, hand-written teams, viewer, tests.
- [x] **2. Learning.** Small neural network per team (440 numbers), trained by
      evolution: try 128 slightly different copies, move towards the best.
      Both beat the hand-written coaches in about 97-99% of matches.
      Season 1 shot too early and too often. Season 2 settles the ball first,
      but dribbles a lot and passes little.
- [x] **3. On the chips.** One team per chip, linked by ESP-NOW radio, live
      match in the laptop's browser. Thinking takes about 2.5 ms of the 100 ms
      available. Every finished match is replayed on the laptop to check it.
- [x] **4. Learning on the chips.** Practice matches in the time the live match
      leaves free (about 5 s each on the C3, 3.5 s on the C6). A new brain must
      pass an exam before it plays. It is saved in flash and sent to the rival.
      A team taking over 65% of recent derby points rests. `make flash` starts
      again from the laptop's teams and ERASES what the chips have learned.
- [x] **Real passing (season 4).** Season 3 (zones) was a mistake: it counted shots
      that hit a teammate as passes, and nobody really passed. The old rules made
      passing lose. New rules, brains that start by copying the coaches, and pressing
      as an instinct fixed it. Teams also get back to defend now. See `experiments/NOTES.md`.
      On both boards since 15 December, 18:45. Full copies of the boards as they
      were before are in `backup/season3/boards/` (private: Wi-Fi password).
- [ ] **5. The show.** iTag whistle and beeps, league table.

## Folders

- `core/match.h`  rules and physics, shared by laptop and chips
- `core/bot.h`    hand-written team brain (the coaches)
- `core/brain.h`  the learning brain
- `brains/`       trained brains and the training log
- `core/learner.h` learning on the chip
- `tools/train.cpp` trains both teams
- `tools/night.cpp` simulates nights of on-chip learning
- `tools/sim.cpp` runs matches on the laptop
- `viewer/`       watch a match in the browser
- `kaggle/`       training on graphics cards
- `experiments/`  what was tried and measured; `old-results.csv` has the season 1 to 3 derbies
- `docs/`         pictures for the README: `node docs/make.js` draws, `docs/film.mjs` films
- `lesson/`       interactive lesson about season 5; `sh lesson/check.sh` proves its engine matches, `sh lesson/build.sh` builds it

## Commands

- `make play`       play a new random match and open it
- `make play TEAMS=baby`  the same, but C3 United has an untrained brain
- `make live`       watch the real chips play (`results.csv` keeps the scores)
- `make flash`      build and put both teams on the boards
- `make train`      forget everything and train again (about 40 minutes)
- `make test`       check the engine and play 6000 matches
- `make sanitize`   same tests, crashing on overflows and bad array access
- `make esp-check`  check the core compiles for the chips (flashes nothing)

## Cleaned up on 2026-12-16

Compiled files, failed training tries and in-between versions are gone. Training weights
now live in `brains/*.weights` (Kaggle and `--resume` start from them), not in `build/`.
The Wi-Fi password is in `firmware/team/wifi_password.h`, which git ignores, like `backup/`.

## Putting the old programs back

`backup/` has a full, verified copy of both boards from before this project.
It contains Wi-Fi passwords, so keep it private.

    esptool --port PORT write-flash 0 backup/c6-before-2026-12-14.bin   (TFG board)
    esptool --port PORT write-flash 0 backup/c3-before-2026-12-14.bin

`esptool` is in `~/.arduino15/packages/esp32/tools/esptool_py/`.

## The 3D view (2026-12-16)

`make play3d` shows one match, `make live3d` shows the real chips. Third-person,
TV and goal cameras. Code: `viewer/3d/` (`body.js` moves one player, `hall.js` is
the court, `game.js` turns match events into moves), packed into one page by
`tools/pack3d.py`. It only shows what happened in the match: nothing in the
rules, brains or boards changed. The C6's own phone page is still the 2D one.

## Season 5: the real futsal rules (on both boards since 2026-12-16)

From the FIFA Futsal Laws of the Game 2025-26. Built, trained and tested on
2026-12-16, then installed. Two full live matches: the chips agreed and the laptop
replays matched. The season 4 brains from the boards are in
`brains/learned/2026-12-16-before-season5-*.hex` (they only work with `backup/season4-final/`).

In: ball height (lobs, headers, volleys, high shots, crossbar), fouls, five per
half and then a 10 m kick, penalties, corners, indirect free kicks, 5 m distance,
four seconds, keeper throws, no second back-pass, no goal straight from a kick-in
or clearance, nobody plays his own restart twice. Stricter exam on the chips.

Left out: stopped clock, advantage, cards, substitutions, time-outs, and choosing
the foul spot instead of the 10 m mark.

Engine tests for the rules: `make test`. Numbers: `make realism`.

## The big Kaggle training (started 2026-12-16, 14:05)

`kaggle/`: `league.cu` (trainer for two T4 cards), `togpu.py` (graphics card copy of
core/, same match hashes as the laptop), `push.py` (starts a private run).
Laptop 267 half matches a second; one T4 up to about 1,900-2,000.

1. DONE: 8-minute trial. C3 v today's C6 -0.20 -> +0.33 goals, C6 v today's C3
   +0.20 -> +0.54 (4,000 matches, checked on the laptop). Kept in `kaggle/results/trial-12/`.
2. RUNNING, 11 hours each, both from the season 5 brains: `chip-football-small-brain`
   (12 neurons) and `chip-football-big-brain` (24). Fetch with
   `kaggle kernels output <user>/<name> -p kaggle/results/<name>`.
3. Compare: small v big, each v season 5, v trial. Pick an evenly matched pair among the
   snapshots. Run `make test`, `make realism`, the defending test. Watch passes.
   A big brain needs HIDDEN = 24 in core/brain.h, so also check speed and memory on the chips.
4. Ask the user, save the boards' brains, then `make flash`.
5. The 30 GPU hours come back on 2026-12-19: carry on with the winner.
