"""Admit one native render into a shot only after checking its RGB frame stream."""

import hashlib
import json
import re
import shutil
import subprocess as sp
import tempfile
import zlib
from argparse import ArgumentParser
from pathlib import Path

from render_shots import encoder, verify
from timeline import CUTS, FPS


def require(flag, message):
    if not flag:
        raise ValueError(message)


def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        while b := f.read(1 << 20):
            h.update(b)
    return h.hexdigest()


def unpack(root, record, stride):
    start, n = record["first"], record["frames"]
    require(
        type(n) is int and type(start) is int and 0 < n <= 24, "Incorrect partition"
    )
    path = root / record["name"]
    require(
        path.is_file()
        and not path.is_symlink()
        and path.stat().st_size == record["size"],
        "Incomplete part",
    )
    require(path.stat().st_size <= stride * n + (1 << 20), "Excessive part length")
    require(sha(path) == record["sha256"], "Damaged transport")
    h = hashlib.sha256()
    stream = zlib.decompressobj()
    have = 0
    limit = n * stride
    with path.open("rb") as f:
        while data := f.read(1 << 20):
            pending = data
            while pending:
                block = stream.decompress(pending, min(4 << 20, limit - have + 1))
                pending = stream.unconsumed_tail
                have += len(block)
                require(have <= limit, "Oversize RGB stream")
                h.update(block)
                yield block
    require(stream.eof and not stream.unused_data and have == limit, "Partial frame")
    require(h.hexdigest() == record["rgb48le_sha256"], "RGB checksum mismatch")


def read_report(folder, source=None, ticket=None):
    report = json.loads((folder / "report.json").read_bytes())
    config = report["task"]
    require(config["version"] in {"win-x64-v1", "win-x64-v2", "win-x64-v3", "win-x64-v4", "win-x64-v5", "win-x64-v6", "win-x64-v7", "win-x64-v8", "win-x64-v9", "win-x64-v10", "win-x64-v11", "win-x64-v12"}, "Unknown capture format")
    encoded = config["version"] != "win-x64-v1"
    require(
        all(
            type(config[k]) is int
            for k in ("shot", "first", "frames", "width", "quality", "samples", "block")
        ),
        "Invalid task",
    )
    require(
        1 <= config["block"] <= 12 and 1 <= config["frames"] <= 96, "Bad batch length"
    )
    require(
        0 <= config["quality"] <= 3 and 1 <= config["samples"] <= 32,
        "Bad render settings",
    )
    shot = config["shot"]
    require(
        type(shot) is int and 0 <= shot < len(CUTS) - 1, "Shot missing from master cut"
    )
    total = CUTS[shot + 1] - CUTS[shot]
    require(
        0 <= config["first"] < config["first"] + config["frames"] <= total,
        "Off the timeline",
    )
    require(config["width"] in {640, 768, 960, 1280, 1920}, "Unsupported resolution")
    if ticket:
        require(report["ticket"] == ticket, "Wrong job")
    if source:
        keys = {
            "field": "field.json",
            "renderer": "ame-render.exe",
            "embree": "embree4.dll",
        }
        if encoded:
            keys["encoder"] = "picture.exe"
        if int(config["version"].rsplit("-v", 1)[1]) >= 12 and shot in (6, 7, 18, 22):
            keys["timber"] = "timber.json"
        for key, name in keys.items():
            require(report[key] == sha(source / name), "Build mismatch for " + name)
    identity = hashlib.sha256(
        json.dumps(config, sort_keys=True, separators=(",", ":")).encode()
    ).hexdigest()[:20]
    if report["ticket"] == "trial":
        require(
            config
            == {
                "version": "win-x64-v1",
                "shot": 23,
                "first": 54,
                "frames": 8,
                "width": 768,
                "samples": 5,
                "quality": 1,
                "block": 4,
            },
            "Unexpected trial settings",
        )
    else:
        require(report["ticket"] == "take-" + identity, "Job digest mismatch")
    pos = config["first"]
    ext = "h264" if encoded else "rgb48le.zlib"
    raw_size = config["width"] * (config["width"] * 9 // 16) * 6
    for part in report["parts"]:
        expected = min(config["block"], config["first"] + config["frames"] - pos)
        require(
            type(part["frames"]) is int and expected > 0 and part["frames"] == expected,
            "Bad block boundary",
        )
        require(
            type(part["size"]) is int
            and 0 < part["size"] <= expected * raw_size + (1 << 20),
            "Excessive part length",
        )
        if encoded:
            require(
                len(part["frame_hashes"]) == expected
                and all(
                    re.fullmatch(r"[0-9a-f]{64}", s)
                    for s in (part["yuv444p10le_sha256"], *part["frame_hashes"])
                ),
                "Missing master checksum",
            )
        require(
            part["first"] == pos and part["name"] == f"s{shot:02d}-f{pos:05d}.{ext}",
            "Overlapping, reordered or absent frames",
        )
        pos += part["frames"]
    require(pos == config["first"] + config["frames"], "Incomplete job")
    return report


def admit_master(folder, report, pending):
    """Rewrap closed GOPs on a common time base, then verify decoded 10-bit planes."""
    config = report["task"]
    w = config["width"]
    stride = w * (w * 9 // 16) * 6
    for record in report["parts"]:
        path = folder / record["name"]
        require(
            path.is_file()
            and not path.is_symlink()
            and path.stat().st_size == record["size"]
            and sha(path) == record["sha256"],
            "Master file digest mismatch",
        )
    # No B-frames. Rebuild display timestamps for the entire take in a single pass.
    mux = [
        "ffmpeg",
        "-nostdin",
        "-v",
        "error",
        "-threads",
        "1",
        "-f",
        "h264",
        "-framerate",
        str(FPS),
        "-r",
        str(FPS),
        "-i",
        "pipe:0",
        "-an",
        "-c:v",
        "copy",
        "-bsf:v",
        f"setts=pts=N*1000/{FPS}:dts=N*1000/{FPS}:duration=1000/{FPS}:time_base=1/1000",
        str(pending),
    ]
    with sp.Popen(mux, stdin=sp.PIPE) as child:
        with child.stdin:
            for record in report["parts"]:
                with (folder / record["name"]).open("rb") as stream:
                    shutil.copyfileobj(stream, child.stdin, 1 << 20)
        require(child.wait() == 0, "Master mux error")
    verify(pending, config["frames"], w)
    command = [
        "ffmpeg",
        "-nostdin",
        "-v",
        "error",
        "-xerror",
        "-threads",
        "2",
        "-i",
        str(pending),
        "-map",
        "0:v:0",
        "-fps_mode",
        "passthrough",
        "-pix_fmt",
        "yuv444p10le",
        "-threads:v",
        "1",
        "-f",
        "rawvideo",
        "pipe:1",
    ]
    with sp.Popen(command, stdout=sp.PIPE) as child:
        with child.stdout:
            for record in report["parts"]:
                remain = record["frames"] * stride
                h = hashlib.sha256()
                while remain:
                    data = child.stdout.read(min(remain, 1 << 20))
                    require(data, "Truncated 10-bit master")
                    remain -= len(data)
                    h.update(data)
                require(
                    h.hexdigest() == record["yuv444p10le_sha256"],
                    "Decoded pixels differ from encoder input",
                )
            require(not child.stdout.read(1), "Unexpected trailing frame")
        require(child.wait() == 0, "Master decode failed")


def collect(folder, report, output, raw=False):
    config = report["task"]
    w = config["width"]
    count = config["frames"]
    stride = w * (w * 9 // 16) * 6
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        pending = Path(tmp) / output.name
        if config["version"] != "win-x64-v1":
            require(not raw, "This job contains the YUV master only")
            admit_master(folder, report, pending)
            pending.replace(output)
            print(
                f"Checked {count} YUV frames at {FPS} fps, {w} x {w * 9 // 16}, {sha(output)}"
            )
            return
        process = None
        if raw:
            dest = pending.open("wb")
        else:
            process = sp.Popen(encoder(pending, w, False, True), stdin=sp.PIPE)
            dest = process.stdin
        try:
            with dest:
                for row in report["parts"]:
                    for data in unpack(folder, row, stride):
                        dest.write(data)
            if process:
                require(process.wait() == 0, "Video encode error")
                verify(pending, count, w)
        finally:
            if process and process.poll() is None:
                process.terminate()
                process.wait()
        pending.replace(output)
    print(f"Checked {count} frames at {FPS} fps, {w} x {w * 9 // 16}, {sha(output)}")


def main():
    p = ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--build", required=True, type=Path)
    p.add_argument("--ticket", required=True)
    p.add_argument("--raw", action="store_true")
    a = p.parse_args()
    report = read_report(a.folder, a.build, a.ticket)
    collect(a.folder, report, a.output, a.raw)


if __name__ == "__main__":
    main()
