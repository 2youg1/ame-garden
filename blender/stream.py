"""Read the temporary AMEDCC04 geometry stream from scene-export.

Geometry is kept in a read-only memory map. Conversion to view-independent
Blender meshes is done one part at a time. Local (east, up, south) coordinates
become (east, north, up) without mirroring the scene.
"""
from pathlib import Path
from dataclasses import dataclass
import mmap
import re
import struct
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
ENUM = (ROOT / 'src' / 'scene.h').read_text('utf8')
CUTS = (ROOT / 'src' / 'cuts.h').read_text('utf8')
INSERTS = {5: tuple(map(int, re.findall(r'\d+', re.search(r'irisCuts\s*\[\]\s*=\s*\{([\s\d,]+)\}', CUTS).group(1))))}
KINDS = re.search(r'enum\s+Kind\s*:\s*int\s*\{([^}]+)\}', ENUM).group(1)
KINDS = [s.strip() for s in KINDS.rstrip().rstrip(',').split(',')]
K = {name: i for i, name in enumerate(KINDS)}
MATERIAL = np.dtype([('rgb', '<f4', 3), ('kind', '<i4'), ('params', '<f4', 2)])
VIEW = np.dtype([(k, '<f4', 3) for k in (
    'position', 'right', 'up', 'back', 'sun', 'kelvin', 'air'
)] + [(k, '<f4') for k in (
    'fov', 'focus', 'iris', 'wind', 'sunlight', 'fill', 'fog', 'time', 'rain', 'water'
)])
assert VIEW.itemsize == 124 and MATERIAL.itemsize == 24

def xyz(p):
    q = np.empty_like(p, dtype=np.float32, order='C')
    q[..., 0], q[..., 1], q[..., 2] = p[..., 0], -p[..., 2], p[..., 1]
    return q

@dataclass
class Module:
    name: str
    p: np.ndarray
    q: object
    attr: np.ndarray
    faces: np.ndarray
    mat: np.ndarray
    basis: np.ndarray
    tint: np.ndarray
    ao: np.ndarray

    @property
    def is_instanced(self):
        return len(self.basis) > 0

class Scene:
    def __init__(self, path):
        with Path(path).open('rb') as fp:
            self.file = mmap.mmap(fp.fileno(), 0, access=mmap.ACCESS_READ)
        if self.file.read(8) != b'AMEDCC04':
            raise ValueError('Unsupported scene version')
        self.shot, self.frame, self.ensemble, count, tracks = self.read_u32(5)
        if len(KINDS) != count:
            raise ValueError('Header and material indices differ. Rebuild scene-export.')
        self.tracks = {}
        for _ in range(tracks):
            shot, n = self.read_u32(2)
            track = self.array(VIEW, n)
            if not np.isfinite(track.view('<f4')).all():
                raise ValueError(f'Invalid camera in take {shot}')
            self.tracks[shot] = track
        self.start = self.file.tell()

    def read_u32(self, n):
        return struct.unpack(f'<{n}I', self.file.read(n*4))

    def array(self, dtype, *dims):
        num = int(np.prod(dims))
        current = self.file.tell()
        values = np.frombuffer(self.file, dtype=dtype, offset=current, count=num)
        self.file.seek(current + values.nbytes)
        return values.reshape(dims)

    def __iter__(self):
        self.file.seek(self.start)
        while True:
            length, = self.read_u32(1)
            if not length:
                if self.file.tell() != len(self.file):
                    raise ValueError('Trailing data')
                break
            name = self.file.read(length).decode('utf8')
            v, t, moving, base, copies = self.read_u32(5)
            p = self.array('<f4', v, 3)
            q = self.array('<f4', v, 3) if moving else None
            attr = self.array('<f4', v, 7)
            f = self.array('<i4', t, 3) - base
            mat = self.array(MATERIAL, t)
            basis = self.array('<f4', copies, 4, 3)
            tint = self.array('<f4', copies, 3)
            ambient = self.array('<f4', copies)
            if f.min() < 0 or f.max() >= v or mat['kind'].min()<0 or mat['kind'].max()>=len(KINDS):
                raise ValueError(f'Out-of-range index in {name}')
            for a in (p,q,attr,mat['rgb'],mat['params'],basis,tint,ambient):
                if a is not None and not np.isfinite(a).all():
                    raise ValueError(f'Non-finite data in {name}')
            yield Module(name,p,q,attr,f,mat,basis,tint,ambient)

if __name__ == '__main__':
    import sys
    source = Scene(sys.argv[1])
    print(f'{len(source.tracks)} lens tracks. Active {source.shot} +{source.frame}.')
    counts = np.zeros(4,np.int64)
    for obj in source:
        kinds = ' '.join(KINDS[i] for i in np.unique(obj.mat['kind']))
        print(f'{len(obj.p):7} v {len(obj.faces):7} t {len(obj.basis):5} copies {obj.name}   {kinds}')
        counts += [len(obj.p),len(obj.faces),len(obj.basis),len(obj.faces)*max(1,len(obj.basis))]
    print('Vertices, unique faces, instances, expanded faces', counts)
