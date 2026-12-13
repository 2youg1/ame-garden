#!/usr/bin/env python3
"""Print the coverage cameras for CAMERAS=..., one record per line.

Use a frame step of zero. Lenses are rectilinear. Coordinates on the
platform are local metres above its tile surface. The last group
probes the air beyond the garden independent of the film camera.
"""

from argparse import ArgumentParser
from math import cos, sin, radians, dist

T = 0.42930233
X = (cos(T), sin(T))


def world(x, y, z):
    return x * X[0] - z * X[1], y + 1.345, z * X[0] + x * X[1]


def poses(orbit=8):
    for i in range(orbit):
        t = radians(360 * i / orbit + 11)
        yield "walk", world(5.3 * cos(t), 1.45, 5.3 * sin(t)), world(0, 1, 0), 81
    yield "shelter", world(0.44, 0.57, 0.13), world(0, 2.46, 0), 105
    yield "shelter", world(-0.65, 1.16, 0.36), world(-0.58, 0.85, -3.32), 79
    yield "shelter", world(-1.07, 0.91, -0.39), world(0.26, 0.93, 2.74), 84
    yield "shelter", world(0.62, 1.15, 0.96), world(2.27, 0.33, -1.03), 85
    yield "shelter", world(0.21, 0.15, -1.38), world(-1, 0.29, 0.92), 79
    yield "shelter", world(1.13, 0.071, -0.39), world(-0.97, 0.029, -0.76), 68
    yield "shelter", world(-1.65, 1.79, -1.87), world(0.43, 2.11, 0.88), 91
    yield "shelter", world(1.98, 2.42, -1.27), world(-1.21, 2.27, -1.24), 93
    yield "crown", world(0, 2.71, 0), world(0, 13, 0), 123
    yield "crown", world(2.6, 1.51, -0.42), world(2, 8, -1), 102
    yield "crown", world(-0.3, 3.76, -2.68), world(0, 2.35, 0), 92
    yield "crown", world(4.92, 4.2, 2.31), world(1, 1.71, 0), 84
    yield "crown", world(0.64, 7.3, -0.71), world(0, 2.3, 0), 85
    yield "crown", (7.75, 9.6, -3.2), (0, 1.6, 0), 65
    yield "crown", (-0.2, 15.5, -0.42), (0, 2.5, 0), 82
    yield "crown", (14, 31, -6), (-1, 2.46, -3), 72
    for t in (0, 90, 180, 270):
        yield (
            "air",
            (1.85, 28, -2.6),
            (500 * cos(radians(t)), 203, 500 * sin(radians(t))),
            94,
        )
    yield "air", (0, 56, -2), (20, 419, -40), 107
    yield "air", (0, 395, -2), (30, 571, -240), 83
    yield "air", (0, 1280, -2), (-1600, 1021, -700), 82
    yield "air", (0, 5000, -2), (-4100, 31, -3500), 86


if __name__ == "__main__":
    ap = ArgumentParser(description=__doc__)
    ap.add_argument("--orbit", type=int, default=8)
    ap.add_argument("--part", choices=["walk", "shelter", "crown", "air"])
    args = ap.parse_args()
    if not 4 <= args.orbit <= 720:
        ap.error("orbit must have from 4 to 720 views")
    for name, p, a, fov in poses(args.orbit):
        if args.part is None or args.part == name:
            print(" ".join(f"{x:.8f}" for x in [*p, *a, fov, dist(p, a), 0, 0]))
