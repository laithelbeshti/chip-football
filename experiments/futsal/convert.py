"""Season 4 brains -> season 5: two new inputs (lob, high shot), at first a slight dislike."""
import re, struct, sys
H, OLD, NEW, MOVE = 12, 16, 18, 18
for t in ("c3", "c6"):
    text = open(f"backup/season4-final/brains/{t}.h").read()
    w = [int(x) / 256 for x in re.findall(r"-?\d+", text[text.index("{{") : text.index("}", text.index("{{"))])]
    assert len(w) == H * (OLD + 1) + OLD + H * (MOVE + 1) + MOVE, len(w)
    out = []
    for h in range(H):
        row = w[h * (OLD + 1) : (h + 1) * (OLD + 1)]
        out += row[:OLD] + [0, 0] + row[OLD:]
    k = H * (OLD + 1)
    out += w[k : k + OLD] + [-9.0, -0.15] + w[k + OLD :]
    open(f"brains/{t}.weights", "wb").write(struct.pack(f"{len(out)}f", *out))
    ints = ",".join(str(round(x * 256)) for x in out)
    open(f"brains/{t}.h", "w").write(f'// Season 4 brain, carried over.\n#pragma once\n#include "../core/brain.h"\nstatic const cf::Brain BRAIN_{t.upper()} = {{{{{ints}}}, {2 if t == "c3" else 3}}};\n')
    print(t, len(out))
