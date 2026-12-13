"""Shared frame boundaries and H.264 stream inspection for the garden edit."""
from pathlib import Path
from dataclasses import dataclass
import json
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
FPS = 24
SOURCE = (ROOT / 'src' / 'cuts.h').read_text(encoding='utf8')
TABLE = re.search(r'cuts\s*\[\]\s*=\s*\{([\s\d,]+)\}', SOURCE).group(1)
CUTS = tuple(int(x) for x in re.findall('[0-9]+', TABLE))
if CUTS[0] or min(b-a for a,b in zip(CUTS,CUTS[1:])) < 1:
    raise ValueError('The cut list must start at zero and strictly increase')
TAKES = len(CUTS)-1
INSERTS = {5: tuple(map(int, re.findall(r'\d+', re.search(r'irisCuts\s*\[\]\s*=\s*\{([\s\d,]+)\}', SOURCE).group(1))))}
for take, changes in INSERTS.items():
    if tuple(sorted(set(changes))) != changes or min(changes) <= 0 or max(changes) >= CUTS[take+1]-CUTS[take]:
        raise ValueError('Insert exposures must be increasing, distinct, and inside the take')

def probe(path, decode=False, packets=False):
    cmd=['ffprobe','-v','error']
    if packets:
        cmd+=['-count_packets']
    if decode:
        cmd+=['-count_frames']
    cmd+=['-show_entries','stream=codec_name,codec_type,width,height,pix_fmt,color_space,color_range,color_transfer,color_primaries,avg_frame_rate,nb_frames,nb_read_packets,nb_read_frames,sample_rate,channels,duration:format=duration',
          '-of','json',str(path)]
    return json.loads(subprocess.check_output(cmd))

@dataclass(frozen=True)
class Edit:
    first: int=0
    last: int=TAKES-1

    def __post_init__(self):
        if not 0<=self.first<=self.last<TAKES:
            raise ValueError('Requested take range exceeds the cut list')

    @property
    def frames(self):
        return CUTS[self.last+1]-CUTS[self.first]

    @property
    def start(self):
        return CUTS[self.first]/FPS

    @property
    def duration(self):
        return self.frames/FPS

    @property
    def ids(self):
        return range(self.first,self.last+1)

    def boundaries(self):
        return [CUTS[i]-CUTS[self.first]+offset for i in self.ids for offset in (0, *INSERTS.get(i, ()))]

    def verify(self,folder):
        reference=None
        for i in self.ids:
            path=folder/f'{i:02d}.mkv'
            info=probe(path,packets=True)
            track=info['streams'][0]
            if track.get('codec_type')!='video' or len(info['streams'])!=1:
                raise ValueError(f'Unexpected track layout in {path.name}')
            count=int(track['nb_read_packets'])
            expected=CUTS[i+1]-CUTS[i]
            if count!=expected:
                raise ValueError(f'{path.name} has {count} frames, expected {expected}')
            props=tuple(track[k] for k in ('width','height','pix_fmt','color_space','codec_name','avg_frame_rate'))
            if reference is None:
                reference=props
            if props!=reference or props[-1]!='24/1':
                raise ValueError(f'Inconsistent stream parameters in {path.name}')
        return reference

    def manifest(self):
        lines=['ffconcat version 1.0']
        for i in self.ids:
            length=(CUTS[i+1]-CUTS[i])/FPS
            lines.extend([f'file {i:02d}.mkv',f'duration {length:.9f}'])
        return '\n'.join(lines)+'\n'
