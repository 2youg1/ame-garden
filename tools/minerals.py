#!/usr/bin/env python3
"""Read zero-exposure-invariant mineral probes from the dailies camera.
Supply GARDEN_MINERAL=<directory> GARDEN_MINERAL_FRAMES=0,4,10 when exposing
views with tools/dailies.cpp. Each record describes one chief ray and
its production material. Use --html to make a portable comparison.
"""
from pathlib import Path
import argparse, base64, json, zlib
import numpy as np

fields="kind height up footprint pores water well head fringe film rough covered access albedo body specular".split()

def load(path):
    with Path(path).open('rb') as f:
        tag,width,height,shot,frame=f.readline(256).split()
        w,h=int(width),int(height)
        if tag!=b"AMEROCK1" or w%16 or not 64<=w<=4096 or h!=w*9//16:
            raise ValueError("Expected a 16:9 AMEROCK1 probe")
        v=np.fromfile(f,"<f4",count=h*w*16).reshape(h,w,16)
        if f.read(1) or not np.isfinite(v).all():
            raise ValueError("Truncated or non-finite record")
    a=dict(zip(fields,np.moveaxis(v,-1,0)))
    if not np.isin(a['kind'],[0,1,2,3,4]).all():
        raise ValueError("Unknown material")
    for name in ['pores','well','head','fringe','film','rough','covered','albedo']:
        if np.min(a[name])<-.0001 or np.max(a[name])>1.0001:
            raise ValueError(f"Bad {name} coverage")
    if np.min(a['water'])<-1.e-6 or a['kind'].max()==0:
        raise ValueError("Invalid water height or empty view")
    a['radiance']=a['body']+a['specular']
    a['fraction']=a['specular']/np.maximum(a['radiance'],1.e-7)
    a['height']*=1000
    a['footprint']*=1000
    return dict(w=w,h=h,frame=int(frame),shot=int(shot)),a

def describe(a):
    slab=a['kind']==1
    masks=dict(paving=slab&(a['up']>.95),riser=slab&(a['up']<.15)&(a['height']<-20),
               grout=a['kind']==2,marker=a['kind']==3,foot=a['kind']==4)
    out={}
    for key,m in masks.items():
        if m.sum()<80:continue
        def pct(q):return round(float(100*q[m].mean()),3)
        def stats(x):return [round(float(k),5) for k in np.percentile(x[m],[10,50,90,99])]
        t=dict(pixels=int(m.sum()),gloss_pct=pct(a['fraction']>.5),wet_pct=pct(a['covered']>.5),
               head_pct=pct(a['head']>.5),sheet_pct=pct(a['film']>.5))
        for name in ['pores','water','head','film','rough','covered','access','albedo','body','specular','fraction']:
            t[name]=stats(a[name])
        out[key]=t
    return out

# Values in the web viewer use non-linear packing only for the display.
# Source numerical comparisons and exports always use the float records.
limits=dict(kind=(0,4),height=(-180,980),up=(-1,1),footprint=(0,3),water=(0,.34),
            access=(0,1.1),radiance=(0,2),body=(0,1),specular=(0,.8))

def pack(info,a,title):
    stack=[]
    for name,x in a.items():
        lo,hi=limits.get(name,(0.,1.))
        v=np.clip((x-lo)/(hi-lo),0,1)
        stack.append(np.rint(v*65535).astype('<u2').tobytes())
    return dict(title=title,meta=info,report=describe(a),
                payload=base64.b64encode(zlib.compress(b''.join(stack),5)).decode('ascii'))

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("probe",nargs="+",type=Path)
    parser.add_argument("--json",type=Path)
    parser.add_argument("--html",type=Path)
    parser.add_argument("--labels",nargs="+")
    args=parser.parse_args()
    if args.labels and len(args.labels)!=len(args.probe):
        parser.error("Supply one label per probe")
    plates=[];notes=[]
    for i,path in enumerate(args.probe):
        info,a=load(path)
        title=args.labels[i] if args.labels else str(i+1)
        stats=describe(a)
        notes.append(dict(label=title,info=info,regions=stats))
        for region,data in stats.items():
            print(title, region, *[f'{key}={value}' for key,value in data.items() if not isinstance(value,list)])
        if args.html:plates.append(pack(info,a,title))
    if args.json:args.json.write_text(json.dumps(notes,indent=2,ensure_ascii=False)+'\n')
    if args.html:
        template=Path(__file__).with_suffix('.html').read_text()
        config=dict(plates=plates,fields=list(a),limits=limits)
        inline=json.dumps(config,ensure_ascii=True,separators=(',',':')).replace('<',r'\u003c')
        args.html.write_text(template.replace('/*RECORDS*/null',inline))
if __name__=='__main__':main()
