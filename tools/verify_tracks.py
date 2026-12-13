#!/usr/bin/env python3
"""A moving ramp, occlusion, a frame offset and a one-exposure light pulse."""

import struct
import subprocess as sp
from io import BytesIO
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np
from check_tracks import DTYPE, Tracks, analyze, decoder

W, H, N = 96, 54, 9


def test_tracks():
    out = BytesIO()
    out.write(b"AMETRACK" + struct.pack("<10I", 1, W, H, 24, 12, N, 5, DTYPE.itemsize, 37, 36))
    for f in range(N):
        a = np.zeros(5, dtype=DTYPE)
        a["id"] = a["joint"] = np.arange(5)
        a["face"] = np.arange(5) + 86
        a["support"] = [8, 8, 7, 8, 8]
        a["kind"] = [37, 37, 37, 36, 37]
        a["age"] = [99, 99, 0.01, 99, 0.1]
        a["depth"] = 6
        a["y"] = np.arange(5) * 8 + 6
        a["x"] = 23.5 + f
        if f == 4:
            a = np.delete(a, 1)  # temporarily hidden
        out.write(struct.pack("<I", len(a)) + a.tobytes())
    return out.getvalue()


def images():
    # Two leading frames outside the measurement interval test the clock.
    for f in range(-2, N):
        a = np.broadcast_to((np.arange(W) - f) * 6 + 172, (H, W)).astype("<u2")
        if f == 4:
            a[5:8] += 96
        if f == 3:
            a[13:16] += 300  # cannot be compared across the gap
        yield a


def check(res):
    g = res["groups"]
    assert res["frames"] == 9 and res["first"] == 12
    assert g["interior"]["samples"] == 18 and g["partial"]["samples"] == 7
    assert g["recent_rain"]["samples"] == 7 and g["twig"]["samples"] == 7
    assert g["interior"]["speed_px"] == [1.0] * 3
    assert g["interior"]["acceleration_px"] == [0.0] * 3
    assert g["interior"]["excursions_gt_4_pct"] == round(100 / 18, 4)
    pulse = res["events"][0]
    assert (pulse["frame"], pulse["id"], pulse["delta"]) == (16, 0, round(96 * 255 / 876, 3))
    return res


def main():
    data = test_tracks()
    for invalid in (b"WRONG" + data[5:], data[:-1], data + b"x"):
        try:
            list(Tracks(BytesIO(invalid)))
        except ValueError:
            pass
        else:
            raise AssertionError("Accepted corrupt tracking data")
    gold = check(analyze(Tracks(BytesIO(data)), images(), 10))
    with TemporaryDirectory() as root:
        video = Path(root) / "chart.mkv"
        cmd = [
            "ffmpeg",
            "-v",
            "error",
            "-f",
            "rawvideo",
            "-pix_fmt",
            "yuv444p10le",
            "-video_size",
            f"{W}x{H}",
            "-framerate",
            "24",
            "-i",
            "pipe:0",
            "-vf",
            "setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=limited",
            "-c:v",
            "libx264",
            "-qp",
            "0",
            "-threads",
            "1",
            "-color_range",
            "tv",
            "-colorspace",
            "bt709",
            "-color_primaries",
            "bt709",
            "-color_trc",
            "bt709",
            str(video),
        ]
        chroma = np.full((H, W, 2), 512, "<u2").tobytes()
        sp.run(cmd, check=True, input=b"".join(a.tobytes() + chroma for a in images()))
        with decoder(video, W, H) as decoded:
            recovered = check(analyze(Tracks(BytesIO(data)), decoded, 10))
            assert gold == recovered
    print(
        "Passed moving ramp, temporarily hidden marker, one-frame pulse, timing, tracking data validation and 10-bit luma decode."
    )


if __name__ == "__main__":
    main()
