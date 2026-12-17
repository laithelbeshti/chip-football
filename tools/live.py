#!/usr/bin/env python3
"""Watch the two real chips play, live in the browser.

Listens to both boards over USB, checks that they agree, replays every finished
match on the laptop to confirm the result, and adds it to results.csv.
It only listens: the chips play by radio and do not need the laptop.

No boards on USB? Then it listens over Bluetooth, so they can be anywhere near.
"""
import csv
import glob
import json
import os
import queue
import subprocess
import sys
import termios
import threading
import time

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import bluetooth
import pack3d

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAMES = ["C3 United", "Sporting C6"]
KINDS = ["pass", "shot", "control", "tackle", "save", "goal", "goalkick", "kickin", "corner", "foul", "freekick", "indirect", "tenmetres", "penalty", "header", "volley"]
PORT = 8765

lock = threading.Lock()
viewers = []
history = []  # messages of the current match, for browsers that join late
current_seed = None
seen = {}  # tick -> (port, hash) from whichever chip reported it first
results = {}  # seed -> {port: (hash, score)}
checked = {"agree": 0, "differ": 0}
brains = {}  # (seed, team) -> the brain used in that match, as hex
learning = {}  # port -> last learning report
ports = []


def publish(message):
    text = json.dumps(message, separators=(",", ":"))
    with lock:
        if message["type"] == "start":
            history.clear()
        history.append(text)
        for v in viewers:
            v.put(text)


def open_port(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
    a = termios.tcgetattr(fd)
    a[0] = a[1] = a[3] = 0
    a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL  # no HUPCL: don't reset the board
    a[4] = a[5] = termios.B115200
    a[6][termios.VMIN], a[6][termios.VTIME] = 1, 0
    termios.tcsetattr(fd, termios.TCSANOW, a)
    termios.tcflush(fd, termios.TCIFLUSH)
    return os.fdopen(fd, "rb", buffering=0)


def finish(seed, port, final_hash, score):
    with lock:
        ends = results.setdefault(seed, {})
        ends[port] = (final_hash, score)
        if len(ends) != 2:
            return
    same = len(set(ends.values())) == 1
    command = [os.path.join(ROOT, "build/sim"), "--seed", str(seed)]
    for team, option in enumerate(("--c3", "--c6")):
        if (seed, team) in brains:
            command += [option, brains[seed, team]]
    sim = subprocess.run(command, capture_output=True, text=True)
    known = (seed, 0) in brains and (seed, 1) in brains
    laptop = f"hash {final_hash}" in sim.stdout
    print(f"FULL TIME  {NAMES[0]} {score[0]} - {score[1]} {NAMES[1]}   "
          f"chips agree: {'yes' if same else 'NO'}   laptop replay matches: {('yes' if laptop else 'NO') if known else 'not checked'}", flush=True)
    path = os.path.join(ROOT, "results.csv")
    new = not os.path.exists(path)
    with open(path, "a", newline="") as f:
        w = csv.writer(f)
        if new:
            w.writerow(["played_at", "seed", "c3_goals", "c6_goals", "chips_agree", "laptop_matches"])
        w.writerow([time.strftime("%Y-%m-%d %H:%M:%S"), seed, *score, int(same), int(laptop) if known else ""])


def handle(port, line):
    """Deal with one line from a chip. See chip.cpp for the formats."""
    global current_seed
    kind, *f = line.split(",")
    name = os.path.basename(port)
    if kind == "T" and len(f) == 30:
        seed, tick, digest = int(f[0]), int(f[1]), f[2]
        frame = [int(x) for x in f[5:]]
        with lock:
            started = seed != current_seed
            if started:
                current_seed = seed
                seen.clear()
            first = seen.get(tick)
            if first is None:
                seen[tick] = (port, digest)
            elif first[0] != port:
                same = first[1] == digest
                checked["agree" if same else "differ"] += 1
                if not same:
                    print(f"DIFFERENT at tick {tick}: {first[1]} and {digest}", flush=True)
        if started:
            print(f"Match {seed}", flush=True)
            publish({"type": "start", "seed": seed, "names": NAMES, "score": [int(f[3]), int(f[4])]})
        if first is None:
            publish({"type": "frame", "i": tick // 2, "f": frame})
    elif kind == "E" and len(f) == 6 and port == ports[0]:
        tick, k, p, o, a, b = map(int, f)
        publish({"type": "event", "e": {"t": tick, "k": KINDS[k], "p": p, "o": o, "s": [a, b]}})
        if KINDS[k] == "goal":
            print(f"  GOAL  {a} - {b}", flush=True)
    elif kind == "R" and len(f) == 4:
        finish(int(f[0]), port, f[1], (int(f[2]), int(f[3])))
    elif kind == "F" and len(f) == 2:  # over Bluetooth: the score, without the proof
        print(f"FULL TIME  {NAMES[0]} {f[0]} - {f[1]} {NAMES[1]}", flush=True)
    elif kind == "B" and len(f) == 3:
        seed, team = int(f[0]), int(f[1])
        brains[seed, team] = f[2]
        for key in [k for k in brains if k[0] != seed]:
            del brains[key]
    elif kind == "L" and len(f) == 9:
        practice, exams, passed, gain, version, resting, won, drawn, lost = map(int, f)
        old = learning.get(port)
        learning[port] = f
        if not old:
            print(f"  [{name}] so far: {practice} practice matches, {passed} of {exams} exams passed, brain v{version}, "
                  f"derby won {won}, drawn {drawn}, lost {lost}", flush=True)
        if old and int(old[1]) != exams:
            result = "PASSED, new brain" if int(old[2]) != passed else "failed, keeps the old brain"
            print(f"  [{name}] exam {exams} after {practice} practice matches: {gain / 100:+.2f} goals a match, {result}",
                  flush=True)
        if "--stats" in sys.argv:
            print(f"  [{name}] {practice} practice matches, {passed} of {exams} exams passed, brain v{version}"
                  f"{', resting' if resting else ''}", flush=True)
    elif kind in ("I", "X"):
        print(f"  [{name}] {line}", flush=True)
    elif kind == "S" and len(f) == 7 and "--stats" in sys.argv:
        _, avg, most, got, late, wait, heap = map(int, f)
        print(f"  [{name}] thinking {avg / 1000:.1f} ms (max {most / 1000:.1f}), messages {got}/s, "
              f"late turns {late} (max {wait} ms), free memory {heap // 1024} KB", flush=True)


def listen(path):
    while True:
        try:
            with open_port(path) as port:
                data = b""
                while chunk := port.read(512):
                    data += chunk
                    *lines, data = data.split(b"\n")
                    for raw in lines:
                        try:
                            handle(path, raw.decode("ascii").strip())
                        except (ValueError, IndexError):
                            pass  # a damaged line; the next one is 0.1 s away
        except OSError as e:
            print(f"  [{os.path.basename(path)}] {e.strerror}, retrying", flush=True)
        time.sleep(1)


class Web(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        if self.path == "/":
            with open(os.path.join(ROOT, "viewer/index.html"), encoding="utf-8") as f:
                page = f.read().replace('<script src="replay.js"></script>', "<script>window.LIVE=true</script>")
            body = page.encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        elif self.path == "/3d":
            body = pack3d.page(live=True).encode()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        elif self.path == "/live":
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            mine = queue.Queue()
            with lock:
                for text in history:
                    mine.put(text)
                viewers.append(mine)
            try:
                while True:
                    self.wfile.write(f"data: {mine.get()}\n\n".encode())
            except OSError:
                pass
            finally:
                with lock:
                    viewers.remove(mine)
        else:
            self.send_error(404)


def main():
    ports.extend(sorted(glob.glob("/dev/ttyUSB*") + glob.glob("/dev/ttyACM*")))
    air = "--bluetooth" in sys.argv or len(ports) != 2
    if air:
        try:
            import gi  # noqa: F401
        except ImportError:
            sys.exit("To watch over Bluetooth, install python3-gobject (Fedora) or python3-gi (Ubuntu).\n"
                     "Or plug in both boards to watch over USB.")
        ports[:] = ["Bluetooth"]
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Web)
    server.daemon_threads = True
    if air:
        say = lambda text: print("  " + text, flush=True)
        threading.Thread(target=bluetooth.listen, args=(handle, say), daemon=True).start()
    else:
        for p in ports:
            threading.Thread(target=listen, args=(p,), daemon=True).start()
    url = f"http://localhost:{PORT}" + ("/3d" if "--3d" in sys.argv else "")
    print(f"Live match: {url}  (Ctrl+C to stop watching)", flush=True)
    if "--no-browser" not in sys.argv:
        subprocess.Popen(["xdg-open", url], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        bluetooth.stop()
        total = checked["agree"] + checked["differ"]
        if total:
            print(f"\nCompared {total} moments of play: the chips differed in {checked['differ']}.")


if __name__ == "__main__":
    main()
