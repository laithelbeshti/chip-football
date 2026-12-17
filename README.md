<div align="center">

<img src="docs/goal.svg" alt="Animated stadium: C3 United win the ball, pass it forward and score against Sporting C6" width="100%">

### Two microcontrollers. Two football teams. One radio link.<br>They play each other all day, and practise between touches.

**986 bytes** per brain · **0** decimals · **30 bytes** of radio per team per turn · **0** referees needed

</div>

The goal up there isn't an illustration. It's tick 4,269 to 4,469 of match 1236: all five C3 players touch the ball, and it wins the match 4-3 with 17 seconds left. Drawn from the real match data, fingerprints included. You can replay it on your own computer and get the same goal, down to the millimetre:

```sh
make play3d SEED=1236
```

<div align="center"><img src="docs/goal-3d.gif" alt="The same goal in the 3D viewer: the striker draws the defenders and lays the ball off, and the right winger scores" width="640"><br><sub>The end of the same move, from behind the attack. The viewer invents nothing: every move on screen comes from something that happened in the match.</sub></div>

## Kick-off

An **ESP32-C3** is the brain of *C3 United*. An **ESP32-C6** is the brain of *Sporting C6*. There's no server, no cloud and no host. Each chip plays the entire match by itself, and the two copies never differ by a single bit.

| | 🟠 C3 United | 🔵 Sporting C6 |
|---|---|---|
| **Stadium** | ESP32-C3-MINI-1, 160 MHz | ESP32-C6-WROOM-1, 160 MHz |
| **Brain** | 492 weights, 986 bytes | 492 weights, 986 bytes |
| **When it loses the ball** | 2 players drop back | 3 players drop back |
| **Last 1,000 derbies in testing** | 413 wins | 354 wins (233 draws) |
| **Against the hand-written coaches** | wins over 99% | wins 98% |
| **Private practice** | 46 half matches a minute | 55 half matches a minute |
| **Other duties** | none | runs the live page for your phone |

## The one trick that makes it work

If one chip ran the match, it would be a player *and* the referee. So both run it, and they only tell each other what their players **want** to do.

```mermaid
sequenceDiagram
    participant A as 🟠 ESP32-C3
    participant B as 🔵 ESP32-C6
    Note over A,B: Kick-off: each picks a random number, both mix them into one shared seed
    loop every 100 ms
        A->>B: "my five want this" (30 bytes) + fingerprint
        B->>A: "my five want this" (30 bytes) + fingerprint
        Note over A: plays the turn
        Note over B: plays the turn
        Note over A,B: same start + same moves + same rules = same match
    end
    Note over A,B: Fingerprints differ? Both stop. In 54 recorded matches: never.
```

This is called **lockstep**, and it only works if both chips agree on *everything*. So:

- **No decimals anywhere.** Positions are whole millimetres. Round one number differently and, within seconds, it's a different match.
- **Even luck is shared.** Dice rolls come from the same seed on both sides.
- **Lost messages don't matter.** Every message repeats the last four turns and is sent again every 20 ms.

<details>
<summary><b>Pop quiz:</b> why send 4 turns, and not 2 or 10?</summary>

<br>A chip can be at most two turns ahead before it has to wait. By then it's already sending its move for the next turn, while its rival may still need the one from three turns earlier. Newest plus three older makes four. With three, a run of bad luck could freeze the match for ever.
</details>

## This README contains a football team

Here is everything Sporting C6 knows. Not a link to it. All of it:

<div align="center"><img src="docs/brain.svg" alt="All 492 weights of both brains as orange and blue cells" width="850"><br><sub>Orange is a positive weight, blue a negative one. The bright column on the right is how much each hidden neuron counts.</sub></div>

<br>

<details>
<summary><b>Open this, copy the command, and Sporting C6 plays on your computer</b></summary>

<br>

```sh
make match SEED=1236 && ./build/sim --seed 1236 --c6 \
ddffb100160094ff38010d01a0ff94fc7a006bfe48ff510152ff780085ff870104019aff15fc2100a1ff5dff02014ffe2601\
1a01fffdacffb0ffe3fef4ff4c00acff400108ff32ffc8fe28fc310086fe120296fe82ffddfe50fe1801a9fdbeff7c007302\
c002190245008a0163feb700eb03340033fd5601b3fe230050fe57fd24009efff6ffcffe2f002a005401fbffbeff52ff5afe\
fffd920092ffecfe260056ffe800be00af028e0067ffbbfc4dffa3ff7c00c1ff5300d2fe5e00a2027b00f7002d01110070fd\
d4fee50022ffccffe000faff1efe79ff8c01cafeeeffd60176ff34fcfbffb2fdc7ffdfffd7006b00f3ff54007a029bff37fe\
77005c02edfe0800b700c1fe54fe64028f0037ffd1ff0201d3feafff67fdba00e600fbff0d058600eefebdff0afdcefe4401\
b300da024efebeff4ffb1e0092fd8900b4ff9cfff0ff5e00ef048d002900b5fe1701abfe6cff43ff04fa3efe28ff52019d00\
8a002b0004005eff2b037dfb6bfb5ffe52015601fffe0e01a5fe1901c7060dff0bff4cffc1fe76fe59002b00e10019fdecfe\
51027101a1fcb3010000c0fe7b027d006bfc3b012efe50febe01c2ff950064ff35075bfe41ff1f017000d0fe4f00060081ff\
0d000c01950a6c01d7ffcb001e0069ff3800d6fe4500b501ff00ccfd80fd5201c0006a00930124f7680035fe88fdd4fe5c00\
bb002b028bfee7007f003700a8011700470189001a007cffe3fe72002bfd07016f0080fe03ff050030fd77ffeffc51000302\
c0ffb6ff7800e2ff5e00e2fe7602dbff24fb9600d8fe74004700dffca6fe8cfe12ff3cfe8301e7fc6bff61fe76003dfef4fe\
e2000b0132fd73ff71fc2cff02ff990025fee2006600bc00cd01490309006cffaf000e0113ff9d012f0118fd8d00c2048afe\
fdfe73ffa701ba00c101c000f90057ff6eff1e002800d6015e0051005bffeffbbefe93ffe7ff5c01c3fe7c017900b7fed500\
cffd53013200390007ff03ff4dfe0801e4ff45fdfcffd6ff4f00a801db015c01acff46015401320140004bffcfff6aff6500\
87ff6800cb0283fe8e015700340060009aff94000401c0ff7f019dffad000fffd3fe1100f2fe2e00ccfe31ff84fdf502daff\
1701d6ffd201c4fffd000100a8ff8ffeaffefbfe0efe600220ff17ff430089ff2602cf018f01f2fd8e007eff5500d5ff9300\
fafedbfce5fed7fea2fd75ffdeff58ff76ff310044fd46019d0159ff91ff70ff1400be00b500e8ffca01ccffe002b500e9ff\
9cffa000b001adfd14fd8a0029fcb700ffff37000e0041ff0100d2fe7702d3001c004100330039ffc500a9ffe100defeffff\
dbffa8ff8bff1301c8febb005aff26fea80042fd7d0073008cfecfff95001602cbff0300
```

It ends `4 - 3`, hash `1c0700b3`. Change any digit and you've performed brain surgery.
</details>

A player with the ball lists his ideas: eight ways to run, low and high shots, a pass or a lob to each teammate. Each idea $x$ becomes 18 signals, and the network gives it one number:

$$\text{score}(x) = \sum_{j=1}^{12} v_j \cdot \text{clamp}\Big(\sum_{i=1}^{18} w_{ji}\,x_i\Big) + \sum_{i=1}^{18} u_i\,x_i$$

Highest score wins. Multiply, add, clamp. That's the whole footballer. Thinking for five players takes about half a millisecond, which leaves the other 99 for something better.

## They practise while they play

```mermaid
flowchart TD
    N["🎲 nudge all 492 weights<br/>at random, both ways"] --> P["⚽ 48 practice halves"]
    P --> L["lean towards<br/>what scored better"]
    L -->|"8 times"| N
    L --> E1{"exam 1<br/>100 halves"}
    E1 -->|fail| N
    E1 -->|pass| E2{"exam 2<br/>400 halves"}
    E2 -->|fail| N
    E2 -->|pass| C["🏆 new champion"]
    C --> F["saved in flash"]
    C --> R["sent to the rival,<br/>who starts studying it"]
```

Nobody labels good and bad moves. The only teacher is the score. It's called **evolution strategies**, and it runs on a chip smaller than a postage stamp, in the gaps of a live match.

Why two exams? Because the first version had one, and a night of "learning" made both teams *worse*. Beating the old champion over 100 matches happens by pure luck about one time in six.

For the big jumps there's `kaggle/`: the same C++ rules, translated for graphics cards, playing thousands of matches side by side. Same seeds, same check code as the laptop.

| Who plays | Half matches per second |
|---|---|
| One ESP32-C3, while also playing a live match | 0.8 |
| A laptop, 8 threads | 267 |
| One Kaggle T4 card | up to 1,988 |

After **11 hours** of that, the new C3 United beat the old Sporting C6 in 82% of its matches, and the new C6 beat the old C3 in 79%. Those are the teams in this repository.

A brain with twice the neurons trained just as long, on the same seeds. Its C6 discovered that you can't lose the ball if you never shoot: 99 passes and 1.7 shots a match. We kept the small one.

## Match report: how the robots kept cheating

*A learner doesn't learn football. It learns your rules.*

| | What we wanted | What they did |
|---|---|---|
| **Season 1** | Score goals | Shot from everywhere, instantly. Shooting was free. |
| **Season 2** | Calm down before shooting | One man ran with the ball until he scored. Passing had quietly become a bad deal, and nine different rewards couldn't bring it back. |
| **Season 3** | Keep positions, so they pass | Zero real passes. The counter said it worked. It was counting wild shots that hit a teammate. |
| **Season 4** | Stop bribing, change the rules | 🎉 Real passing. Then someone noticed that only one player ever defended. |
| **Season 5** | Real futsal laws | Lobs turned out to be unstoppable: up to 97 a match. Now it's under 2. |

Twice, the bug wasn't found by a test. It was found by a human watching the match and saying *"hang on, why does nobody pass?"*

The test that settled it needs no learning at all: let a coach play himself, but forbid one side to pass. If passing loses there, no reward will ever teach it. Everything that was tried, including what failed, is in [`experiments/NOTES.md`](experiments/NOTES.md).

## The laws of the game

Based on the FIFA Futsal Laws, in integer arithmetic, in [one file](core/match.h): fouls and the sixth-foul 10 m kick, penalties, corners, kick-ins, the four-second rule, no second back-pass, headers, volleys, lobs, tired legs and a ball that bounces.

A typical match: **7.4** goals · **14** shots · **75** passes, 92% of them completed · **7.3** fouls · **92%** of goals come after a pass.

## Play

You need `g++`, `make` and `python3`. No boards required.

```sh
make play3d              # a new match in 3D
make play                # the same, seen from above
make play TEAMS=baby     # C3 United with a random brain. Bring tissues.
make test                # thousands of matches, checking the rules
make realism             # compares the game with real football
make school              # raise your own teams from zero (replaces these two)
```

**Want to do all of it yourself?** The [step-by-step guide](docs/GUIDE.md) goes from an empty folder to two chips playing each other, with things to break along the way.

### On real chips

You need an ESP32-C3 and an ESP32-C6 board, and the Arduino IDE or `arduino-cli` with the `esp32` package.

```sh
echo '#define CF_WIFI_PASSWORD "pick-your-own"' > firmware/team/wifi_password.h
make flash               # finds out which board is which. ERASES everything on both boards
make update              # new program, same brains
make live3d              # watch the real match in 3D, by cable or over Bluetooth
```

After that they only need power. Put them on a wall charger and `make live3d` finds them over Bluetooth: no cable, no Wi-Fi, no pairing. It needs a Linux laptop with Bluetooth and `python3-gobject`. For your phone, join the Wi-Fi network `ChipFootball` and open `http://192.168.4.1` to watch in 2D.

## Map of the stadium

```mermaid
flowchart TD
    M["<b>core/match.h</b><br/>the rules"] --> B["<b>core/brain.h</b><br/>the network"]
    B --> S["tools/sim.cpp<br/>laptop matches"]
    B --> L["core/learner.h<br/>on-chip learning"]
    B --> T["tools/train.cpp<br/>laptop training"]
    B --> K["kaggle/league.cu<br/>GPU training"]
    T --> W["brains/*.h"]
    K --> W
    W --> S
    W --> C["firmware/team/chip.cpp<br/>both boards"]
    L --> C
    C --> V["tools/live.py<br/>trusts nobody, replays everything"]
    S --> D["viewer/<br/>2D and 3D"]
    V --> D
```

| Folder | What lives there |
|---|---|
| `core/` | Rules, coaches, brain and learner. Used unchanged by the laptop, both chips and, translated, the graphics cards |
| `brains/` | The trained teams, and what the boards taught themselves |
| `firmware/` | One program for both boards: radio, clock, learning, live page |
| `viewer/` | The 2D and 3D viewers, no build step |
| `tools/` | Simulator, trainers, flashing, live view |
| `kaggle/` | Training on graphics cards |
| `lesson/` | An interactive lesson about all of this: `sh lesson/build.sh`, then open `build/lesson/index.html` |
| `docs/` | The [guide](docs/GUIDE.md), and the pictures on this page |
| `experiments/` | Two dozen ideas and what came of them |

## Trust nobody

- The two chips compare fingerprints of the whole match while they play.
- With a USB cable in, the laptop replays every finished match and checks the result again. `results.csv` is the history book. (Eleven rows there say the laptop disagreed. The boards were still on last season's rules while the laptop had the new ones.)
- The lesson runs a JavaScript copy of the rules. `sh lesson/check.sh` plays 196 matches in both languages and compares all 940,800 ticks.

<div align="center">
<br>

**Full time.** But they're still practising.

<sub>3D viewer built on <a href="https://threejs.org">three.js</a> (MIT licence).</sub>

</div>
