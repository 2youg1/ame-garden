#!/usr/bin/env python3
"""Rip individual boards from the CC0 Japanese cedar scan in assets/lumber.json."""

import argparse
import json
import struct
import tempfile
from pathlib import Path
import numpy as np
from PIL import Image
from prepare_assets import ASSETS, fetch

# The separation valleys of the height scan, in source x pixels. Leave a
# margin for the original round-over; the model has its own bevels.
BREAKS = (
    31,
    608,
    1195,
    1777,
    2360,
    2931,
    3529,
    4112,
    4705,
    5286,
    5902,
    6494,
    7067,
    7624,
    8223,
)
# Column, start (1/8 of a board length), run, direction. A shorter, less
# distinct piece is reserved for each narrow infill at a column.
SEAT = (
    (3, 0.50, 1.01, 1),
    (1, 0.02, 1.06, 1),
    (12, 1.10, 1.06, 1),
    (10, 2.11, 1.06, 1),
    (5, 1.63, 1.15, 1),
    (4, 2.52, 1.08, 1),
    (6, 5.95, 1.20, 1),
    (1, 5.27, 1.28, 1),
    (11, 1.17, 1.13, 1),
    (3, 2.67, 1.06, -1),
    (0, 0.75, 1.15, 1),
    (10, 4.20, 1.17, 1),
    (8, 1.50, 1.10, -1),
    (6, 2.44, 1.08, 1),
    (11, 3.65, 1.06, 1),
    (1, 2.1, 1.09, 1),
    (0, 5.35, 1.18, 1),
)
BACK = (
    (3, 6.5, 0.85, -1),
    (5, 0.09, 0.93, 1),
    (8, 3.78, 0.90, -1),
    (2, 4.52, 0.85, -1),
    (0, 6.51, 1.05, 1),
    (11, 0.09, 1.03, 1),
    (4, 1.54, 0.95, 1),
    (6, 0.86, 1.08, 1),
    (1, 3.26, 1.17, 1),
    (5, 3.90, 1.01, 1),
    (12, 2.27, 1.0, 1),
    (3, 4.39, 1.08, 1),
    (10, 1.04, 1.02, 1),
    (6, 3.58, 1.08, -1),
    (4, 0.22, 1.10, -1),
    (0, 2.41, 1.09, -1),
    (5, 5.44, 1.06, -1),
)
RAILS = (2, 12, 0, 3, 4, 11, 5, 10, 13, 1, 8, 6)


def swatches(files):
    src = [
        Image.open(f).convert(mode)
        for f, mode in zip(files, ("RGB", "RGB", "RGB", "L"))
    ]
    if any(s.size != (8192, 8192) for s in src):
        raise ValueError("Expected four 8K Japanese cedar maps")
    for i, (col, y, span, orient) in enumerate(
        SEAT + BACK + tuple((c, 0, 8, 1) for c in RAILS)
    ):
        width = BREAKS[col + 1] - BREAKS[col]
        margin = round(width * 0.085)
        roi = (
            BREAKS[col] + margin,
            round(y * 1024),
            BREAKS[col + 1] - margin,
            round((y + span) * 1024),
        )
        size = (512, 1024) if i < 34 else (256, 4096)
        rgb, nor, arm, surface = [
            np.array(s.crop(roi).resize(size, Image.Resampling.LANCZOS), np.float32)
            for s in src
        ]
        # Separate the intensity pattern from the orange hue of the scan.
        # Preserve low-frequency figure, narrow latewood bands, relief and
        # pores as distinct channels. OpenGL +Y points up the image.
        L = np.log(np.maximum(rgb[:, :, 0] * 0.47 + rgb[:, :, 1] * 0.53, 40))
        low = np.asarray(
            Image.fromarray(L)
            .resize((size[0] // 7, size[1] // 7), Image.Resampling.BOX)
            .resize(size, Image.Resampling.BICUBIC)
        )
        mid = np.median(L)
        # Neutral black level follows the sawn board, not the full sheet.
        signal = np.stack(
            (
                0.5 + (low - mid) * 2.58,
                0.5 + (L - low) * 3.73,
                0.5 + (surface - np.median(surface)) * 0.049,
                nor[:, :, 0] / 255,
                0.5 + (nor[:, :, 1] / 255 - 0.5) * orient,
                nor[:, :, 2] / 255,
                arm[:, :, 0] / 255,
                arm[:, :, 1] / 255,
            ),
            axis=-1,
        )
        if orient < 0:
            signal = signal[::-1]
        yield size, np.rint(signal.clip(0, 1) * 255).astype(np.uint8)


def assemble(folder, output, offline):
    manifest = json.loads((ASSETS / "lumber.json").read_text())
    folder.mkdir(exist_ok=True, parents=True)
    files = []
    for name, source in zip(manifest["files"], manifest["sources"], strict=True):
        path = folder / name
        fetch(path, source, offline)
        files.append(path)
    with tempfile.NamedTemporaryFile(dir=output.parent, delete=False) as file:
        tmp = Path(file.name)
    try:
        with tmp.open("wb") as file:
            file.write(struct.pack("<8sI", b"SUGISAW1", len(SEAT + BACK + RAILS)))
            for size, colors in swatches(files):
                file.write(struct.pack("<II", *size))
                file.write(colors.tobytes())
        tmp.replace(output)
    finally:
        tmp.unlink(missing_ok=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ASSETS / "maps")
    parser.add_argument("--output", type=Path, default=ASSETS / "sugi.bin")
    parser.add_argument("--offline", action="store_true")
    args = parser.parse_args()
    assemble(args.source, args.output, args.offline)
