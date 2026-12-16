#!/usr/bin/env python3
"""Packs the viewer into firmware/team/page.h, so the C6 can serve it itself."""
import gzip
import os

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
with open(os.path.join(root, "viewer/index.html"), encoding="utf-8") as f:
    page = f.read()
tag = '<script src="replay.js"></script>'
assert page.count(tag) == 1
data = gzip.compress(page.replace(tag, '<script>window.LIVE="chip"</script>').encode(), 9, mtime=0)
rows = [",".join(map(str, data[i : i + 32])) for i in range(0, len(data), 32)]
with open(os.path.join(root, "firmware/team/page.h"), "w") as f:
    f.write("// Made by tools/page.py from viewer/index.html (gzip).\n#pragma once\n#include <stdint.h>\n")
    f.write("static const uint8_t PAGE[] = {\n" + ",\n".join(rows) + "};\n")
