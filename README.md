<div align="center">

<img src="docs/goal.svg" alt="Animated stadium: C3 United win the ball, pass it forward and score against Sporting C6" width="100%">

### Two microcontrollers. Two football teams. One radio link.<br>They play each other all day, and practise between touches.

**986 bytes** per brain · **0** decimals · **30 bytes** of radio per team per turn · **0** referees needed

</div>

The goal up there isn't an illustration. It's tick 3,075 to 3,275 of match 127, drawn from the real match data, fingerprints included. You can replay it on your own computer and get the same goal, down to the millimetre:

```sh
make play3d SEED=127
```

<div align="center"><img src="docs/goal-3d.gif" alt="The same goal in the 3D viewer: the striker receives the ball, runs at goal and scores" width="640"><br><sub>The same goal from behind the striker. The viewer invents nothing: every move on screen comes from something that happened in the match.</sub></div>

## Kick-off

An **ESP32-C3** is the brain of *C3 United*. An **ESP32-C6** is the brain of *Sporting C6*. There's no server, no cloud and no host. Each chip plays the entire match by itself, and the two copies never differ by a single bit.

| | 🟠 C3 United | 🔵 Sporting C6 |
|---|---|---|
| **Stadium** | ESP32-C3-MINI-1, 160 MHz | ESP32-C6-WROOM-1, 160 MHz |
| **Brain** | 492 weights, 986 bytes | 492 weights, 986 bytes |
| **When it loses the ball** | 2 players drop back | 3 players drop back |
| **Last 1,000 derbies in testing** | 364 wins | 435 wins (201 draws) |
| **Against the hand-written coaches** | wins 97 to 98% | wins 95 to 97% |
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
make match SEED=127 && ./build/sim --seed 127 --c6 \
6300050148024f00400031ff7b0061fdeaffbefd25fdde00a8feb300a1005d004b00f7ff42fabf001eff14ffd6004ffe\
70003f00bbfe940047fed7fecbff9cfe6fffd30049ff7aff340075fa69006fff3d02c5ff23fecfffa7ff7a01b2fda000\
0fff47014b017b005eff610192ffe3ffd40391004a004900ea0066008dfe49ff96ffedfe69ff3afe7400d9ff0e00c1ff\
4200ccfffdff7bfec2003cff2a00beff59006bff4d007402e8005f00edfe030081ffb6ff69002f0087003c003a0471ff\
a4017401df00b3ffc8fe64008b004f009000fffef6fedafe2d007dff83ffad00bdffd2fcffff69ffcdffecfffd0085ff\
7eff70ffd20086ff53ff43004102ddffa2ff0e003700e2ff4d03d2ff66ff4d005bff3fff2700ccffa2ff120189002507\
0c00cfffebff8fffaaffc9ff1100a705f7ff330064fb9400dafd49ffa2ff3200c3fe8fffd905a1ff9cffd8ff68009ffe\
c1ffb1ffa7f701fe47ffb1007eff7d02eaff08009cfebd0324fd1bfd92ff620077ff0a004300afff060076088d00adfe\
38fef5ff0bfe970055fff300f3fdd8fd8303020188fc99009e008eff4500e1ffc6fa33018cfe51fd38ff50ffedffa2ff\
390913001c00e2ffe8ff6dff5d005f0083ff41003000c20d67ff1effa2fe920051ff0500b8fe75006601d5ff47fdc6ff\
e0ff770196ff230179f607004cff3aff9400110030ff9701e6feb30068000f00c20166ffefff7c001e007aff51ffaa00\
4cfcbc006b005ffffeffeeff5afdf3ff2dfee200240020ffbdffb0ff80ff0c01fdfeae015100d6fbc7ff01ffc9ff5f01\
defd98ffacff4eff29ff4dff2dfe17ffa1ffc3ff5dffcb00f8007a0005fd8e0093fcf0ff0f00090054fef400fdff1300\
b3023d01d6ff8aff6500d1ffd2ff98004e017afcc7ff0d0319ff98feaf00590092ff270216016b0220000b001c004bff\
bb01f7002fffbd0066fd08009dff4800a20118fea700e4ff35fee50107fee1ff920051ffc7fe3200ccff3e000d0161fc\
fdff7cff4200f4ffcd01aa007500850005000e00e300aaff60fecf00b1ffb9ffe5ff3903ecfdcc004a000eff0a01a3ff\
be00dcffd0fe1f019cfffcff86ffa3ffc0ff6cfffaff49ff29005ffd0e0158010a0167fffd00bc003000a2004cff01ff\
adfe4e0037ffdbff80fec300a7ff3f00dd029b007201d0feb6ff68ff9fff89ff21ff50ffcffe23ffeeff59ffbcfe3400\
38ffb000a5ff8ffbf600f2ff77007b00cbff71009b008d000aff420051006d00afff5a006200a500530043fc1dfd76ff\
e8fb60ff8bffa2004dffe3fe39015aff560261004e002f002200e8fe050125ffa500a6fc130061008a00deff2401ffff\
7dff240007007d00e9fc0100efff8800ccff0001cb01f2ff0300
```

It ends `3 - 2`, hash `613bff90`. Change any digit and you've performed brain surgery.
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

After **8 minutes** of that, C3 United went from winning 36% of its matches against Sporting C6 to 46%.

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

A typical match: **4.2** goals · **17** shots · **74** passes, 84% of them completed · **7.4** fouls · **1.1** headers · **82%** of goals come after a pass.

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
make live3d              # watch the real match, checked against a replay
```

After that they only need power. Join the Wi-Fi network `ChipFootball` and open `http://192.168.4.1` to watch on your phone.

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
