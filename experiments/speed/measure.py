"""Practice matches per minute on the real boards, and how long a live turn takes."""
import glob, os, re, subprocess, sys, termios, threading, time
secs = int(sys.argv[1])
def listen(port):
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY)
    a = termios.tcgetattr(fd)
    a[0] = a[1] = a[3] = 0; a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL; a[4] = a[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, a)
    end, buf, seen, other, think = time.time() + secs, b"", [], {}, []
    while time.time() < end:
        buf += os.read(fd, 4096)
        *lines, buf = buf.split(b"\n")
        for l in lines:
            l = l.decode("latin1").strip()
            if l.startswith("L,"): seen.append((time.time(), [int(x) for x in l.split(",")[1:]]))
            elif l.startswith("S,1,"): think.append([int(x) for x in l.split(",")[2:7]])
            elif not l.startswith(("F,", "B,")): other[l[:2]] = l[:150]
    print(port, "L lines", len(seen), seen[0][1] if seen else "", seen[-1][1] if seen else "")
    c = [(t, v[0]) for t, v in seen]
    ch = [c[i] for i in range(1, len(c)) if c[i][1] != c[i-1][1]]
    if len(ch) > 1: print("   practice per minute: %.1f" % ((ch[-1][1] - ch[0][1]) * 60 / (ch[-1][0] - ch[0][0])))
    if think: print("   decision: average %.2f ms, slowest %.2f ms; late turns %d" % (sum(x[0] for x in think) / len(think) / 1000, max(x[1] for x in think) / 1000, sum(x[3] for x in think)))
    print("   ", list(other.values())[:6])
t = [threading.Thread(target=listen, args=(p,)) for p in sorted(glob.glob("/dev/ttyUSB*"))]
[x.start() for x in t]; [x.join() for x in t]
