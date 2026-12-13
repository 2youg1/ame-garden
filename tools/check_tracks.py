#!/usr/bin/env python3
"""Follow 3D material points through a 10-bit BT.709 take and rank brief changes.

Motion and coverage come from canopy-tracks. Intensities come from the actual
decoded film. A local extremum is a cue for inspection, since a genuine glint
or a change in shade may last just one frame as well.
"""

import json
import struct
import subprocess as sp
from argparse import ArgumentParser
from contextlib import contextmanager
from pathlib import Path

import numpy as np
from timeline import probe

DTYPE = np.dtype(
    [
        ("id", "<u4"),
        ("joint", "<u4"),
        ("face", "<u4"),
        ("kind", "<u2"),
        ("support", "<u2"),
    ]
    + [(key, "<f4") for key in ["x", "y", "depth", "coc", "dx", "dy", "facing", "age"]]
)


def checked(stream, size):
    buf = stream.read(size)
    if len(buf) != size:
        raise ValueError("Incomplete track data")
    return buf


class Tracks:
    def __init__(self, stream):
        self.stream = stream
        if checked(stream, 8) != b"AMETRACK":
            raise ValueError("Unknown tracking file")
        (
            v,
            self.w,
            self.h,
            fps,
            self.first,
            self.count,
            self.capacity,
            stride,
            self.leaf,
            self.wood,
        ) = struct.unpack("<10I", checked(stream, 40))
        if (v, stride, fps) != (1, DTYPE.itemsize, 24) or not (
            1 <= self.capacity <= 2000000
            and 64 <= self.w <= 8192
            and self.w * 9 == self.h * 16
            and self.count > 0
        ):
            raise ValueError("Unsupported tracking layout")

    def __iter__(self):
        for f in range(self.first, self.first + self.count):
            n = struct.unpack("<I", checked(self.stream, 4))[0]
            if not 0 < n <= self.capacity:
                raise ValueError("Invalid marker count")
            m = np.frombuffer(checked(self.stream, DTYPE.itemsize * n), DTYPE)
            if (
                np.any(m["id"][1:] <= m["id"][:-1])
                or m["id"][-1] >= self.capacity
                or np.any(m["support"] > 8)
                or not np.all((m["kind"] == self.leaf) | (m["kind"] == self.wood))
                or not np.isfinite(m.view("<f4").reshape(n, -1)[:, 4:]).all()
                or np.any(m["depth"] <= 0)
                or np.any(m["x"] < 0)
                or np.any(m["x"] >= self.w - 1)
                or np.any(m["y"] < 0)
                or np.any(m["y"] >= self.h - 1)
            ):
                raise ValueError(f"Bad marker in frame {f}")
            yield f, m
        if self.stream.read(1):
            raise ValueError("Unexpected trailing bytes")


@contextmanager
def decoder(video, w, h):
    streams = [v for v in probe(video)["streams"] if v["codec_type"] == "video"]
    if len(streams) != 1 or not all(
        streams[0].get(k) == v
        for k, v in {
            "width": w,
            "height": h,
            "color_range": "tv",
            "color_transfer": "bt709",
            "color_primaries": "bt709",
            "color_space": "bt709",
            "avg_frame_rate": "24/1",
            "pix_fmt": "yuv444p10le",
        }.items()
    ):
        raise ValueError(
            "Expected one matching 24 fps BT.709 4:4:4 limited-range 10-bit intermediate"
        )
    cmd = [
        "ffmpeg",
        "-nostdin",
        "-v",
        "error",
        "-threads",
        "2",
        "-i",
        str(video),
        "-map",
        "0:v:0",
        "-an",
        "-filter_threads",
        "1",
        "-vf",
        "extractplanes=y",
        "-fps_mode",
        "passthrough",
        "-c:v",
        "rawvideo",
        "-threads",
        "1",
        "-pix_fmt",
        "gray10le",
        "-f",
        "rawvideo",
        "pipe:1",
    ]
    with sp.Popen(cmd, stdout=sp.PIPE) as proc:

        def read():
            while buf := proc.stdout.read(2 * w * h):
                a = np.frombuffer(buf, dtype="<u2").reshape(h, w)
                yield a
            if proc.wait():
                raise RuntimeError("Decoding failed")

        try:
            yield read()
        finally:
            if proc.poll() is None:
                proc.terminate()


def at(img, x, y):
    i = x.astype("i4")
    j = y.astype("i4")
    dx = x - i
    dy = y - j
    v = (img[j, i] * (1 - dx) + img[j, i + 1] * dx) * (1 - dy) + (
        img[j + 1, i] * (1 - dx) + img[j + 1, i + 1] * dx
    ) * dy
    return (v - 64) * (255 / 876)


def align(three):
    a, b, c = three
    left, i, j = np.intersect1d(
        a["id"], b["id"], assume_unique=True, return_indices=True
    )
    _, k, z = np.intersect1d(left, c["id"], assume_unique=True, return_indices=True)
    return i[k], j[k], z


def match(data):
    poses = [pair[0] for pair in data]
    idx = align(poses)
    a, b, c = (p[i] for p, i in zip(poses, idx))
    for field in ["face", "joint", "kind"]:
        if not np.all((a[field] == b[field]) & (c[field] == b[field])):
            raise ValueError("Material point changed identity")
    l, v, r = (pair[1][i] for pair, i in zip(data, idx))
    # If the signal reverses, measure its distance beyond the nearer
    # neighbour. Smooth ramps give zero, irrespective of their slope.
    spike = np.maximum(np.minimum(l, r) - v, np.maximum(0, v - np.maximum(l, r)))
    curvature = np.abs(v - (l + r) * 0.5)
    inside = np.minimum(np.minimum(a["support"], b["support"]), c["support"])
    vel = np.hypot(c["x"] - a["x"], c["y"] - a["y"]) * 0.5
    acc = np.hypot(a["x"] - 2 * b["x"] + c["x"], a["y"] - 2 * b["y"] + c["y"])
    return b, inside, np.column_stack((vel, acc, curvature, spike, v, l, r))


def partitions(points, support, tracks):
    leaf = points["kind"] == tracks.leaf
    interior = leaf & (support == 8)
    return {
        "interior": interior,
        "partial": leaf & ~interior,
        "twig": points["kind"] == tracks.wood,
        "recent_rain": interior & (points["age"] < 0.18),
    }


def stats(values):
    x = np.asarray(values)
    if not len(x):
        return {"samples": 0}
    q = np.percentile(x[:, :4], [50, 95, 99], axis=0)
    labels = ("speed_px", "acceleration_px", "curvature_codes", "excursion_codes")
    return {
        "samples": len(x),
        **{k: np.round(v, 4).tolist() for k, v in zip(labels, q.T)},
        "excursions_gt_4_pct": round(float(100 * np.mean(x[:, 3] > 4)), 4),
        "excursions_gt_10_pct": round(float(100 * np.mean(x[:, 3] > 10)), 4),
    }


def extremes(f, p, q, n=4):
    if not len(p):
        return []
    order = np.argsort(-q[:, 3])[:n]
    return [
        {
            "frame": f,
            "id": int(p["id"][i]),
            "joint": int(p["joint"][i]),
            "xy": [round(float(p[k][i]), 2) for k in ("x", "y")],
            "age_s": round(float(p["age"][i]), 4) if p["age"][i] < 90 else None,
            "levels": [round(float(y), 3) for y in q[i, [5, 4, 6]]],
            "delta": round(float(q[i, 3]), 3),
        }
        for i in order
    ]


def analyze(tracks, images, initial):
    start = max(initial, tracks.first)
    end = tracks.first + tracks.count
    if initial < 0 or end - start < 3:
        raise ValueError("Insufficient frame overlap")
    data = []
    batches = {}
    events = []
    by_frame = []
    n = 0
    img = iter(images)
    for _ in range(initial, start):
        if next(img, None) is None:
            raise ValueError("No frames at this offset")
    for f, m in tracks:
        if f < start:
            continue
        picture = next(img, None)
        if picture is None:
            break
        n += 1
        data.append((m, at(picture, m["x"], m["y"])))
        if len(data) != 3:
            continue
        points, supp, values = match(data)
        data.pop(0)
        groups = partitions(points, supp, tracks)
        interior = groups["interior"]
        for key, select in groups.items():
            batches.setdefault(key, []).append(values[select])
        events.extend(extremes(f - 1, points[interior], values[interior]))
        by_frame.append({"frame": f - 1, **stats(values[interior])})
    if n < 3:
        raise ValueError("At least three decoded images are required")
    if not events:
        raise ValueError("No continuously visible leaf interiors")
    return {
        "first": start,
        "frames": n,
        "resolution": [tracks.w, tracks.h],
        "percentiles": [50, 95, 99],
        "groups": {k: stats(np.concatenate(v, axis=0)) for k, v in batches.items()},
        "events": sorted(events, key=lambda p: -p["delta"])[:20],
        "profile": by_frame,
    }


def main():
    p = ArgumentParser(description=__doc__)
    p.add_argument("tracks", type=Path)
    p.add_argument("video", type=Path)
    p.add_argument(
        "--first",
        type=int,
        default=0,
        help="Index of the first encoded frame on the local shot clock",
    )
    p.add_argument("--json", type=Path)
    args = p.parse_args()
    with args.tracks.open("rb") as src:
        t = Tracks(src)
        with decoder(args.video, t.w, t.h) as video:
            result = analyze(t, video, args.first)
    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print("Frames", result["first"], "to", result["first"] + result["frames"] - 1)
    print("Distributions are p50 / p95 / p99. Luma is in 8-bit-equivalent code values.")
    for key, r in result["groups"].items():
        print(key, r)
    print("Largest excursions at fully covered points")
    for event in result["events"][:4]:
        print(event)


if __name__ == "__main__":
    main()
