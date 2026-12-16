#!/usr/bin/env python3
"""Packs the 3D viewer, the 3D library and a match into one page, so it opens
with a double click. Sandboxed browsers cannot load a second file.

  pack3d.py            viewer/3d/index.html + viewer/replay.js -> viewer/match3d.html
"""
import os
import re

VIEWER = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "viewer")


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def page(live=False):
    def script(match):
        name = match.group(1)
        if name == "replay.js":
            code = "window.LIVE=true" if live else read(os.path.join(VIEWER, name))
        else:
            code = read(os.path.join(VIEWER, "3d", name))
        return "<script>" + code.replace("</script", "<\\/script") + "</script>"

    return re.sub(r'<script src="([\w.]+)"></script>', script, read(os.path.join(VIEWER, "3d", "index.html")))


if __name__ == "__main__":
    out = os.path.join(VIEWER, "match3d.html")
    with open(out, "w", encoding="utf-8") as f:
        f.write(page())
    print("Ready: " + os.path.relpath(out))
