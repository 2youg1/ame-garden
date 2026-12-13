#!/usr/bin/env python3
"""Read chief-ray material probes from dailies, without touching rendered frames.

Usage: python tools/loupe.py A/lens-1.scope [B/lens-1.scope] --html check.html
All results compare the same view before lens blur. The metrics describe
the visible pixels under this lighting, not a gloss grade of the wood.
"""
import argparse
import base64
import io
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image


def load(name):
    with Path(name).open("rb") as f:
        tag, w, h, shot, frame = f.readline(256).split()
        w, h = int(w), int(h)
        if tag not in (b"AMELOUPE1",b"AMELOUPE2") or w % 16 or not 64 <= w <= 4096 or h != w * 9 // 16:
            raise ValueError(f"Bad camera format in {name}")
        lens = [float(t) for t in f.readline(512).split()]
        if len(lens) != 10 or not all(map(math.isfinite, lens)):
            raise ValueError("Expected a physical lens with 10 parameters")
        data = np.fromfile(f, "<f4", count=w*h*20).reshape(h,w,20)
        if f.read(1) or not np.isfinite(data).all():
            raise ValueError("File contains extra bytes or non-finite samples")
    kind = data[...,12]
    seat = kind == 1
    if not seat.any() and not ((kind==3)|(kind==4)).any():
        raise ValueError("No upward-facing seat or droplet samples")
    if not np.allclose(data[seat,:3], data[seat,3:6]+data[seat,6:9], atol=.000005):
        raise ValueError("Unbalanced light contributions")
    drops=(kind==3)|(kind==4)
    if tag==b"AMELOUPE2" and int(shot)==18 and drops.any():
        if not np.allclose(data[drops,:3],data[drops,3:6]+data[drops,6:9],atol=5.e-6):
            raise ValueError("Droplet transmission and reflection do not sum to exit radiance")
    if (data[seat,15:19] < 0).any() or (data[seat,15:19] > 1.001).any():
        raise ValueError("Invalid finish, film or rake")
    return dict(width=w,height=h,shot=int(shot),frame=int(frame),lens=lens),data


def luma(rgb):
    return .2126*rgb[...,0]+.7152*rgb[...,1]+.0722*rgb[...,2]


def components(mask):
    """Return 4-connected areas in pixels. Merge runs, no OpenCV dependency."""
    parent=[]
    sizes=[]
    def root(i):
        while i!=parent[i]:
            parent[i]=parent[parent[i]]
            i=parent[i]
        return i
    last=[]
    for row in mask:
        flips=np.flatnonzero(np.diff(np.r_[False,row,False])).tolist()
        runs=[]
        j=0
        for l,r in zip(flips[::2],flips[1::2]):
            n=len(sizes)
            sizes.append(r-l)
            parent.append(n)
            runs.append((l,r,n))
            while j<len(last) and last[j][1]<=l:
                j+=1
            k=j
            while k<len(last) and last[k][0]<r:
                a=root(last[k][2])
                if a!=n:
                    parent[a]=n
                    sizes[n]+=sizes[a]
                k+=1
        last=runs
    return sorted((s for i,s in enumerate(sizes) if parent[i]==i),reverse=True)


def evaluate(a):
    seat=a[...,12]==1
    cap=a[...,12]==3
    body,gloss=luma(a[...,3:6]),luma(a[...,6:9])
    g=gloss/np.maximum(body+gloss,1e-7)
    dominant=seat & (g>.5)
    islands=components(dominant)
    drops=components(cap)
    percent=lambda count:round(float(100*count/seat.sum()),3) if seat.any() else None
    # A visible water island can contain multiple touching or occluded
    # caps. Do not interpret this as the model's radius distribution.
    def quant(x):
        return [round(float(v),4) for v in np.percentile(x,[10,50,90])] if len(x) else []
    out=dict(seat_pixels=int(seat.sum()),
             gloss_dominant_pct=percent(dominant.sum()),
             largest_gloss_island_pct=percent(islands[0] if islands else 0),
             fraction=quant(g[seat]),diffuse=quant(body[seat]),specular=quant(gloss[seat]),
             roughness=quant(a[seat,15]),film=quant(a[seat,16]),
             across_slope_deg=quant(np.degrees(np.arctan(abs(a[seat,13])))),
             along_slope_deg=quant(np.degrees(np.arctan(abs(a[seat,14])))),
             visible_water_pixels=int(cap.sum()),
             water_islands=len(drops),water_islands_4px=sum(x>=4 for x in drops),
             water_area_px=quant(drops),
             water_area_px_resolved=quant([x for x in drops if x>=4]),
             water_luma=quant(luma(a[...,:3])[cap]))
    dew=a[...,12]==4
    active=(cap|dew)&(body+gloss>1e-7)
    if active.any():
        out["water_paths"]={}
        for name,mask in (("wood",cap),("flower",dew)):
            data=mask&active
            lum=body[data]+gloss[data]
            out["water_paths"][name]=dict(
                pixels=int(data.sum()),diameter_mm=quant(a[data,19]),
                reflected=quant(gloss[data]),transmitted=quant(body[data]),
                fraction=quant(g[data]),
                p99_exit=round(float(np.quantile(lum,.99)),4) if data.any() else None)
    return out,g


def rgb(x):
    c=np.maximum(0,x)
    if c.ndim==2:
        c=np.repeat(c[...,None],3,axis=-1)
    # Common, static scene-referred display transform. No per-pass auto levels.
    return np.power(c/(c+.65),1/2.2)


def passes(a,g):
    kind=a[...,12]
    seat=kind==1
    cap=(kind==3)|(kind==4)
    dark=np.array([.058,.082,.102],np.float32)
    def put(x,m=seat):
        c=np.where(m[...,None],x,dark)
        return Image.fromarray(np.rint(255*c.clip(0,1)).astype('uint8'))
    yield 'front', put(rgb(a[...,:3]),kind>0)
    yield 'body', put(rgb(a[...,3:6]))
    yield 'shine', put(rgb(a[...,6:9]))
    knots=[0,.15,.33,.5,.67,.86,1]
    palette=[[17,32,48],[31,78,112],[68,155,165],[246,219,146],[239,133,66],[213,61,42],[119,21,57]]
    ramp=np.stack([np.interp(g,knots,v) for v in zip(*palette)],axis=2)/255.
    yield 'fraction', put(ramp)
    yield 'pigment', put(rgb(a[...,9:12]))
    yield 'rough', put(np.repeat(a[...,15,None],3,axis=-1))
    yield 'film', put(np.repeat(a[...,16,None],3,axis=-1))
    yield 'slope', put(np.stack([.5+3*a[...,13],.5+3*a[...,14],.5-a[...,13]-a[...,14]],axis=2))
    yield 'left', put(rgb(4*a[...,17]))
    yield 'right', put(rgb(4*a[...,18]))
    # Expand smooth stretches of specular dominance. Variation at <1 px
    # is not a surface-quality measure; always inspect motion separately.
    yield 'water', put(np.where(cap[...,None],rgb(a[...,:3]),.28*rgb(a[...,:3])),(kind>0))
    yield 'scale', put(np.stack([np.clip(a[...,19]/2.,0,1),1.-abs(a[...,19]-.95)/1.15,
                                1.-a[...,19]/1.7],axis=-1),cap&(a[...,19]>0))
    if a[cap,3:9].any():
        yield 'returning',put(rgb(a[...,6:9]*4),cap)
        yield 'through',put(rgb(a[...,3:6]),cap)
        yield 'fresnel',put(ramp,cap)


def encoded(image):
    f=io.BytesIO()
    image.save(f,'PNG',compress_level=2)
    return 'data:image/png;base64,'+base64.b64encode(f.getvalue()).decode('ascii')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('files',nargs='+',type=Path)
    p.add_argument('--html',type=Path)
    p.add_argument('--json',type=Path)
    p.add_argument('--pin',nargs=2,type=int,metavar=('X','Y'),
                   help='Initial inspection point in source pixels, measured from upper left')
    p.add_argument('--plates',type=Path,help='Folder for unlabelled full resolution inspection passes')
    args=p.parse_args()
    if len(args.files)>3:p.error('Supply one camera from up to three matched takes')
    samples=[]
    shared=None
    images=[]
    for name,letter in zip(args.files,'ABC'):
        info,a=load(name)
        if shared is not None and info!=shared:
            p.error('Incompatible shot, frame or lens. Re-expose at exactly the same camera.')
        shared=info
        report,g=evaluate(a)
        print(letter,json.dumps(report))
        samples.append(report)
        if args.plates:args.plates.mkdir(parents=True,exist_ok=True)
        pack={}
        if args.plates or args.html:
            for label,image in passes(a,g):
                if args.plates:image.save(args.plates/f'{letter}-{label}.png')
                if args.html:pack[label]=encoded(image)
        images.append(pack)
    data=dict(camera=shared,metrics=samples)
    if args.pin is not None:
        if not all(0<=v<bound for v,bound in zip(args.pin,(shared['width'],shared['height']))):
            p.error('Pin must be inside the camera frame')
        data["pin"]=args.pin
    if not all(m["seat_pixels"] for m in samples):
        for image in images:
            for name in ('body','shine','fraction','pigment','rough','film','slope','left','right'):
                image.pop(name,None)
    if args.json:args.json.write_text(json.dumps(data,indent=2)+'\n',encoding='utf8')
    if args.html:
        data['images']=images
        template=Path(__file__).with_suffix('.html').read_text(encoding='utf8')
        args.html.write_text(template.replace('/*CAMERA*/null',json.dumps(data,separators=(',',':'))),encoding='utf8')


if __name__=='__main__':
    main()
