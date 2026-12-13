#!/usr/bin/env python3
"""Measure isolated microdrops in the renderer. Read a GARDEN_WOOD_COMPARE
pair of linear radiances sampled at the same surface and ray. The control
omits pinning heads and the associated foot fringe but keeps bulk liquid.
Both pre-grade values are retained at the camera's actual sample positions.
"""
import argparse
import base64
import json
from pathlib import Path
import zlib

import numpy as np

FIELDS = "role material uptake mm head trail wick pit pigment film body gloss shaded clear body0 gloss0".split()


def load(path):
    with Path(path).open("rb") as file:
        tag, width, height, shot, frame = file.readline(192).split()
        w, h = int(width), int(height)
        if tag != b"AMECUT1" or not 64 <= w <= 4096 or w % 16 or h != w*9//16:
            raise ValueError("Invalid camera header")
        raw = np.fromfile(file, "<f4", count=w*h*len(FIELDS))
        if file.read(1) or raw.size != w*h*len(FIELDS) or not np.isfinite(raw).all():
            raise ValueError("Damaged or truncated timber pair")
    a = dict(zip(FIELDS, np.moveaxis(raw.reshape(h, w, len(FIELDS)), -1, 0)))
    if not np.isin(a["role"], [0, 1, 2, 3]).all() or a["mm"].min() < -1.e-6:
        raise ValueError("Invalid materials or negative volume")
    wood = np.isin(a["role"], [1, 2])
    if not wood.any():
        raise ValueError("No timber in this lens")
    for i, j, k in [("body", "gloss", "shaded"), ("body0", "gloss0", "clear")]:
        if not np.allclose((a[i]+a[j])[wood], a[k][wood], atol=2.e-6, rtol=.00002):
            raise ValueError("Radiance mismatch")
    a["stops"] = np.where(wood, np.log2(np.maximum(1.e-6, a["shaded"])
                                        / np.maximum(1.e-6, a["clear"])), 0.)
    return dict(w=w, h=h, frame=int(frame), shot=int(shot)), a


def describe(a):
    role = a["role"]
    report = {"explicit_caps": int((role == 3).sum())}
    for key, value in [("column", 1), ("other_wood", 2)]:
        ids = role == value
        if not ids.any():
            continue
        head = ids & (a["head"] > .5)
        edge = ids & (a["trail"] > .1) & ~head
        bare = ids & (a["head"] == 0) & (a["trail"] == 0)
        rows = {}
        for name, mask in [("all", ids), ("heads", head), ("edges", edge), ("control", bare)]:
            if not mask.any():
                continue
            n = int(mask.sum())
            v = a["stops"][mask]
            row = dict(count=n, area=n/int(ids.sum()),
                       loss_one_stop=float((v < -1).mean()),
                       gain_one_stop=float((v > 1).mean()),
                       max_effect=float(abs(v).max()))
            for field in FIELDS[2:]+["stops"]:
                row[field] = np.percentile(a[field][mask], [5, 50, 95]).tolist()
            rows[name] = row
        report[key] = rows
    return report


def viewer(info, a, report):
    # Keep exact 32-bit linear values in the file. Only the canvas applies
    # a display transfer. Surface type and water thickness stay inspectable.
    stack = np.stack(list(a.values())).astype("<f4", copy=False)
    config = dict(info=info, fields=list(a), report=report,
                  payload=base64.b64encode(zlib.compress(stack.tobytes(), 5)).decode("ascii"))
    template = Path(__file__).with_suffix(".html").read_text(encoding="utf-8")
    return template.replace("/*RECORDS*/null", json.dumps(config, separators=(",", ":")))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe", type=Path)
    parser.add_argument("--json", type=Path)
    parser.add_argument("--html", type=Path)
    args = parser.parse_args()
    info, a = load(args.probe)
    report = describe(a)
    for region, rows in report.items():
        if not isinstance(rows, dict):
            print(region, rows)
            continue
        for key, row in rows.items():
            lo, med, hi = row["stops"]
            print(f"{region} {key}: {row['count']} samples, change {lo:.4f} / {med:.4f} / {hi:.4f} EV")
    if args.json:
        args.json.write_text(json.dumps(dict(info=info, report=report), indent=2)+"\n", encoding="utf-8")
    if args.html:
        args.html.write_text(viewer(info, a, report), encoding="utf-8")


if __name__ == "__main__":
    main()
