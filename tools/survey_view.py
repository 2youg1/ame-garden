#!/usr/bin/env python3
"""Export the architecture in metres and an offline point-cloud alignment viewer.

The glTF is intentionally small. It is a geometry study with vertex colours,
ambient visibility and separate nodes for structural parts. The film materials
and weather are available in the renderer and the full Blender scene.
"""

from argparse import ArgumentParser
from base64 import b64encode
from gzip import compress
import json
from pathlib import Path
import struct
import sys

import numpy as np

from check_assets import ASSETS, ROOT, residual, returns
sys.path.insert(0,str(ROOT/'blender'))
from stream import K, Scene

COPYRIGHT = ('Contains modified 2023 survey data from the Tokyo Metropolitan Government, '
    'Tokyo Digital Twin project (Tokyo 23 wards, 2024 release). CC BY 4.0. '
    'https://www.geospatial.jp/ckan/dataset/tokyopc-23ku-2024 '
    'https://creativecommons.org/licenses/by/4.0/')
PARTS={
    'Azumaya/01':'base',
    'Azumaya/02':'columns',
    'Azumaya/03':'seats',
    'Azumaya/04':'marker',
    'Azumaya/05':'framing',
    'Azumaya/05.b':'sheathing',
    'Azumaya/06':'roof',
    'Path/01':'rail',
    'Path/02':'iron',
    'Path/04':'benches',
    'Stream/01':'crossing'
}
PALETTE={
    'SEAT':'c5824f','POST':'794837','WOOD':'875536','HEARTWOOD':'a67045',
    'ENDGRAIN':'c78956','METAL':'394441','BRASS':'dcac55','VERDIGRIS':'487d72',
    'CAST':'8a8d80','TILE':'bdc5bc','QUARTZ':'889592','FABRIC':'302923',
    'COPPER':'8b5643','TWIG':'604d3a'
}

def colour(code):
    return (np.array(list(bytes.fromhex(code)))/255)**2.2

def unit(vec):
    return vec/np.maximum(1.e-10,np.linalg.norm(vec,axis=-1,keepdims=True))

def geometry(part):
    """Convert the film's face materials to glTF vertex colours, fixing winding."""
    original=part.faces
    points=part.p
    cross=np.cross(points[original[:,1]]-points[original[:,0]],points[original[:,2]]-points[original[:,0]])
    good=(cross**2).sum(axis=1)>1.e-19
    triangles=original[good]
    fn=unit(cross[good])
    vn=unit(part.attr[:,:3])
    flat=np.linalg.norm(vn,axis=1)<.5
    if np.any(flat):
        fixed=np.zeros_like(vn)
        for j in range(3):np.add.at(fixed,triangles[:,j],fn)
        vn[flat]=unit(fixed[flat])
        vn[flat&(np.linalg.norm(vn,axis=1)<.5)]=[0,1,0]
    reverse=(fn*vn[triangles].sum(axis=1)).sum(axis=1)<0
    triangles[reverse]=triangles[reverse,::-1]
    mat=part.mat[good]
    base=np.zeros((len(mat),3))
    for name,code in PALETTE.items():
        sel=mat['kind']==K[name]
        if not np.any(sel):continue
        t=mat['rgb'][sel]
        tint=t/np.maximum(np.median(t,axis=0),.02)
        base[sel]=colour(code)*np.clip(tint,.53,1.41)
    if np.any(base.sum(axis=1)<.0001):raise ValueError('Missing palette entry')
    # Split at changes of face pigment, preserving the original custom normals.
    palette=np.uint64(np.clip(np.rint(base*255),0,255))@np.array([1,256,65536],dtype=np.uint64)
    codes=triangles.astype(np.uint64)|(palette[:,None]<<32)
    unique,ids=np.unique(codes,return_inverse=True)
    verts=(unique&0xffffffff).astype(int)
    pigment=((unique[:,None]>>np.array([32,40,48],dtype=np.uint64))&255)/255
    ao=part.attr[verts,5:6]
    return points[verts],vn[verts],pigment*(.21+.79*np.clip(ao,0,1)),ids.reshape(-1,3)

def ramp(x):
    x=np.clip(x,0,1)
    return (x*x*(3-2*x))[:,:,None]

def ground():
    """A sloping model base with the same shore and path masks as the film."""
    with (ASSETS/'site.bin').open('rb') as fp:
        n,spacing,left,top=struct.unpack('<I3f',fp.read(16))
        grid=np.fromfile(fp,'<f4').reshape(n,n,4)
    # Match exactly the limits of the cropped PLY, including the island.
    a,b=int((-32-left)/spacing),int((-43-top)/spacing)
    region=grid[b:b+473:2,a:a+473:2]
    y,water,path=region[:,:,0],region[:,:,1],region[:,:,2]
    cells=np.arange(y.size,dtype=int).reshape(y.shape)
    r=cells[:-1,:-1].reshape(-1,1)
    N=y.shape[1]
    faces=(r+np.array([0,N,1,1,N,N+1])).reshape(-1,3)
    z,x=np.mgrid[0:N,0:N]*2*spacing
    x-=32;z-=43
    p=np.stack([x,y,z],axis=-1)
    dz,dx=np.gradient(y,2*spacing)
    normals=unit(np.stack([-dx,np.ones_like(y),-dz],axis=2))
    base=colour('728766')*(.94+.19*np.tanh(y[:,:,None]))
    exposed=ramp((.18-path)/.29)
    base=base*(1-exposed)+colour('c4b591')*exposed
    border=ramp((.62-water)/.65)
    base=base*(1-border)+colour('696e60')*border
    u=x*np.cos(.42930233)+z*np.sin(.42930233)
    v=x*np.sin(.42930233)-z*np.cos(.42930233)
    contact=ramp((2.31-np.maximum(abs(u),abs(v)))/.69)
    base*=1-.77*contact
    land=p.reshape(-1,3),normals.reshape(-1,3),base.reshape(-1,3),faces
    yield 'terrain','Relief and paths',land
    # Separate water plane. Cells safely above water do not need a surface.
    active=np.min(y.ravel()[faces],axis=1)<.04
    ids,w_faces=np.unique(faces[active],return_inverse=True)
    surface=p.reshape(-1,3)[ids]
    surface[:,1]=0
    cyan=colour('256767')+colour('365441')*np.exp(-.45*np.abs(water.ravel()[ids,None]))
    yield 'pond','Pond datum', (surface,np.tile([0.,1.,0.],(len(ids),1)),cyan,w_faces.reshape(-1,3))
    # One square face closes the underside of the low relief model.
    boundary=np.concatenate([cells[0,:-1],cells[:-1,-1],cells[-1,:0:-1],cells[:0:-1,0]])
    rim=p.reshape(-1,3)[boundary]
    base=rim.copy()
    base[:,1]=-1.77
    v=[];nn=[];idx=[]
    for k in range(4):
        i,j=k*(N-1),(k+1)*(N-1)
        ii=np.arange(i,j+1)%len(rim)
        edge=np.concatenate([rim[ii],base[ii]],axis=0)
        v.extend(edge)
        nn.extend([[0,0,-1],[1,0,0],[0,0,1],[-1,0,0]][k] for _ in edge)
        idx.append(k*(2*N)+np.arange(N-1)[:,None]+np.array([0,1,N,1,N+1,N]))
    f=len(v)
    v.extend(base[::N-1])
    nn.extend([[0,-1,0]]*4)
    yield 'baseplate','Edge of survey crop',(np.array(v),np.array(nn),np.tile(colour('314942'),(len(v),1)),
      np.concatenate([np.vstack(idx).reshape(-1,3),np.array([[0,1,2],[2,3,0]])+f],axis=0))

class Writer:
    def __init__(self):
        self.data=bytearray()
        self.meta=dict(asset=dict(version='2.0',generator='Aoshigure / Survey',copyright=COPYRIGHT),
           scene=0,scenes=[dict(name='Shinjuku Gyoen',nodes=[])],nodes=[],meshes=[],accessors=[],bufferViews=[],materials=[],
           extras={'units':'m','eastNorthElevation':[-11335.31937068,-34960.8701883,28.615],'crs':'EPSG:6677',
                   'axes':['east','up','south'],'description':'Measured terrain and fitted pavilion. Inferred construction details.'})
    def field(self,arr,kind,props=None):
        arr=np.ascontiguousarray(arr)
        index=len(self.meta['bufferViews'])
        self.meta['bufferViews'].append(dict(buffer=0,byteOffset=len(self.data),byteLength=arr.nbytes,
            target=34963 if kind=='SCALAR' else 34962))
        self.data.extend(arr.tobytes())
        self.data.extend(b'\0'*(-len(self.data)%4))
        entry=dict(bufferView=index,componentType={'<f4':5126,'<u4':5125,'|u1':5121}[arr.dtype.str],type=kind,count=len(arr))
        if props:entry.update(props)
        self.meta['accessors'].append(entry)
        return index
    def add(self,code,name,g):
        pos,n,c,f=g
        pos=np.array(pos,dtype='<f4')
        n=np.array(n,dtype='<f4')
        f=np.array(f,dtype='<u4')
        assert pos.shape==n.shape==c.shape and f.max()<len(pos)
        assert np.isfinite(np.concatenate([pos,n,c])).all()
        assert np.max(abs(np.linalg.norm(n,axis=1)-1))<.005
        color=np.full((len(c),4),255,'u1')
        color[:,:3]=np.clip(np.round(c*255),0,255)
        attrs={'POSITION':self.field(pos,'VEC3',dict(min=pos.min(axis=0).tolist(),max=pos.max(axis=0).tolist())),
               'NORMAL':self.field(n,'VEC3'),'COLOR_0':self.field(color,'VEC4',dict(normalized=True))}
        i=len(self.meta['nodes'])
        primitive=dict(attributes=attrs,indices=self.field(f.ravel(),'SCALAR'),material=i,mode=4)
        self.meta['meshes'].append(dict(name=name,primitives=[primitive]))
        self.meta['nodes'].append(dict(mesh=i,name=name,extras=dict(group=code)))
        self.meta['scenes'][0]['nodes'].append(i)
        rough,metal={'roof':(.51,.39),'pond':(.24,.15),'iron':(.56,.46)}.get(code,(.78,.03))
        self.meta['materials'].append(dict(name=name,doubleSided=True,pbrMetallicRoughness=dict(roughnessFactor=rough,metallicFactor=metal)))
    def finish(self):
        self.meta['buffers']=[dict(byteLength=len(self.data))]
        text=json.dumps(self.meta,separators=(',',':')).encode()
        text+=b' '*(-len(text)%4)
        return struct.pack('<4sIIII',b'glTF',2,28+len(text)+len(self.data),len(text),0x4e4f534a)+text+struct.pack('<II',len(self.data),0x004E4942)+self.data

def cloud():
    body=bytearray()
    probes=[]
    for x,n,y,r,g,b,classification in returns():
        err=residual(x,n,y)
        flag=0 if err is None else 1 if abs(err)<.10 else 2
        body.extend(struct.pack('<3f4B',x,y,-n,r,g,b,flag))
        if flag:probes.append([round(k,5) for k in (x,y,-n,err)])
    if len(probes)!=456:raise ValueError('Check survey coordinates')
    return body,probes

def build(source,glb,html):
    writer=Writer()
    found=set()
    for m in Scene(source):
        code=PARTS.get(m.name.split()[0])
        if not code:continue
        if code in found:raise ValueError('Repeated part')
        writer.add(code,m.name.split('  ')[-1],geometry(m))
        found.add(code)
    if found!=set(PARTS.values()):raise ValueError('Run scene-export with --structure')
    for group in ground():writer.add(*group)
    binary=writer.finish()
    if glb:
        glb.parent.mkdir(exist_ok=True,parents=True)
        glb.write_bytes(binary)
        print(f'{glb.name}    {len(binary):,} bytes')
    if html:
        points,probes=cloud()
        folder=ROOT/'viewer'
        sheet=(folder/'index.html').read_text('utf8')
        for key,file in [('STYLE','style.css'),('SCRIPT','view.js')]:
            sheet=sheet.replace('@@'+key+'@@',(folder/file).read_text('utf8'))
        sheet=sheet.replace('@@PROBES@@',json.dumps(probes,separators=(',',':')))
        for key,data in [('MODEL',binary),('POINTS',points)]:
            sheet=sheet.replace('@@'+key+'@@',b64encode(compress(data,compresslevel=7,mtime=0)).decode('ascii'))
        html.parent.mkdir(exist_ok=True,parents=True)
        html.write_text(sheet,'utf8')
        print(f'{html.name}    {html.stat().st_size:,} bytes')

if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('scene',type=Path)
    parser.add_argument('--glb',type=Path)
    parser.add_argument('--html',type=Path)
    args=parser.parse_args()
    if not(args.glb or args.html):parser.error('Choose --glb and/or --html')
    build(args.scene,args.glb,args.html)
