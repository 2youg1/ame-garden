#!/usr/bin/env python3
"""Validate the small distributed assets and recover the roof residuals from the PLY alone."""
from hashlib import sha256
from math import sin,cos
from pathlib import Path
from statistics import median
from struct import iter_unpack,unpack
import re

ROOT=Path(__file__).resolve().parents[1]
ASSETS=ROOT/'assets'
HASHES={
    'Gyoen_LiDAR.ply':'ad79729fef0035c7e9eee2114f180c83f79ddeeb8c7dea327ed1b403ef9320a3',
    'site.bin':'d0430339ebec44428e9aa1bb92616be59cb0b21a1888d9f528a0ce98f70ad3e5',
    'crown.dat':'f5a056510cefe333c492e5bd8675202ce9c03ee4fd53408f4d5f31a8e658cfc2',
    'shore.dat':'d1187fa2262dee72668f924ea2170df2ffc0d46893520003d6267fce2466317a',
    'stones.bin':'cbdb243a4382baa8199d7e5bbdbf8559c64adf5587143c2422b0a4392ef17010',
    'materials.json':'53eed8e877ef9adffa6f7ecec9f0986fbea9f30d0d3e613c4a1b4abe139d13c8',
    'lumber.json':'c75009ed28a70072700ff9a297077e7d02f3e8d5c93ca6336da207773a397251',
    'relief.json':'ae4fba30d3f85b6acc26ba749611d3b20a1ab0095396a9df64ad88fd6c6b73ac',
}

def returns():
    """The PLY stores east, north, elevation in metres, then captured colour and class."""
    blob=(ASSETS/'Gyoen_LiDAR.ply').read_bytes()
    header,payload=blob.split(b'end_header\n',1)
    if b'format binary_little_endian 1.0' not in header or len(payload)!=183584*16:
        raise ValueError('Unexpected point cloud layout')
    return iter_unpack('<fffBBBB',payload)

def residual(x,y,z):
    """Signed vertical difference from the fitted hip surface for candidate observations."""
    if not (-3.13062932<x<3.31937068 and -3.0498117<y<3.2701883 and 3.285<z<4.205):
        return None
    a=-.42930233
    radius=max(abs(cos(a)*x+sin(a)*y),abs(-sin(a)*x+cos(a)*y))
    return z-3.9148+.229851*radius

def main():
    enums=(ROOT/'src'/'scene.h').read_text('utf8')
    kinds=re.search(r'enum\s+Kind\s*:\s*int\s*\{([^}]+)\}',enums).group(1)
    last=kinds.rstrip().rstrip(',').split(',')[-1].strip()
    writer=(ROOT/'blender'/'export.cpp').read_text('utf8')
    if not re.search(r'out\.number\(\s*'+re.escape(last)+r'\s*\+\s*1\s*\)',writer):
        raise ValueError('Blender export does not cover all material IDs in scene.h')
    for filename,target in HASHES.items():
        if sha256((ASSETS/filename).read_bytes()).hexdigest()!=target:
            raise ValueError(f'{filename} differs from the distributed asset')
    print(f'All {len(HASHES)} asset digests match.')
    with (ASSETS/'site.bin').open('rb') as f:
        if unpack('<ifff',f.read(16))!=(1152,.125,-72.,-80.):
            raise ValueError('Unexpected terrain grid')
    errors=[abs(e) for x,y,z,*_ in returns() if (e:=residual(x,y,z)) is not None]
    inliers=sum(e<.1 for e in errors)
    print(f'Hip fit    {inliers}/{len(errors)} within 10 cm, median vertical error {100*median(errors):.2f} cm')
    if (inliers,len(errors))!=(411,456) or not .0208<median(errors)<.021:
        raise ValueError('Check the units or orientation of the survey')
    print('These figures describe the idealised roof planes only.')

if __name__=='__main__':
    main()
