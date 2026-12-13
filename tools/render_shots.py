#!/usr/bin/env python3
"""Produce 24 fps, 10-bit 4:4:4 intermediates. Reuse verified, identical blocks after a restart."""
from argparse import ArgumentParser
from contextlib import contextmanager, ExitStack
from hashlib import sha256
import fcntl
import json
import os
from pathlib import Path
import subprocess as sp
import tempfile
import time

from timeline import CUTS, FPS, ROOT, TAKES, probe


def digest(path):
    result = sha256()
    with path.open("rb") as f:
        for data in iter(lambda: f.read(2**20), b""):
            result.update(data)
    return result.hexdigest()


def paired(a,take):
    return getattr(a,'hdr_maple',False) and take==0

def archival(a,take):
    return getattr(a,'lossless',False) or paired(a,take)


def cache_key(a, take):
    # A binary or any different input pixel is grounds to start a new block cache.
    settings = ["GARDEN_FIXED_STAND","GARDEN_LINEAR_WIND","GARDEN_DRY_CROWN","GARDEN_NARROW_MAPLE","GARDEN_SEGMENT_RAIN","GARDEN_STATIC_SKYLIGHT","GARDEN_MAPLE_GATE","GARDEN_IRIS_US","GARDEN_MESH_ADJACENCY","GARDEN_NO_EDGE_SAMPLES", "GARDEN_GRAIN", "GARDEN_SHUTTER", "LENS_RAYS", "FLAT_WATER", "FULL", "TEMPORAL", "IRIS", "FOCUS", "SUN", "POWER",
                "SHAFT", "MIST_BEAMS", "EXPOSURE", "PRECIP", "FILL", "RF", "RINGS", "BUILD",
                "GARDEN_PASS", "GARDEN_BOUNCE", "GARDEN_CHEAP_RAIN", "GARDEN_COUPLING",
                "GARDEN_FROZEN_DROPS", "GARDEN_NO_BEAM", "GARDEN_PINHOLE_BEADS",
                "GARDEN_RIGID_FILM", "GARDEN_SCRIM", "GARDEN_SIMPLE_BEADS",
                "GARDEN_SIMPLE_RAIN", "GARDEN_SIMPLE_RINGS", "GARDEN_SMOOTH_PIN",
                "GARDEN_SOFTBOX", "GARDEN_SPLIT_CROWN", "GARDEN_ANALYTIC_LEAF",
                "GARDEN_SIMPLE_MAPLE", "GARDEN_LEGACY_CORE", "GARDEN_SIMPLE_CUTICLE", "GARDEN_OPEN_GLADE",
                "GARDEN_ROUND_TIP","GARDEN_FLAT_PUPIL","GARDEN_POINT_EDGES","GARDEN_SIMPLE_PUDDLE", "GARDEN_FLAT_REFLECTIONS","GARDEN_SINGLE_IMPACT","GARDEN_NO_RUNOFF","GARDEN_KEEP_NORMALS","GARDEN_STILL_EDGE","GARDEN_SIMPLE_CROSSING","GARDEN_NO_RIVULETS","GARDEN_LENS_ADAPTIVE","GARDEN_CLEAR_CHANNEL","GARDEN_NO_WAKE","GARDEN_UNIFORM_KOI","GARDEN_POLARISER"]
    weather = ("GARDEN_WEATHER","GARDEN_DAY","GARDEN_HOUR","GARDEN_WEATHER_TIME",
               "GARDEN_SKY_GRID","GARDEN_SKY_SEED")
    settings.extend(name for name in ("GARDEN_CLOUD_EAST","GARDEN_CLOUD_SOUTH",
                    "GARDEN_SIMPLE_VEIL","GARDEN_BARE_SNOW") if name in os.environ)
    if take==20:
        settings.append("GARDEN_CRANE_CLOUD")
    if take in {6,7,18,22} or any(key in os.environ for key in weather):
        settings.extend(weather)
        settings.extend(("GARDEN_SURFACE","GARDEN_OPEN_FLOOR","GARDEN_RAIN_SWATCHES"))
        # The neutral proof mode has no effect unless enabled. Preserve
        # the identity of already captured production negatives.
        if "GARDEN_NEUTRAL" in os.environ:
            settings.append("GARDEN_NEUTRAL")
    params = dict(version=3, geometry=[a.width,a.samples,a.quality], fps=FPS, cuts=CUTS,
                  controls={key:os.getenv(key) for key in settings}, renderer=digest(a.engine),
                  assets={name:digest(ROOT/'assets'/name) for name in
                          ['textures.bin','stones.bin','site.bin','crown.dat','shore.dat']})
    if take==22 or ((take in {6,7,18} or "GARDEN_WEATHER" in os.environ) and os.getenv("GARDEN_WEATHER")!="legacy"):
        params["assets"]["sugi.bin"]=digest(ROOT/"assets"/"sugi.bin")
        if take==18:
            # Ray paths through the pendant lens read the microscopic
            # fibre relief on the seat, even at the start of the take.
            params["assets"]["flitch.bin"]=digest(ROOT/"assets"/"flitch.bin")
    if archival(a,take):
        params['sdr']='x264-10bit-qp0'
    if paired(a,take):
        params['hdr']='maple-pq-444-lossless-2'
    for shot_id, key, name, bypass in (
        (3, 'GARDEN_PUDDLE_CACHE', 'puddle.bin', 'GARDEN_SIMPLE_PUDDLE'),
        (3, 'GARDEN_POOL_CACHE', 'maple.bin', 'GARDEN_SIMPLE_PUDDLE'),
        (2, 'GARDEN_POOL_CACHE', 'maple.bin', 'GARDEN_SIMPLE_MAPLE'),
        (14, 'GARDEN_SPILL_CACHE', 'spill.bin', 'GARDEN_SIMPLE_CROSSING'),
        (13, 'GARDEN_WET_CACHE', 'rivulet.bin', 'GARDEN_ANALYTIC_LEAF'),
    ):
        if take == 3 and key == "GARDEN_POOL_CACHE" and (
            "GARDEN_SINGLE_IMPACT" in os.environ or "GARDEN_NO_RUNOFF" in os.environ
        ):
            continue
        if take==shot_id and bypass not in os.environ:
            path = ROOT / os.environ.get(key, f'assets/{name}')
            if not path.is_file():
                recipe = {'maple.bin':'pool-cache','puddle.bin':'puddle-cache','rivulet.bin':'wet-cache','spill.bin':'spill-cache'}[name]
                raise SystemExit(f'Missing cache for shot {take:02d}. Run make {recipe}.')
            params['assets'][name] = digest(path)
    if take==0 and os.getenv("GARDEN_CANOPY_TRANSFER"):
        params["assets"]["canopy.transfer"]=digest(ROOT / os.environ["GARDEN_CANOPY_TRANSFER"])
    if take==3 and "GARDEN_SIMPLE_PUDDLE" not in os.environ and os.environ.get("GARDEN_CROWN_MARKERS"):
        marker_dir=ROOT / os.environ["GARDEN_CROWN_MARKERS"]
        files=sorted(marker_dir.glob("raised-*.ply"))
        if not files:
            raise SystemExit("No marker samples in GARDEN_CROWN_MARKERS")
        params["raised"]={p.name:digest(p) for p in files}
    if take == 5:
        prefix = os.environ.get("GARDEN_PETAL_CACHE", "assets/petal")
        for k in (0, 1):
            for ext in (".bin", ".bin.modes"):
                data = ROOT / f"{prefix}{k}{ext}"
                if not data.is_file():
                    raise SystemExit("Missing iris simulation. Run make petal-cache.")
                params["assets"][f"petal{k}{ext}"] = digest(data)
    return sha256(json.dumps(params,sort_keys=True).encode()).hexdigest()[:20]


def verify(path,count,width,pq=False):
    streams=probe(path,decode=True)['streams']
    if len(streams)!=1:
        raise ValueError(f'Unexpected stream layout in {path.name}')
    stream=streams[0]
    fields=dict(codec_type='video', codec_name='h264', width=width, height=width*9//16,
                avg_frame_rate=f'{FPS}/1',pix_fmt='yuv444p10le',color_space='bt709',
                color_range='tv', color_primaries='bt709',color_transfer='bt709',nb_read_frames=str(count))
    if pq:
        fields.update(codec_name="hevc",color_space="bt2020nc",color_primaries="bt2020",color_transfer="smpte2084")
    for key,expected in fields.items():
        if stream.get(key)!=expected:
            raise ValueError(f'{path.name} expected {key}={expected}, got {stream.get(key)}')


@contextmanager
def renderer(a,take,start,frames,log):
    cmd=[str(a.engine)]+list(map(str,[take,start,frames,a.width,a.samples,a.quality]))
    env={**os.environ,'GARDEN_PIXELS':'pair48le' if paired(a,take) else 'rgb48le','GARDEN_THREADS':str(a.threads)}
    with log.open('a' if start else 'w') as out,sp.Popen(cmd,cwd=ROOT,env=env,stdout=sp.PIPE,stderr=out) as proc:
        try:
            yield proc.stdout
            if proc.stdout.read(1):
                raise RuntimeError('Unexpected extra data from renderer')
            if proc.wait():
                raise RuntimeError(f'Renderer failed, see {log}')
        except BaseException:
            if proc.poll() is None:
                proc.terminate()
            raise


def encoder(path,width,pq,lossless=False):
    size=f'{width}x{width*9//16}'
    cmd=['ffmpeg','-nostdin','-v','error','-y','-f','rawvideo','-s',size,
         '-pix_fmt','rgb48le','-framerate',str(FPS),'-i','pipe:0','-an','-filter_threads','2']
    if pq:
        # The source has already gone through the ST 2084 curve.
        # zscale changes the matrix and range only. Keep the small
        # saturated water and foliage glints at full chroma resolution.
        xform=('format=gbrp16le,zscale=matrixin=gbr:matrix=2020_ncl:primariesin=2020:primaries=2020'
               ':transferin=smpte2084:transfer=smpte2084:rangein=full:range=limited'
               ':dither=error_diffusion,format=yuv444p10le')
        cmd+=['-vf',xform,'-color_range','tv','-colorspace','bt2020nc',
            '-color_primaries','bt2020','-color_trc','smpte2084','-c:v','libx265',
            '-x265-params','pools=none:frame-threads=2:log-level=error:repeat-headers=1:lossless=1',
            '-preset','veryfast']
    else:
        xform='scale=in_range=pc:out_range=tv:out_color_matrix=bt709:flags=accurate_rnd+full_chroma_int,format=yuv444p10le,setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709'
        cmd+=['-vf',xform,'-color_range','tv','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709',
             '-c:v','libx264','-threads','3','-preset','veryfast']
        # In 10-bit x264 CRF 0 still quantizes the signal. QP 0 keeps
        # the 10-bit Y'CbCr samples identical across fixed GOP cuts.
        cmd+=['-qp','0'] if lossless else ['-crf','10']
    return cmd+['-g',str(FPS),str(path)]

def encode(source,block,path,width,pq_path=None,lossless=False):
    outputs=[path] if pq_path is None else [path,pq_path]
    with ExitStack() as stack:
        pipes=[stack.enter_context(sp.Popen(encoder(name,width,bool(i),lossless or pq_path is not None),stdin=sp.PIPE)) for i,name in enumerate(outputs)]
        try:
            for _ in range(block):
                for proc in pipes:
                    remaining=width*(width*9//16)*6
                    while remaining:
                        data=source.read(min(4<<20,remaining))
                        if not data:
                            raise RuntimeError('Incomplete frame from renderer. See the shot log.')
                        proc.stdin.write(data)
                        remaining-=len(data)
            for proc in pipes:
                proc.stdin.close()
            for proc in pipes:
                if proc.wait():
                    raise RuntimeError('Encoding failed')
        except BaseException:
            for proc in pipes:
                if proc.poll() is None:
                    proc.terminate()
            raise
    for i,name in enumerate(outputs):
        verify(name,block,width,bool(i))

def resume_point(parts,width,pq=False):
    completed=0
    for offset,count,path in parts:
        stamp=path.with_suffix('.sha256')
        if not (path.is_file() and stamp.is_file() and stamp.read_text().strip()==digest(path)):
            break
        verify(path,count,width,pq)
        completed=offset+count
    return completed


def shot(a,take,tag):
    name=f'{take:02d}'
    total=CUTS[take+1]-CUTS[take]
    width=a.width
    cache=a.output/'.blocks'/tag/name
    cache.mkdir(parents=True,exist_ok=True)
    parts=[(i,min(FPS,total-i),cache/f'frame{i:05d}.mkv') for i in range(0,total,FPS)]
    tracks=[(name,parts)]
    if paired(a,take):
        aux=[(i,n,p.with_name(p.stem+'-pq.mkv')) for i,n,p in parts]
        tracks.append((name+'-pq',aux))
    start=min(resume_point(track,width,bool(t)) for t,(_,track) in enumerate(tracks))
    print(f'Shot {name} • {start} of {total} frames cached',flush=True)
    if start<total:
        then=time.monotonic()
        with renderer(a,take,start,total-start,a.output/f'{name}.log') as source:
            for index,(offset,count,path) in enumerate(parts):
                if offset<start:
                    continue
                current=cache/'rendering.mkv'
                staging=[current]
                if paired(a,take):
                    staging.append(cache/'rendering-pq.mkv')
                encode(source,count,current,width,staging[1] if len(staging)>1 else None,archival(a,take))
                for piece,(_,track) in zip(staging,tracks):
                    destination=track[index][2]
                    piece.replace(destination)
                    destination.with_suffix('.sha256').write_text(digest(destination)+'\n')
                done=offset+count
                print(f'  {done}/{total}  {(time.monotonic()-then)/(done-start):.2f} seconds/frame',flush=True)
    with tempfile.TemporaryDirectory(dir=a.output) as work:
        deliver=[]
        for t,(label,track) in enumerate(tracks):
            manifest=cache/(label+'.ffconcat')
            manifest.write_text('ffconcat version 1.0\n'+''.join(
                f'file {path.name}\nduration {count/FPS:.9f}\n' for _,count,path in track))
            dest=Path(work)/f'{label}.mkv'
            sp.run(['ffmpeg','-v','error','-nostdin','-f','concat','-safe','1','-i',str(manifest),
                    '-map','0:v:0','-c','copy',str(dest)],check=True)
            verify(dest,total,width,bool(t))
            deliver.append(dest)
        for dest in deliver:
            dest.replace(a.output/dest.name)
            print(f'  Wrote {dest.name}',flush=True)

def main():
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('shots',nargs='*',type=int,help='Zero-based shot numbers')
    parser.add_argument('--all',action='store_true',help='Render the whole edit')
    parser.add_argument('--engine',type=Path,default=ROOT/('garden-steady' if (ROOT/'garden-steady').is_file() else 'garden'))
    parser.add_argument('-o','--output',type=Path,default=ROOT/'renders'/'shots')
    parser.add_argument('-w','--width',type=int,default=1920)
    parser.add_argument('-n','--samples',type=int,default=8)
    parser.add_argument('-q','--quality',type=int,choices=range(4),default=2)
    parser.add_argument('--threads',type=int,default=4)
    parser.add_argument('--lossless',action='store_true',help='Keep all 10-bit YUV samples, including at block boundaries')
    parser.add_argument('--hdr-maple',action='store_true',help='Also write 00-pq.mkv, a 10-bit BT.2020 PQ master of shot 00')
    a=parser.parse_args()
    if a.hdr_maple and not (a.all or 0 in a.shots):
        parser.error('Include shot 0 for --hdr-maple')
    if a.hdr_maple and ('GARDEN_NARROW_MAPLE' in os.environ or os.getenv('GARDEN_PASS','film')!='film'):
        parser.error('Use the wide maple and the film pass for paired output')
    if not 64<=a.width<=8192 or a.width%16 or not 1<=a.samples<=512 or not 1<=a.threads<=128:
        parser.error('Width 64 to 8192 in multiples of 16. Samples 1 to 512. Threads 1 to 128.')
    if bool(a.shots)==a.all or any(i not in range(TAKES) for i in a.shots):
        parser.error(f'Specify shot numbers from 0 to {TAKES-1} or --all')
    if any(v in os.environ for v in ['TEST','CAMERAS','VIEWS']):
        parser.error('Use frame.py to test a custom camera')
    a.engine=a.engine.resolve(strict=True)
    a.output.mkdir(parents=True,exist_ok=True)
    for i in (range(TAKES) if a.all else dict.fromkeys(a.shots)):
        tag=cache_key(a,i)
        print(f'Render ID {tag}',flush=True)
        with (a.output/f'.{i:02d}.lock').open('a') as lock:
            try:
                fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            except BlockingIOError:
                raise SystemExit(f'Shot {i} is already rendering to this folder')
            shot(a,i,tag)


if __name__=='__main__':
    main()
