#!/usr/bin/env python3
"""Compare dry chip measurements at a matched pitch, independently of colour grading.

Use a six-float, linear *.chip from grain-lab or a set of registered
<stem>_{Diffuse,nor_gl,Rough}_<id>.png crops, in their original texels.
All texture inputs require permission to use and known physical dimensions.
"""
import argparse
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image


def render_chip(path):
    with Path(path).open("rb") as f:
        hdr=f.readline(100).decode().split()
        if len(hdr)!=4 or hdr[0]!="AMEGRAIN1":
            raise ValueError("Not a grain-lab chip")
        w,h=int(hdr[1]),int(hdr[2])
        pitch=float(hdr[3])*1000
        if (w,h)!=(832,576) or not 0.0099<pitch<0.116:
            raise ValueError("Unsupported chip sampling")
        a=np.fromfile(f,dtype="<f4",count=w*h*6).reshape(h,w,6)
        if f.read(1) or not np.isfinite(a).all() or np.min(a[...,:3])<0 or np.max(a[...,5])>1.001:
            raise ValueError("Invalid measurements")
    return a,pitch


def texture_chip(stem,tag):
    def read(kind,mode="RGB"):
        with Image.open(f"{stem}_{kind}_{tag}.png") as img:
            if img.size!=(832,576):
                raise ValueError("Use native 832 x 576 pixel crops")
            return np.asarray(img.convert(mode),dtype=np.float32)/255
    d=read("Diffuse")
    rgb=np.where(d>.04045,((d+.055)/1.055)**2.4,d/12.92)
    n=read("nor_gl")*2-1
    # Image rows point down. GL normal green points up.
    slope=-n[...,:2]*np.array([1,-1],dtype=np.float32)/np.maximum(n[...,2:],.12)
    return np.dstack([rgb,slope,read("Rough","L")])


def q(v):
    return [round(float(x),4) for x in np.quantile(v,[.1,.5,.9])]


def readings(a,pitch):
    rgb=a[...,:3]
    y=rgb @ np.array([.2126,.7152,.0722],dtype=np.float32)
    sl=a[...,3:5].reshape(-1,2)
    eigen,basis=np.linalg.eigh(np.cov(np.clip(sl,-1,1).T))
    principal=basis[:,1]
    rot=math.degrees(math.atan2(principal[1],principal[0]))%180
    tangent=sl@basis
    band={}
    # Directional structure functions in exposure stops. Dark seams
    # have as much weight as bright earlywood. Ignore constant exposure.
    y=np.log2(np.maximum(y,.0005))
    for size in (.125,.25,.5,1,2,4,8):
        line=[]
        for e in (1,0):
            dx,dz=np.rint(basis[:,e]*size/pitch).astype(int)
            i=slice(max(0,-dz),min(len(y),len(y)-dz))
            j=slice(max(0,-dx),min(y.shape[1],y.shape[1]-dx))
            u=slice(i.start+dz,i.stop+dz)
            v=slice(j.start+dx,j.stop+dx)
            line.append(q(abs(y[i,j]-y[u,v]).ravel()))
        band[str(size)]=line
    return {
        "pitch_um":round(pitch*1000,4),
        "field_mm":[round(pitch*d,3) for d in a.shape[:2][::-1]],
        "normal_axis_degrees":round(rot,2),
        "across_degrees":q(abs(np.degrees(np.arctan(tangent[:,1])))),
        "along_degrees":q(abs(np.degrees(np.arctan(tangent[:,0])))),
        "luminance":q(2**y),
        "luminance_stops":q(y),
        "dry_roughness":q(a[...,5]),
        "structure_stops":band,
    }


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("chip",type=Path)
    p.add_argument("--reference",type=Path)
    p.add_argument("--pitch",type=float,help="Reference pixel pitch in micrometres")
    p.add_argument("--samples",default="abcd",help="Reference crop labels")
    p.add_argument("--json",type=Path)
    args=p.parse_args()
    a,pitch=render_chip(args.chip)
    report={"render":readings(a,pitch)}
    if args.reference:
        if args.pitch is None or not math.isclose(pitch,args.pitch/1000,rel_tol=.001):
            p.error("Supply a physical pitch matching the render to 0.1%")
        for t in args.samples:
            report[t]=readings(texture_chip(args.reference,t),args.pitch/1000)
    for k,r in report.items():
        print(k,"slope | deg",r["across_degrees"],r["along_degrees"],
              "Y",r["luminance"],"rough",r["dry_roughness"])
        print(" median change | stops at 0.125, 0.5, 2, 8 mm across and along",
              [tuple(v[1] for v in r["structure_stops"][s]) for s in ("0.125","0.5","2","8")])
    if args.json:
        args.json.write_text(json.dumps(report,indent=2)+"\n")


if __name__=="__main__":
    main()
