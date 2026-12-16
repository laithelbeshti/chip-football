#!/bin/sh
# Plays 196 matches in C++ and in JavaScript and compares every tick.
cd "$(dirname "$0")" && node brains.mjs && g++ -std=c++17 -O2 -o ../build/lesson-check check.cpp && ../build/lesson-check > ../build/a.txt && node check.js > ../build/b.txt && diff ../build/a.txt ../build/b.txt && echo "identical: 196 matches, $((196*4800)) ticks"
