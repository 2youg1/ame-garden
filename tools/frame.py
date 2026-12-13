#!/usr/bin/env python3
"""Expose a single frame or a contact sheet. All frame numbers start at zero."""
from argparse import ArgumentParser
from pathlib import Path
import os
import subprocess
import tempfile
from timeline import ROOT, CUTS, FPS, TAKES


def encode(args,mode,output):
    h=args.width*9//16
    dims=f'{args.width}x{h}'
    cmd=['ffmpeg','-nostdin','-hide_banner','-loglevel','error','-f','rawvideo','-s',dims,
         '-pix_fmt',mode,'-framerate',str(FPS),'-i','pipe:0','-frames:v','1','-map_metadata','-1']
    if args.grid:
        cols,rows=args.grid
        cmd+=['-vf',f'tile={cols}x{rows}:padding=2:color=0x07151d']
    if mode in ('grayf32le','gbrpf32le'):
        cmd+=['-c:v','exr','-compression','zip16','-format','float']
    else:
        cmd+=['-c:v','png','-compression_level','6']
    cmd+=['-update','1','-y',str(output)]
    return cmd


def render(args):
    engine=args.engine.resolve()
    if not engine.is_file():
        raise FileNotFoundError(f'Build the renderer first. Missing {engine.name}')
    output=args.output
    if output is None:
        ext='exr' if args.range else 'png'
        output=ROOT/'renders'/f'{args.shot:02d}_{args.frame:04d}.{ext}'
    suffix=output.suffix.lower()
    if suffix not in ('.png','.exr') or (args.range and suffix!='.exr'):
        raise ValueError('Choose .png for the grade or .exr for the linear and range passes')
    if suffix=='.exr' and args.grid:
        raise ValueError('A contact sheet requires PNG output')
    color='grayf32le' if args.range else 'gbrpf32le' if suffix=='.exr' else 'rgb24' if args.quick else 'rgb48le'
    env={**os.environ,'GARDEN_PIXELS':color}
    if args.plate: env['GARDEN_PASS']=args.plate
    if args.exposure is not None: env['EXPOSURE']=str(args.exposure)
    if args.no_grain:
        env['GARDEN_GRAIN']='0'
    if args.camera:
        env['CAMERAS']=str(args.camera.resolve(strict=True))
    if args.threads:
        env['GARDEN_THREADS']=str(args.threads)
    stop=CUTS[args.shot+1]-CUTS[args.shot]
    total=args.grid[0]*args.grid[1] if args.grid else 1
    if not 0<=args.frame<stop or args.frame+args.stride*(total-1)>=stop:
        raise ValueError(f'Local frames for this shot run from 0 to {stop-1}')
    cmd=[str(engine)]+[str(i) for i in (args.shot,args.frame,total,args.width,args.samples,args.quality,args.stride)]
    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as scratch:
        staged=Path(scratch)/('frame'+suffix)
        with subprocess.Popen(cmd,stdout=subprocess.PIPE,cwd=ROOT,env=env) as proc:
            try:
                subprocess.run(encode(args,color,staged),stdin=proc.stdout,check=True)
                proc.stdout.close()
                if proc.wait():
                    raise RuntimeError('Incomplete frame')
            except BaseException:
                if proc.poll() is None:
                    proc.terminate()
                raise
        if not staged.exists() or staged.stat().st_size<64:
            raise ValueError('Image encoder produced no output')
        staged.replace(output)
    print(f'Wrote {output}')


if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('shot',type=int,choices=range(TAKES))
    parser.add_argument('frame',type=int)
    parser.add_argument('-w','--width',type=int,default=1280)
    parser.add_argument('-n','--samples',type=int,default=8)
    parser.add_argument('-q','--quality',type=int,choices=range(4),default=1)
    parser.add_argument('-o','--output',type=Path)
    parser.add_argument('--engine',type=Path,default=ROOT/('garden-steady' if (ROOT/'garden-steady').is_file() else 'garden'))
    parser.add_argument('--threads',type=int,default=0)
    parser.add_argument('--camera',type=Path,help='Read one custom view per line')
    parser.add_argument('--grid',nargs=2,metavar=('COLS','ROWS'),type=int)
    parser.add_argument('--stride',type=int,default=1,help='Gap in frames for a grid')
    parser.add_argument('--plate',choices=['film','plate','still','rain','slope','reflection','transmission','sun'],help='Linear-light inspection modes, also available as a neutral sRGB preview in PNG')
    parser.add_argument('--exposure',type=float,help='Fixed linear exposure multiplier for comparisons')
    parser.add_argument('--range',action='store_true',help='Write a single-channel distance EXR')
    parser.add_argument('--quick',action='store_true',help='Use 8-bit PNG output')
    parser.add_argument('--no-grain',action='store_true')
    a=parser.parse_args()
    if not 64<=a.width<=8192 or a.width%16 or not 1<=a.samples<=512:
        parser.error('Width 64 to 8192 in multiples of 16. Samples 1 to 512.')
    if a.stride<1 or not 0<=a.threads<=128 or (a.grid and min(a.grid)<1):
        parser.error('Invalid stride, threads or sheet size')
    render(a)
