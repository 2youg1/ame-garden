#!/usr/bin/env python3
"""Build a self-contained, offline two-frame colour inspection tool."""

from argparse import ArgumentParser
from base64 import b64encode
import json
from pathlib import Path

from PIL import Image


def image(path):
    # Export a flat sRGB plate without EXIF, thumbnails or file paths.
    from io import BytesIO

    with Image.open(path) as src:
        buf = BytesIO()
        pixels = src.convert("RGB")
        pixels.info.clear()
        pixels.save(buf, "PNG", compress_level=2)
        return src.size, "data:image/png;base64," + b64encode(buf.getvalue()).decode(
            "ascii"
        )


def luminance(path, size):
    """Read a display-linear Rec.2020 master with explicit white luminance."""
    import numpy as np
    import OpenEXR

    frame = OpenEXR.File(str(path))
    head = frame.header()
    if not np.allclose(
        head["chromaticities"],
        [0.708, 0.292, 0.17, 0.797, 0.131, 0.046, 0.3127, 0.329],
        atol=0.0001,
    ):
        raise ValueError("Expected a Rec.2020 master")
    rgb = frame.channels()["RGB"].pixels.astype("f")
    width, height = size
    if rgb.shape != (height, width, 3):
        raise ValueError("Master dimensions differ from display proof")
    y = (rgb @ np.float32([0.2627, 0.6780, 0.0593])) * head["whiteLuminance"]
    if not (np.isfinite(y).all() and y.min() >= 0 and y.max() <= 1024):
        raise ValueError("Expected a 1000 cd/m² proof")
    # 4×4 samples preserve exposure and keep the standalone document small.
    if width % 4 or height % 4:
        raise ValueError("For HDR, dimensions must be divisible by four")
    a = y.reshape(height // 4, 4, width // 4, 4).mean(axis=(1, 3))
    return b64encode(np.rint(a * 60).astype("<u2").tobytes()).decode("ascii")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("a", type=Path)
    parser.add_argument("b", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--masters", nargs=2, type=Path)
    parser.add_argument("--title", default="画面色彩对照")
    parser.add_argument("--names", nargs=2, default=["参考", "三维渲染"])
    args = parser.parse_args()
    sa, a = image(args.a)
    sb, b = image(args.b)
    if sa != sb or min(sa) < 128:
        raise ValueError(
            "Choose two matching sRGB frames of at least 128 pixels on each axis"
        )
    data = dict(title=args.title, names=args.names, images=[a, b], size=sa)
    if args.masters:
        data["hdr"] = [luminance(p, sa) for p in args.masters]
    # Never interpret file names or captions as document markup.
    payload = (
        json.dumps(data, ensure_ascii=False)
        .replace("<", "\\u003c")
        .replace(">", "\\u003e")
        .replace("&", "\\u0026")
    )
    content = Path(__file__).with_name("palette.html").read_text(encoding="utf8")
    assert content.count("/*PLATES*/null") == 1
    if args.output.resolve() in {
        p.resolve()
        for p in (
            args.a,
            args.b,
            *(args.masters or []),
            Path(__file__).with_name("palette.html"),
        )
    }:
        raise ValueError("Choose a separate output document")
    args.output.parent.mkdir(exist_ok=True, parents=True)
    args.output.write_text(content.replace("/*PLATES*/null", payload), encoding="utf8")


if __name__ == "__main__":
    main()
