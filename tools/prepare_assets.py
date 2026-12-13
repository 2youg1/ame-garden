#!/usr/bin/env python3
"""Check and pack the CC0 source textures listed in the project manifest."""
import argparse
import concurrent.futures as futures
import hashlib
import json
import os
import struct
import tempfile
import time
import urllib.request
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / 'assets'


def valid(path, entry):
    return (path.is_file() and path.stat().st_size == entry['bytes']
            and hashlib.sha256(path.read_bytes()).hexdigest() == entry['sha256'])


def fetch(path, entry, offline):
    if valid(path, entry):
        return
    if path.exists():
        raise ValueError(f'{path} differs from the manifest. Move it aside or restore the original.')
    if offline:
        raise FileNotFoundError(path)
    url = entry['url']
    if not url.startswith('https://dl.polyhaven.org/file/ph-assets/'):
        raise ValueError(f'Unrecognized asset URL {url}')
    req = urllib.request.Request(url, headers={'User-Agent': 'GardenInRain/1.0 (CC0 scene assets)'})
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as file:
        tmp = Path(file.name)
    try:
        for attempt in range(3):
            try:
                with urllib.request.urlopen(req, timeout=90) as response:
                    data = response.read(entry['bytes'] + 1)
                tmp.write_bytes(data)
                if not valid(tmp, entry):
                    raise ValueError(f'Checksum mismatch for {path.name}')
                tmp.replace(path)
                print(f'Checked {path.name}', flush=True)
                return
            except (OSError, ValueError):
                if attempt == 2:
                    raise
                time.sleep(2 ** attempt)
    finally:
        tmp.unlink(missing_ok=True)


def pack(dest, folder, records):
    with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as file:
        tmp = Path(file.name)
    try:
        with tmp.open('wb') as file:
            file.write(struct.pack('<I', len(records)))
            for index, (name, rec) in enumerate(records):
                if rec['id'] != index:
                    raise ValueError(f'Wrong material order at {name}')
                images = []
                for fn in rec['files']:
                    with Image.open(folder / fn) as src:
                        n = rec.get('size', 2048)
                        x, y = rec.get('origin', [0, 0])
                        if src.size != (n, n) or min(x, y) < 0 or max(x, y) + 2048 > n:
                            raise ValueError(f'Unexpected dimensions or crop window for {name}')
                        # Pack only the section containing the chosen leaf.
                        texels = src.crop((x, y, x + 2048, y + 2048)) if n > 2048 else src
                        images.append(np.asarray(texels.convert('RGB')))
                color, normal, arm = images
                height, width, _ = color.shape
                if (height, width) != (2048, 2048):
                    raise ValueError(f'Unexpected resolution at {name}')
                if rec['channels'][2] == 'Rough':
                    arm = np.stack([np.full_like(arm[:, :, 0], 255), arm[:, :, 0]], axis=-1)
                pixels = np.concatenate([color, normal, arm[:, :, :2]], axis=2)
                file.write(struct.pack('<II', width, height))
                pixels.tofile(file)
            file.flush()
            os.fsync(file.fileno())
        tmp.replace(dest)
    finally:
        tmp.unlink(missing_ok=True)
    print(f'Packed {len(records)} materials in {dest.name}')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--source', type=Path, default=ASSETS / 'maps')
    ap.add_argument('--output', type=Path, default=ASSETS / 'textures.bin')
    ap.add_argument('--offline', action='store_true', help='Disallow downloads')
    ap.add_argument('--verify-only', action='store_true')
    args = ap.parse_args()
    args.source.mkdir(parents=True, exist_ok=True)
    record = json.loads((ASSETS / 'materials.json').read_text(encoding='utf8'))
    records = sorted(record.items(), key=lambda x: x[1]['id'])
    tasks = []
    with futures.ThreadPoolExecutor(max_workers=3) as executor:
        for name, rec in records:
            for filename, source in zip(rec['files'], rec['sources'], strict=True):
                if Path(filename).name != filename or not filename.endswith('.jpg'):
                    raise ValueError(f'Unexpected filename for {name}')
                tasks.append(executor.submit(fetch, args.source / filename, source, args.offline or args.verify_only))
        for task in tasks:
            task.result()
    print(f'All {len(tasks)} texture maps passed SHA-256 checks.')
    if not args.verify_only:
        pack(args.output, args.source, records)


if __name__ == '__main__':
    main()
