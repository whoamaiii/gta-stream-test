#!/usr/bin/env python3
"""count_colored.py - count colored pixels in raw RGB24 from stdin.
usage: ... | python3 count_colored.py <label> <pixels_per_frame>
Arrows drawn by codecview are saturated colors; a gray source has none."""
import sys

label = sys.argv[1] if len(sys.argv) > 1 else "stdin"
ppf = int(sys.argv[2]) if len(sys.argv) > 2 else 1920 * 1080

d = sys.stdin.buffer.read()
n = len(d) // 3
colored = 0
green = 0
pink = 0
for i in range(n):
    r, g, b = d[3 * i], d[3 * i + 1], d[3 * i + 2]
    if max(r, g, b) - min(r, g, b) > 60:
        colored += 1
    if g > 200 and r < 100 and b < 100:
        green += 1
    if r > 200 and b > 200 and g < 120:
        pink += 1

frames = n / ppf if ppf else 0
print(f"{label}: frames={frames:.0f} px={n} colored={colored} "
      f"(avg {colored / max(frames, 1):.0f}/frame) green={green} pink={pink}")
