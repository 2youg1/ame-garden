#!/usr/bin/env python3
"""Embed selected simulated crown surfaces and marker samples in a portable WebGL2 study."""
from pathlib import Path
import argparse
import gzip
import base64
import json
import numpy as np
from water_support import read_cloud

ROOT=Path(__file__).resolve().parents[1]
VIEW=ROOT/'viewer'

def split_bytes(x):
    a=np.ascontiguousarray(x)
    return a.view('u1').reshape(-1,a.itemsize).T.copy().tobytes()

def positions(p):
    # Local lengths and differences. The two byte planes compress into
    # long runs wherever the tetrahedral front walks along a grid edge.
    q=np.rint(p[:,:3]*1000.)
    if np.max(np.abs(q))>32767:raise ValueError('Expected local millimetre coordinates')
    a=q.astype('<i2')
    a[1:]=np.diff(a,axis=0)
    return split_bytes(a.T)

def normals(n):
    # Octahedral map. This only affects the inspection shader.
    m=n/(np.maximum(np.abs(n).sum(axis=1),1.e-7)[:,None])
    q=m[:,:2].copy()
    far=m[:,2]<0
    q[far]=(1-np.abs(q[far][:,::-1]))*np.where(q[far]<0,-1.,1.)
    return np.rint(np.clip(q,-1.,1.)*127).astype('i1').T.copy().tobytes()

def mesh(surface,index,low):
    t,h,p,faces=read_cloud(surface/f'surface-{index:04}.ply',True)
    faces=faces[np.max(p[faces,1],axis=1)>=low]
    if not len(faces):raise ValueError(f'No surface above the cut at {index}')
    mask=np.zeros(len(p),bool)
    mask[faces]=True
    faces=(np.cumsum(mask,dtype='i4')[faces]-1).reshape(-1)
    p=p[mask]
    d=np.diff(faces,prepend=0).astype('<i4')
    if np.max(np.abs(d))<=32767:d=d.astype('<i2')
    data=positions(p)+normals(p[:,3:])+split_bytes(d)
    return t,h,p,faces.size//3,d.itemsize,data

def sample(surface,markers,index,low):
    t,h,p,f,size,data=mesh(surface,index,low)
    tm,hm,m,_=read_cloud(markers/f'raised-{index:04}.ply',False)
    if (t,h)!=(tm,hm):raise ValueError('Particle and mesh clocks disagree')
    m=m[m[:,1]>=low]
    if not len(m):raise ValueError('No particles in this cut')
    # Keep every original particle above the cut with its exact ordering.
    v=np.linalg.norm(m[:,3:],axis=-1)
    vel=np.rint(np.clip(v*40,0,255)).astype('u1')
    data+=positions(m)+vel.tobytes()
    bounds=np.stack((p[:,:3].min(axis=0),p[:,:3].max(axis=0)))
    comp=gzip.compress(data,compresslevel=5,mtime=0)
    print(f'{index:04d}  {t:7.4f} ms   {f:8d} faces    {len(m):7d} markers    {len(comp)/1e6:.2f} MB',flush=True)
    return dict(time=t,h=h,index=index,verts=len(p),tris=f,count=len(m),indexSize=size,box=bounds.tolist(),
        maxSpeed=float(v.max()),payload=base64.b64encode(comp).decode('ascii'))

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('surface',type=Path)
    cli.add_argument('markers',type=Path)
    cli.add_argument('output',type=Path)
    cli.add_argument('indices',type=int,nargs='+')
    cli.add_argument('--cut',type=float,default=.71,help='Lowest marker above the undisturbed surface, in mm')
    cli.add_argument('--selected',type=int,help='First sample to inspect')
    cli.add_argument('--sky',type=Path,help='Optional raw equirectangular RGBE environment')
    args=cli.parse_args()
    if args.cut<.01 or args.cut>12. or min(args.indices)<0 or max(args.indices)>3999:
        cli.error('Invalid coverage or sample range')
    ids=sorted(set(args.indices))
    if args.selected is not None and args.selected not in ids:cli.error('Choose one of the embedded samples')
    frames=[sample(args.surface,args.markers,i,args.cut) for i in ids]
    if any(b['time']<=a['time'] or a['h']!=b['h'] for a,b in zip(frames,frames[1:])):
        raise ValueError('Frames must share one increasing timeline and a single pitch')
    start=ids.index(args.selected) if args.selected is not None else len(ids)//2
    atlas=dict(frames=frames,cut=args.cut,start=start)
    if args.sky:
        sky=args.sky.read_bytes()
        if len(sky)!=1024*512*4:raise ValueError('Expected 1024 by 512 pixels')
        atlas['sky']=base64.b64encode(gzip.compress(sky,mtime=0)).decode('ascii')
    page=(VIEW/'crown.html').read_text('utf8')
    for key,value in (('STYLE',(VIEW/'crown.css').read_text('utf8')),
                      ('SCRIPT',(VIEW/'crown.js').read_text('utf8')),
                      ('DATA',json.dumps(atlas,separators=(',',':')))):
        page=page.replace(f'@@{key}@@',value)
    args.output.parent.mkdir(exist_ok=True,parents=True)
    args.output.write_text(page,'utf8')
    print(f'{args.output.stat().st_size/1e6:.1f} MB total')

if __name__=='__main__': main()
