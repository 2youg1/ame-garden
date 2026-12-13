"""Offline Windows x64 runner for a pinned renderer and a single bounded shot."""

import ctypes
import hashlib
import json
import os
import re
import shutil
import subprocess as sp
import sys
import tempfile
import time
import zipfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
FIELD = "c9d9514593daadf710cf9d8de276c73f0f0eb895d32492102def6deb3453d854"
TIMBER = "64f4cbc6ff61b5f7dbe6c47b1ef876464362ffe3601d33cc57ef2d0cde43b367"
TIMBER_SHOTS = (6, 7, 18, 22)
VERSION = "win-x64-v12"
LEGACY = "win-x64-v1"
FRAMES = (
    182,
    160,
    196,
    149,
    215,
    172,
    129,
    161,
    180,
    180,
    186,
    205,
    143,
    136,
    141,
    177,
    152,
    179,
    180,
    135,
    213,
    239,
    180,
    360,
)
MIB = 1024 * 1024


def info(*s):
    print(*s, flush=True)


def check(value, why):
    if not value:
        raise RuntimeError(why)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        while b := f.read(2 * MIB):
            h.update(b)
    return h.hexdigest()


def matches(path, item):
    return (
        path.is_file()
        and not path.is_symlink()
        and path.stat().st_size == item["size"]
        and digest(path) == item["sha256"]
    )


def prepare(home, manifest="field.json", expected=FIELD, bundle="field-v1.zip"):
    header = (HERE / manifest).read_bytes()
    check(sha(header) == expected, "Scene manifest mismatch")
    assets = home / "assets"
    assets.mkdir(parents=True, exist_ok=True)
    todo = [p for p in json.loads(header) if not matches(assets / p["target"], p)]
    if not todo:
        return
    with zipfile.ZipFile(home / bundle) as pack:
        entries = {Path(e.filename).name: e for e in pack.infolist()}
        for item in todo:
            target = assets / item["target"]
            info("Verifying scene asset", target.name)
            stream = zlib.decompressobj()
            with tempfile.NamedTemporaryFile(dir=assets, delete=False) as f:
                partfile = Path(f.name)
                for part in item["parts"]:
                    entry = entries[part["asset"]]
                    check(entry.file_size == part["size"], "Unexpected part length")
                    raw = pack.read(entry)
                    check(sha(raw) == part["sha256"], "Invalid scene fragment")
                    f.write(stream.decompress(raw))
                f.write(stream.flush())
            check(
                stream.eof and not stream.unused_data and matches(partfile, item),
                "Invalid scene asset",
            )
            partfile.replace(target)


def read_job(name):
    if name == "trial":
        return {
            "version": LEGACY,
            "shot": 23,
            "first": 54,
            "frames": 8,
            "width": 768,
            "samples": 5,
            "quality": 1,
            "block": 4,
        }
    check(re.fullmatch("take-[0-9a-f]{20}", name), "Bad ticket")
    task = json.loads((HERE / "task.json").read_bytes())
    check(
        type(task) is dict
        and set(task)
        == {
            "version",
            "shot",
            "first",
            "frames",
            "width",
            "samples",
            "quality",
            "block",
        },
        "Ticket fields",
    )
    stamp = sha(json.dumps(task, sort_keys=True, separators=(",", ":")).encode())
    check(
        name == "take-" + stamp[:20] and task["version"] in {VERSION, LEGACY},
        "Ticket identity mismatch",
    )
    check(
        all(type(v) is int for k, v in task.items() if k != "version"),
        "Non-numeric value",
    )
    i = task["shot"]
    check(
        i in {1, 4, 6, 7, 8, 9, 10, 11, 12, 15, 16, 17, 18, 19, 20, 21, 22, 23},
        "Shot requires a different simulation cache",
    )
    check(
        0 <= task["first"] < FRAMES[i]
        and 1 <= task["frames"] <= min(96, FRAMES[i] - task["first"]),
        "Invalid range",
    )
    check(
        task["width"] in (640, 768, 960, 1280, 1920)
        and 1 <= task["samples"] <= 32
        and 0 <= task["quality"] <= 3
        and 1 <= task["block"] <= 12,
        "Invalid camera settings",
    )
    return task


def picture(source, dest, w, count, env):
    # Keep the pre-conversion hash for overlap checks across different batches.
    # Hash every complete frame and the uncompressed block in display order.
    digest = hashlib.sha256()
    frames = []
    with (
        dest.open("wb") as out,
        sp.Popen(
            [str(HERE / "picture.exe"), str(w), str(count)],
            stdin=sp.PIPE,
            stdout=out,
            stderr=sp.PIPE,
            env=env,
        ) as encoder,
    ):
        with encoder.stdin:
            for _ in range(count):
                frame = hashlib.sha256()
                remaining = w * (w * 9 // 16) * 6
                while remaining:
                    block = source.read(min(remaining, MIB))
                    check(block, "Incomplete picture stream")
                    frame.update(block)
                    digest.update(block)
                    encoder.stdin.write(block)
                    remaining -= len(block)
                frames.append(frame.hexdigest())
        result = encoder.stderr.read().strip().decode("ascii")
        check(
            encoder.wait() == 0 and re.fullmatch("[a-f0-9]{64}", result),
            "Cannot create 4:4:4 master",
        )
    return {
        "rgb48le_sha256": digest.hexdigest(),
        "yuv444p10le_sha256": result,
        "frame_hashes": frames,
    }


def clip(source, dest, w, count):
    encoding = zlib.compressobj(2)
    h = hashlib.sha256()
    with dest.open("wb") as f:
        for _ in range(count):
            remaining = w * (w * 9 // 16) * 6
            while remaining:
                b = source.read(min(remaining, MIB))
                check(b, "Incomplete RGB stream")
                h.update(b)
                f.write(encoding.compress(b))
                remaining -= len(b)
        f.write(encoding.flush())
    return h.hexdigest()


def verify(path, record, w, count, compressed=False):
    if not matches(path, record):
        return False
    if compressed:
        return (
            0 < record["size"] <= w * (w * 9 // 16) * 6 * count + MIB
            and len(record["frame_hashes"]) == count
            and all(
                re.fullmatch("[a-f0-9]{64}", item)
                for item in [
                    record["yuv444p10le_sha256"],
                    record["rgb48le_sha256"],
                    *record["frame_hashes"],
                ]
            )
        )
    size = 0
    h = hashlib.sha256()
    stream = zlib.decompressobj()
    with path.open("rb") as f:
        while b := f.read(MIB):
            buf = stream.decompress(b)
            h.update(buf)
            size += len(buf)
    return (
        stream.eof
        and not stream.unused_data
        and h.hexdigest() == record["rgb48le_sha256"]
        and size == w * (w * 9 // 16) * 6 * count
    )


def resident(proc):
    if sys.platform != "win32":
        return 0
    values = (ctypes.c_size_t * 12)()
    if not ctypes.windll.psapi.GetProcessMemoryInfo(
        ctypes.c_void_p(int(proc._handle)), ctypes.byref(values), ctypes.sizeof(values)
    ):
        return 0
    # DWORD cb + DWORD page faults = 8 bytes. PeakWorkingSetSize follows.
    return round(values[1] / MIB)


def write_json(path, s):
    tmp = path.with_suffix(".writing")
    tmp.write_text(json.dumps(s, sort_keys=True, indent=2) + "\n", encoding="ascii")
    tmp.replace(path)


def render(home, task, label, threads, engine):
    first = task["first"]
    stop = first + task["frames"]
    n = task["block"]
    w = task["width"]
    folder = home / "jobs" / engine[:16] / label / str(threads)
    folder.mkdir(exist_ok=True, parents=True)
    compressed = task["version"] == VERSION
    ext = "h264" if compressed else "rgb48le.zlib"
    blocks = [
        (i, min(n, stop - i), folder / f"s{task['shot']:02d}-f{i:05d}.{ext}")
        for i in range(first, stop, n)
    ]
    log = folder / "render.log"
    rates = folder / "speed.json"
    clips = []
    for i, count, path in blocks:
        record = path.with_suffix(".json")
        if not path.is_file() or not record.is_file():
            break
        try:
            item = json.loads(record.read_bytes())
            if not (
                item["first"] == i
                and item["frames"] == count
                and item["name"] == path.name
                and verify(path, item, w, count, compressed)
            ):
                break
        except (KeyError, ValueError, zlib.error):
            break
        clips.append(item)
    start = first + sum(k["frames"] for k in clips)
    info(
        f"Shot {task['shot']}, {w}x{w * 9 // 16}, {threads} threads, {start - first}/{stop - first} frames cached"
    )
    if start == stop:
        return (
            folder,
            clips,
            json.loads(rates.read_bytes())
            if rates.exists()
            else {"threads": threads, "cached": True},
        )
    params = [task["shot"], start, stop - start, w, task["samples"], task["quality"]]
    env = {
        k: v
        for k, v in os.environ.items()
        if k.upper()
        in {
            "OS",
            "SYSTEMROOT",
            "WINDIR",
            "COMSPEC",
            "TEMP",
            "TMP",
            "NUMBER_OF_PROCESSORS",
            "PROCESSOR_ARCHITECTURE",
            "USERPROFILE",
            "LOCALAPPDATA",
        }
    }
    env.update(
        GARDEN_PIXELS="rgb48le",
        GARDEN_THREADS=str(threads),
        OMP_WAIT_POLICY="PASSIVE",
        OMP_DYNAMIC="FALSE",
        OMP_NUM_THREADS=str(threads),
    )
    then = time.monotonic()
    peak = 0
    with log.open("wb") as out:
        proc = sp.Popen(
            [str(HERE / "ame-render.exe"), *map(str, params)],
            cwd=home,
            stdin=sp.DEVNULL,
            stdout=sp.PIPE,
            stderr=out,
            env=env,
        )
        try:
            for i, count, path in blocks[len(clips) :]:
                tmp = folder / "stream.part"
                if compressed:
                    payload = picture(proc.stdout, tmp, w, count, env)
                else:
                    payload = {"rgb48le_sha256": clip(proc.stdout, tmp, w, count)}
                peak = max(peak, resident(proc))
                info(
                    f"{i + count - first}/{stop - first} frames, {time.monotonic() - then:.1f}s elapsed, {peak} MiB peak renderer working set"
                )
                item = {
                    "name": path.name,
                    "first": i,
                    "frames": count,
                    "size": tmp.stat().st_size,
                    "sha256": digest(tmp),
                    **payload,
                }
                check(verify(tmp, item, w, count, compressed), "Readback failed")
                tmp.replace(path)
                write_json(path.with_suffix(".json"), item)
                clips.append(item)
            check(
                not proc.stdout.read(1) and proc.wait() == 0,
                "Renderer did not end cleanly",
            )
        except BaseException:
            if proc.poll() is None:
                proc.terminate()
                proc.wait()
            info(f"Renderer status 0x{proc.returncode & 0xFFFFFFFF:08x}")
            raise
        finally:
            proc.stdout.close()
    times = [
        float(t)
        for t in re.findall(
            r"shot [0-9]+ frame [0-9]+ +([0-9.]+)s ", log.read_text(errors="replace")
        )
    ]
    useful = times[1:] or times
    perf = {
        "threads": threads,
        "frames_timed": len(times),
        "render_s": times,
        "wall_s": round(time.monotonic() - then, 3),
        "peak_mib": peak,
        "seconds_per_frame": round(sum(useful) / max(len(useful), 1), 4),
    }
    write_json(rates, perf)
    info(perf)
    return folder, clips, perf


def main():
    home = Path(sys.argv[1]).resolve()
    out = Path(sys.argv[2]).resolve()
    label = sys.argv[3]
    threads = int(sys.argv[4])
    check(
        sys.platform == "win32" and ctypes.sizeof(ctypes.c_void_p) == 8,
        "Windows x64 required",
    )
    check(threads in {4, 6, 8, 10, 12, 14, 16}, "Bad thread count")
    job = read_job(label)
    home.mkdir(exist_ok=True, parents=True)
    out.mkdir(exist_ok=True, parents=True)
    check(not any(out.iterdir()), "Output must be a new directory")
    need = job["width"] ** 2 * 9 // 16 * 6 * job["frames"]
    use_timber = job["shot"] in TIMBER_SHOTS
    reserve = (2100 if use_timber else 1400) * MIB
    check(
        shutil.disk_usage(home).free > 2 * need + reserve,
        "Not enough free space for a verified local copy and the handoff",
    )
    prepare(home)
    if use_timber:
        prepare(home, "timber.json", TIMBER, "timber-v1.zip")
    engine = digest(HERE / "ame-render.exe")
    trials = []
    parts = None
    origin = None
    for k in [8, 12] if label == "trial" else [threads]:
        folder, clips, speed = render(home, job, label, k, engine)
        if parts is None:
            origin = folder
            parts = clips
        else:
            speed["same_rgb"] = [r["rgb48le_sha256"] for r in parts] == [
                r["rgb48le_sha256"] for r in clips
            ]
            info("Identical raw RGB between thread counts:", speed["same_rgb"])
        trials.append(speed)
    for row in parts:
        target = out / row["name"]
        shutil.copyfile(origin / row["name"], target)
        check(matches(target, row), "Handoff failed")
    write_json(
        out / "report.json",
        {
            "task": job,
            "ticket": label,
            "parts": parts,
            "trials": trials,
            "renderer": engine,
            "field": FIELD,
            **({"timber": TIMBER} if use_timber else {}),
            "embree": digest(HERE / "embree4.dll"),
            **(
                {"encoder": digest(HERE / "picture.exe")}
                if job["version"] == VERSION
                else {}
            ),
        },
    )
    info("Ready for upload")


if __name__ == "__main__":
    main()
