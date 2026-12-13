#!/usr/bin/env python3
"""Bound the marker-to-surface distance on the lifted triangles, in grid cells.

This is a reconstruction diagnostic. A coverage bound cannot certify that
the underlying physical flow is correct, or distinguish two neighbouring
threads bridged at subcell distances. Use with the optional PLY archives.
"""
from __future__ import annotations
import argparse
import csv
from pathlib import Path
import sys

import numpy as np
from scipy.spatial import cKDTree


def read_cloud(path:Path,mesh:bool):
    with path.open('rb') as f:
        header={}
        for k in range(24):
            line=f.readline(180).decode('ascii').rstrip()
            if line=='end_header': break
            if ' ' in line:
                key,_,value=line.rpartition(' ')
                header[key]=value
        else: raise ValueError(f'Not a water PLY file at {path}')
        if header.get('format binary_little_endian')!='1.0' or ('element face' in header)!=mesh:
            raise ValueError(f'Unexpected water data at {path}')
        t,h=float(header['comment time_ms']),float(header['comment grid_mm'])
        size=int(header['element vertex'])
        faces=int(header.get('element face',0))
        if not 0<=t<1500 or not 0<h<=1 or not 0<=size<=18_000_000 or not 0<=faces<=36_000_000:
            raise ValueError('Unexpected dimensions')
        if f.tell()+size*24+faces*13!=path.stat().st_size:
            raise ValueError('Bad length')
        points=np.fromfile(f,'<f4',size*6).reshape(-1,6)
        if not np.isfinite(points).all():raise ValueError('Non-finite data')
        if mesh:
            data=np.fromfile(f,[('n','u1'),('ids','<u4',(3,))],faces)
            if (data['n']!=3).any() or (data['ids']>=size).any():raise ValueError('Bad triangle')
            return t,h,points,data['ids'].astype('i4')
        return t,h,points,None


def split(a):
    i,j,k=a.swapaxes(0,1)
    x=(i+j)*.5
    y=(j+k)*.5
    z=(k+i)*.5
    return np.stack(((i,x,z),(x,j,y),(z,y,k),(x,y,z)),axis=0).transpose(0,2,1,3).reshape(-1,3,3)


def measure(mesh_path:Path,markers_path:Path,minimum:float,precision:float):
    t,h,mesh,faces=read_cloud(mesh_path,True)
    tm,hm,particles,_=read_cloud(markers_path,False)
    if (t,h)!=(tm,hm):raise ValueError('Mismatched simulation samples')
    if not len(particles):raise ValueError('No elevated markers')
    pts=mesh[:,:3].astype('f8')/h
    tree=cKDTree(particles[:,:3].astype('f8')/h)
    faces=faces[np.min(pts[faces,1],axis=1)>=minimum]
    if not len(faces):return None
    triangles=pts[faces]
    centre=triangles.mean(axis=1)
    dist,idx=tree.query(centre)
    a,b,c=triangles.swapaxes(0,1)
    area=np.linalg.norm(np.cross(b-a,c-a),axis=1)*(.5*h*h)
    if not np.isfinite(area).all() or area.sum()<=0:raise ValueError('Invalid area')
    order=np.argsort(dist)
    q99=dist[order[np.searchsorted(np.cumsum(area[order]),.99*area.sum())]]
    # For any one marker, its farthest point on a triangle is a corner.
    # A single covering ball yields a conservative upper bound on distance
    # to the *nearest* marker everywhere inside, independent of shape.
    sample,unused=tree.query(pts[np.unique(faces)])
    low=max(sample.max(),dist.max())
    count=len(triangles)
    hi=0.
    for _ in range(15):
        bound=np.linalg.norm(triangles-tree.data[idx,None,:],axis=-1).max(axis=1)
        follow=bound>low+precision
        hi=max(hi,bound[~follow].max(initial=0.))
        if not follow.any():break
        triangles=split(triangles[follow])
        count+=len(triangles)
        if count>4_000_000: raise ValueError('Increase bound tolerance')
        dist,idx=tree.query(triangles.mean(axis=1))
        low=max(low,dist.max())
    else:raise ValueError('No convergence')
    if not low<=hi+1.e-8<=low+precision+1.e-7:raise ValueError('Inconsistent coverage bounds')
    return (t,h,len(particles),len(faces),area.sum(),q99,low,hi,hi*h)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('surface',type=Path,help='directory made by water-surface')
    parser.add_argument('markers',type=Path,help='directory made by puddle --markers')
    parser.add_argument('indices',nargs='*',type=int)
    parser.add_argument('--minimum',type=float,default=3.,help='minimum height in cells for all three face vertices')
    parser.add_argument('--precision',type=float,default=.019,help='maximum bracket width in cells')
    args=parser.parse_args()
    if not 1<=args.minimum<=96 or not .001<=args.precision<=1:
        parser.error('Expected a height of 1 to 96 and a precision of 0.001 to 1')
    frames=[args.surface/f'surface-{i:04}.ply' for i in args.indices] or sorted(args.surface.glob('surface-*.ply'))
    if not frames: parser.error('No surfaces found')
    writer=csv.writer(sys.stdout,lineterminator='\n')
    writer.writerow('sample time_ms pitch_mm markers triangles area_mm2 centroid_p99_h maximum_lower_h maximum_upper_h maximum_upper_mm'.split())
    for mesh in frames:
        cloud=args.markers/mesh.name.replace('surface-','raised-')
        record=measure(mesh,cloud,args.minimum,args.precision)
        if record:
            writer.writerow([mesh.stem.split('-')[-1]]+[f'{x:.8g}' for x in record])

if __name__=='__main__':main()
