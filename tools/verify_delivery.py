#!/usr/bin/env python3
"""Exercise the paired intermediate format without requiring a rendered shot."""

from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

import numpy as np

from render_shots import encode, encoder, verify


def samples(width, height, frames):
    """Moving narrow luminance and chroma bands over a wide tonal range."""
    x, y = np.meshgrid(np.arange(width), np.arange(height))
    for t in range(frames):
        p = min(t, frames - 1 - t)
        bands = np.sin(
            y * 0.029 + np.cos(x * 0.93 + 0.33 * p) + np.cos(y * 0.583 + 0.33 * p)
        )
        light = np.maximum(0.0, bands) ** 6
        shade = 0.024 + 0.62 * x / width
        plate = np.stack(
            (
                0.44 * shade + 0.37 * light,
                shade + 0.23 * light,
                0.64 * shade + 0.35 * light,
            ),
            axis=-1,
        )

        def bytes16(a):
            return np.uint16(a * 65535 + 0.5).astype("<u2").tobytes()

        yield bytes16(plate), bytes16(np.sqrt(plate) * 0.695)


def check(directory, width=320, n=8):
    height = width * 9 // 16
    frames = list(samples(width, height, n))
    for i in (0, 1):
        src = BytesIO(
            b"".join(x for pair in frames[i * n // 2 : (i + 1) * n // 2] for x in pair)
        )
        encode(src, n // 2, directory / f"a{i}.mkv", width, directory / f"b{i}.mkv")
        if src.read(1):
            raise ValueError("Residual input")
    framebytes = width * height * 6
    for track, label in enumerate(("a", "b")):
        pq = bool(track)
        args = encoder(directory / "ignore", width, pq, True)
        # Same range and dither, without compression. Check against the
        # input to each codec, including every chroma sample.
        args = args[: args.index("-color_range")] + [
            "-c:v",
            "rawvideo",
            "-threads",
            "1",
            "-pix_fmt",
            "yuv444p10le",
            "-f",
            "rawvideo",
            "-",
        ]
        yuv = []
        for block in range(2):
            path = directory / f"{label}{block}.mkv"
            raw = b"".join(
                q[track] for q in frames[block * n // 2 : (block + 1) * n // 2]
            )
            reference = subprocess.check_output(args, input=raw)
            decoded = subprocess.check_output(
                [
                    "ffmpeg",
                    "-nostdin",
                    "-v",
                    "error",
                    "-threads",
                    "1",
                    "-i",
                    str(path),
                    "-f",
                    "rawvideo",
                    "-threads",
                    "1",
                    "-pix_fmt",
                    "yuv444p10le",
                    "-",
                ]
            )
            if reference != decoded or len(decoded) != framebytes * n // 2:
                raise ValueError(f"{label} {block} differs from its uncompressed input")
            yuv.append(decoded)
            for count, transfer in [(n // 2, not pq), (n, pq)]:
                try:
                    verify(path, count, width, transfer)
                except ValueError:
                    continue
                raise ValueError("Wrong frame count or colour parameters accepted")
        if yuv[0][-framebytes:] != yuv[1][:framebytes]:
            raise ValueError("Static exposure changed at boundary")
        print(
            ("BT.2020 PQ" if pq else "BT.709"),
            n,
            "frames and cut agree at every 10-bit 4:4:4 sample",
        )


if __name__ == "__main__":
    with TemporaryDirectory() as temp:
        check(Path(temp))
