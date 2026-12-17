# Do it yourself

From an empty folder to two chips playing each other. Every part works without the next one, so you can stop anywhere.

| Part | You need | Time |
|---|---|---|
| [1. Watch a match](#1-watch-a-match) | a computer | 2 minutes |
| [2. Break something](#2-break-something) | curiosity | 5 minutes |
| [3. Raise your own teams](#3-raise-your-own-teams) | patience | 30 minutes of computer time |
| [4. Put them on real chips](#4-put-them-on-real-chips) | two small boards | 30 minutes |
| [5. Build the idea from zero](#5-build-the-idea-from-zero) | a few evenings | as long as you like |

> Made and tested on Linux. On Windows, WSL is your best bet for parts 1 to 3. Mac and Windows are untested.

## 1. Watch a match

```sh
# Fedora
sudo dnf install gcc-c++ make python3 git
# Ubuntu or Debian
sudo apt install g++ make python3 git

git clone https://github.com/laithelbeshti/chip-football
cd chip-football
make play3d
```

A browser opens with a match that has never been played before. If nothing opens, open `viewer/match3d.html` yourself.

Every match has a number, its **seed**. Same seed, same match:

```sh
make play3d SEED=1236    # always ends 4 - 3
make play TEAMS=baby     # C3 United gets a random brain
make test                # checks the rules over thousands of matches
```

## 2. Break something

All the rules live in [`core/match.h`](../core/match.h), with the interesting numbers at the top. Let's play on a smaller planet. Change this line:

```cpp
constexpr int32_t GRAVITY = 25;                 // mm per tick, every tick
```

to `8`, then run `make play3d SEED=1236` again. The winner becomes the loser: 3 - 4. The same players, confused by the physics.

More to try, one at a time:

| Change | Question |
|---|---|
| `CARRY_SPEED = 75` to `100` | If running with the ball costs nothing, who needs teammates? |
| `GOAL_HALF = 1500` to `3000` | What happens to shooting when the goal is twice as wide? |
| `TACKLE_FRONT = 300` to `50` | Can anybody still defend? |

`make realism` prints the averages over many matches, so you can measure the difference instead of guessing. `git checkout core/match.h` puts the rules back.

The brains were trained for the *old* rules. To see what your new ones really teach, do part 3.

## 3. Raise your own teams

```sh
make school
```

This replaces the teams in `brains/` with your own (`git checkout brains` brings ours back). It does what we did:

1. **Copy a coach.** A newborn brain watches a hand-written coach and learns to predict what he'd do. C3 copies the attacking one, C6 the patient one.
2. **Practise.** Nudge all the weights at random, play, keep what helped. Thousands of times.

Here's our own test run, from nothing, on an 8-thread laptop:

| Time | C3 beats the attacking / patient coach | C6 beats them |
|---|---|---|
| Just copied the coach | 4% / 0% | 0% / 0% |
| 7 minutes | 88% / 80% | 62% / 46% |
| 18 minutes | 98% / 96% | 83% / 77% |

The finished pair scored 3.4 goals a match and completed 71% of 44 passes. The teams in this repository had a longer education, with 11 hours on Kaggle: 7.4 goals, 92% of 75 passes.

It prints a line every 20 rounds and always keeps the best evenly matched pair so far. For a quicker taste: `make school GENERATIONS=60`. Then `make play3d` to meet your team.

`make train` skips the coach and starts from random weights. Try it once: you'll see how much a good start is worth.

**Want speed?** `kaggle/` trains on free Kaggle graphics cards. Log in with the `kaggle` command first, then:

```sh
python3 kaggle/push.py my-training 1 12 128   # name, hours, neurons, pairs of nudges
```

## 4. Put them on real chips

**Shopping list:** one ESP32-C3 board, one ESP32-C6 board, two USB cables. No wires, no soldering. You need one of each, because the chip type decides which team it is.

**Install the tools:** [arduino-cli](https://arduino.github.io/arduino-cli/latest/installation/) and the ESP32 package. We used version 3.3.12.

```sh
arduino-cli core install esp32:esp32 \
  --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
sudo usermod -aG dialout $USER     # lets you use USB boards. Log out and in again
```

**Something important on your boards already?** Save it first. This makes a full copy of one board:

```sh
~/.arduino15/packages/esp32/tools/esptool_py/*/esptool --port /dev/ttyUSB0 read-flash 0 ALL my-board.bin
```

**Then go.** Choose a Wi-Fi password of at least 8 characters, plug in both boards, and:

```sh
echo '#define CF_WIFI_PASSWORD "pick-your-own"' > firmware/team/wifi_password.h
make flash               # ERASES both boards and installs the teams
make live3d              # watch the real match
```

They find each other by themselves and start playing. Now move them to any USB charger and run `make live3d` again. Without a cable it listens over Bluetooth, and your Wi-Fi stays as it is. (If it asks for it: `sudo dnf install python3-gobject`, or `sudo apt install python3-gi`.)

To watch from your phone, join the Wi-Fi `ChipFootball` and open `http://192.168.4.1`.

They keep learning as long as they have power. `make update` changes the program and keeps what they learned. `make flash` makes them forget it.

| Problem | Try this |
|---|---|
| "Something is using the boards" | Close `make live` with Ctrl+C |
| "Did not find both boards" | Another cable. Many only charge. Then check the `dialout` step |
| A board can't be flashed | Hold BOOT, press RESET, let go of BOOT, try again |
| It keeps "looking for the boards" | Is Bluetooth on? Move closer: walls weaken it |
| They never start | Both need the same version: run `make flash` with both plugged in |
| You changed the rules | Change `RULES` in `chip.cpp` too. It stops old brains from playing by new laws |

## 5. Build the idea from zero

Want to write your own version, for another game or another chip? This order worked. Each step can be tested before the next.

1. **The match, on a laptop.** One `step()` function, whole numbers only, dice from a seed. Test: the same seed gives the same result twice. → `core/match.h`
2. **A fingerprint.** Squeeze the whole match into one number after every step. It finds every bug in the next steps for you. → `hashMatch`
3. **Coaches, written by hand.** Simple if-then players. They prove the game is playable, and give learners someone to beat. → `core/bot.h`
4. **Something to look at.** Do this early. Our two biggest problems were found by watching, not by tests. → `viewer/`
5. **Ask if the rules are any good.** Let a coach who passes play one who doesn't. If the behaviour you want loses here, no training will ever produce it. → `experiments/real/duel.cpp`
6. **The brain.** List the options, describe each with a few numbers, score them, take the best. → `core/brain.h`
7. **Learning.** Copy a coach, then nudge and keep what helps. → `tools/copy.cpp`, `tools/train.cpp`
8. **Two chips.** Send only what players want to do, never where they are. Repeat recent turns, compare fingerprints. → `firmware/team/chip.cpp`
9. **Learning on the chip.** In the time the match leaves free, with an exam strict enough that luck can't pass it. → `core/learner.h`

### What we'd tell ourselves on day one

- **A silly habit is usually a rule's fault.** Ours stopped passing because running alone paid better.
- **Check the thing that checks.** Our pass counter was wrong, and for a whole season we believed it.
- **"It got better" needs a lot of matches.** 100 isn't enough. We now use thousands.
- **Write down what failed.** [`experiments/NOTES.md`](../experiments/NOTES.md) is mostly that.

For the interactive version of all this, install Node.js, run `sh lesson/build.sh` and open `build/lesson/index.html`.
