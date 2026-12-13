#!/usr/bin/env python3
"""Regenerate the moss-covered stone library from Poly Haven's CC0 glTF models."""
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
import struct
import tempfile
import numpy as np
from prepare_assets import ASSETS, fetch


TYPE={'SCALAR':1,'VEC2':2,'VEC3':3}
WIDTH={5126:'<f4',5125:'<u4',5123:'<u2'}
EXPECTED=13


def access(data,raw,i):
    a=data['accessors'][i]
    b=data['bufferViews'][a['bufferView']]
    kind=WIDTH[a['componentType']]
    size=TYPE[a['type']]
    row=np.dtype(kind).itemsize*size
    if b['buffer']!=0 or b.get('byteStride',row)!=row or 'sparse' in a:
        raise ValueError('Expected a dense, single-buffer glTF')
    offset=b.get('byteOffset',0)+a.get('byteOffset',0)
    return np.frombuffer(raw,offset=offset,dtype=kind,count=a['count']*size).reshape(-1,size)


def set_of_stones(folder,record,offline,out):
    files={}
    for kind,reference in record['geometry'].items():
        path=folder/Path(reference['url']).name
        fetch(path,reference,offline)
        files[kind]=path
    doc=json.loads(files['descriptor'].read_text(encoding='utf8'))
    raw=files['buffer'].read_bytes()
    meshes=doc['meshes']
    out.write(struct.pack('<II',len(meshes),record['id']))
    for model in meshes:
        obj,=model['primitives']
        if obj.get('mode',4)!=4:
            raise ValueError('Expected triangles')
        p,n,uv=[access(doc,raw,obj['attributes'][key]) for key in ('POSITION','NORMAL','TEXCOORD_0')]
        idx=access(doc,raw,obj['indices']).astype('<u4').reshape(-1,3)
        if int(idx.max())>=len(p):
            raise ValueError('Invalid face indices')
        points=np.concatenate([p,n,uv],1).astype('<f4')
        if points.shape[1]!=8 or not np.isfinite(points).all():
            raise ValueError('Expected eight finite components per vertex')
        out.write(struct.pack('<II',len(p),len(idx)))
        points.tofile(out)
        idx.tofile(out)
        print(model['name'],len(p),'vertices,',len(idx),'triangles')
    return len(meshes)


def pack(folder,path,offline):
    records=json.loads((ASSETS/'materials.json').read_text(encoding='utf8')).values()
    folder.mkdir(exist_ok=True,parents=True)
    path.parent.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as staging:
        temp=Path(staging)/'stones.bin'
        with temp.open('wb') as out:
            count=sum(set_of_stones(folder,rec,offline,out) for rec in sorted(records,key=lambda r:r['id']) if 'geometry' in rec)
        if count!=EXPECTED:
            raise ValueError(f'Mesh count {count}, expected {EXPECTED}')
        print('SHA-256',sha256(temp.read_bytes()).hexdigest())
        if path.exists():
            if path.read_bytes()!=temp.read_bytes():
                raise ValueError('Existing geometry differs. Choose a new output to compare them.')
            print('Verified the embedded stone library.')
        else:
            temp.replace(path)


if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('--source',type=Path,default=ASSETS/'maps')
    parser.add_argument('--output',type=Path,default=ASSETS/'stones.bin')
    parser.add_argument('--offline',action='store_true')
    args=parser.parse_args()
    pack(args.source,args.output,args.offline)
