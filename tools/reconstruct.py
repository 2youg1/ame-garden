#!/usr/bin/env python3
"""Rebuild the local survey derivatives from public Tokyo tile 09LD1761.

The terrain uses the supplied elevation grid. Airborne returns are used for the
orientation of the roof and for neighbourhoods in the crown layer. All binary
formats use a little-endian byte order. See DATA.md for coordinate conventions.
"""
from argparse import ArgumentParser
from hashlib import sha256
from pathlib import Path
import shutil
import struct
import tempfile
from urllib.request import urlopen
from zipfile import ZipFile

import laspy
import numpy as np
from PIL import Image
from scipy import ndimage as nd
from scipy.interpolate import splprep, splev
from scipy.ndimage import distance_transform_edt as dt
from scipy.optimize import least_squares
from scipy.spatial import cKDTree
from shapely import LineString, Polygon, contains_xy

ROOT=Path(__file__).resolve().parents[1]
BASE='https://japan-pointcloud.s3.ap-northeast-1.amazonaws.com/Tokyo/2024/01/LP/'
SOURCES={
    'Original': ('LAS','las','846e8889f7514146f59ef4f76110a40daba659d20bf374dff561203e776398a8'),
    'Grid': ('TIFF','tif','2748c3f799c089c5158bcf6be2439946401d395e3cfbc8245500d2417c24728b'),
}
# Freezing this origin after the robust fit keeps the garden's hand-placed
# stones and joinery stable across different linear algebra libraries.
CENTRE_EAST=-11335.31937068
CENTRE_NORTH=-34960.8701883
POND=28.615
TILE='09LD1761'


def get_tile(folder,layer,offline):
    source,ext,digest=SOURCES[layer]
    zipfile=folder/(layer+'.zip')
    if not zipfile.is_file():
        if offline:
            raise FileNotFoundError(zipfile)
        url=f'{BASE}{layer}/{source}/09/LD/17/{TILE}.zip'
        print(f'Fetching {url}',flush=True)
        with tempfile.TemporaryDirectory(dir=folder) as tmp:
            part=Path(tmp)/zipfile.name
            with urlopen(url,timeout=120) as inp, part.open('wb') as out:
                shutil.copyfileobj(inp,out)
            if sha256(part.read_bytes()).hexdigest()!=digest:
                raise ValueError(f'Archive digest mismatch for {layer}')
            part.replace(zipfile)
    if sha256(zipfile.read_bytes()).hexdigest()!=digest:
        raise ValueError(f'Archive digest mismatch for {layer}')
    # Extract only the expected member into the cache, with a fixed filename.
    dest=folder/(TILE+'.'+ext)
    with ZipFile(zipfile) as source:
        with source.open(dest.name) as inp, dest.open('wb') as out:
            shutil.copyfileobj(inp,out)
    return dest


def fit_roof(x,n,h):
    take=(x>-22.45)&(x<-16.)&(n>-.92)&(n<5.4)&(h>31.9)&(h<32.82)
    def residual(model):
        a,b,angle,ridge,slope=model
        c=np.cos(angle)
        s=np.sin(angle)
        u=(x[take]-a)*c+(n[take]-b)*s
        v=-(x[take]-a)*s+(n[take]-b)*c
        return h[take]-ridge+slope*np.maximum(abs(u),abs(v))
    fit=least_squares(residual,[-19.4,2.3,.31,32.5,.27],loss='cauchy',f_scale=.04)
    if not fit.success:
        raise RuntimeError('The roof fit did not converge')
    x0,n0,rotation,apex,slope=fit.x
    errors=abs(fit.fun)
    print(f'Hip centre  E {x0-11316:.6f}  N {n0-34963:.6f}  H {apex:.4f} m')
    print(f'Slope {slope:.6f}  Rotation {np.rad2deg(rotation):.5f}°')
    print(f'{(errors<.1).sum()} of {len(errors)} roof candidates within 0.10 m')
    print(f'Median absolute vertical residual among roof candidates {np.median(errors):.5f} m')
    if abs(x0-11316-CENTRE_EAST)>.01 or abs(n0-34963-CENTRE_NORTH)>.01:
        raise RuntimeError('Check the CRS and origin before applying the local masks')


def main():
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=ROOT/'reconstructed')
    parser.add_argument('--cache',type=Path,default=ROOT/'.survey-cache')
    parser.add_argument('--offline',action='store_true')
    parser.add_argument('--compare',action='store_true',help='Compare with the distributed files')
    args=parser.parse_args()
    args.cache.mkdir(parents=True,exist_ok=True)
    args.output.mkdir(parents=True,exist_ok=True)
    dem=np.array(Image.open(get_tile(args.cache,'Grid',args.offline)))
    survey=laspy.read(get_tile(args.cache,'Original',args.offline))
    print(f'Source tile contains {len(survey):,} observations')
    # Temporary survey coordinates keep the small residuals well conditioned.
    x=np.asarray(survey.x)+11316
    n=np.asarray(survey.y)+34963
    crop=(abs(x)<102)&(abs(n)<95)
    records=survey[crop]
    x,n=x[crop],n[crop]
    del survey
    h=np.asarray(records.z)
    rgb=(np.array([records[k] for k in ['red','green','blue']]).T/257).astype('u1')
    cl=np.asarray(records.classification)
    fit_roof(x,n,h)
    def ground(x,n):
        return nd.map_coordinates(dem,[4*(163-n)-.5,4*(284+x)-.5],order=1)
    def grid(x,z):
        return ground(x-19.31937068,2.1298117-z)-POND
    ex=x+19.31937068
    south=2.1298117-n
    alt=h-POND
    terrain(grid,args.output)
    canopy(ex,alt,south,h-ground(x,n),cl,args.output)
    point_cloud(ex,alt,south,rgb,cl,args.output)
    if args.compare:
        for name in ('site.bin','shore.dat','crown.dat','Gyoen_LiDAR.ply'):
            a=(args.output/name).read_bytes()
            if a!=(ROOT/'assets'/name).read_bytes():
                raise ValueError(f'Derivative differs from the supplied copy of {name}')
            print(sha256(a).hexdigest(),name)


# Shore and trail control points were drawn in local metres using tracing,
# laser heights and field photography. These are artistic masks.
def spline(line,closed=False):
 p0=np.array(line,float)
 if closed:p0=np.concatenate((p0,p0[:1]))
 r,u=splprep(p0.T,s=0,per=closed,k=min(3,len(p0)-1))
 return np.stack(splev(np.linspace(0,1,len(line)*13),r),axis=1)
shore=[(-45,-27),(-42,-29),(-40,-31.8),(-35,-35),(-34,-38),(-31,-40.9),(-27,-40.5),(-22,-38.5),(-19,-37.8),(-15,-40.8),(-11.4,-42.2),(-8,-41),(-5.4,-39.7),(-3,-36),(-1.5,-32.6),(-2.4,-30.3),(-1.5,-26.9),(-3.5,-25.8),(.2,-23.45),(3,-22.9),(5.9,-24.9),(8.8,-26.1),(12.5,-24.8),(14.35,-22.5),(14.9,-18.6),(14.55,-16.65),(12.2,-14.4),(9.3,-11.55),(8.42,-9.2),(8.97,-5.35),(9.55,-3.14),(10.72,-1.93),(12.5,.15),(14.6,2.54),(15.1,5.8),(15.25,8.4),(14.48,11.3),(13.74,13.96),(13.18,13.7),(13.2,11.2),(14.1,7.2),(13.18,4.31),(11.46,2.1),(9.19,.12),(7.4,-1.75),(5.5,-3.88),(4.54,-6.12),(3.17,-7.12),(2.7,-7.76),(.82,-8.47),(-.78,-9.6),(-2.5,-8.64),(-4.7,-8.54),(-6.12,-7.28),(-7.1,-5.93),(-8.66,-5.74),(-9.7,-4.33),(-10.02,-6.19),(-10.29,-9.75),(-11.3,-11.35),(-14.24,-13.7),(-15.8,-17.8),(-16.64,-20.18),(-15.74,-22.9),(-20.21,-22.25),(-25.67,-22.2),(-29.32,-21.14),(-34.54,-23),(-37.5,-25.85),(-40,-26.96),(-44,-26)]
island=[(-15.7,-25.4),(-13.9,-26.83),(-11.6,-29.3),(-9.29,-29.01),(-6.24,-27.14),(-5.36,-25.07),(-5.01,-21.99),(-6.68,-20.5),(-8.65,-20.8),(-11.71,-22.52),(-14.94,-23.77)]
pathSegments=[
 ([(-33,-15),(-22,-12),(-12,-6),(-6,-2.3),(-2.1,-1.25),(-.38,-.8),(2.47,.35),(5.64,.96),(7.73,.85),(9.3,.65)],1.14),
 ([(-2.1,-1.6),(-.4,-2.62),(1.6,-2.1),(3.2,-.65),(3.56,1.68),(2.3,2.9),(.31,2.42)],.86),
 ([(6.32,.84),(8.52,1.27),(10.62,-.58),(13.57,-3.24),(16.58,-2.13),(20.31,.4),(24,2.4),(26.89,5.01),(29.92,8.65)],1.04),
 ([(12.44,-2.65),(14.39,-5.1),(16.8,-10.6),(18.02,-15.12),(17.7,-18.6),(16.5,-23.55),(13.99,-27.22),(8.43,-30),(3.28,-33.6),(-3.7,-37.91),(-8,-44.62),(-15,-47.61),(-29,-47),(-40,-44)],1.27),
 ([(1.4,-24.85),(3.9,-25.67),(4.42,-30.75),(5.57,-32.1)],.87),
 ([(10,-29.3),(18.5,-30.3),(23,-28),(28.8,-23),(36,-19),(42,-17.58),(53,-17.1),(65,-20.43)],1.20)]
def sdf(poly,xx,zz,px):
 b=contains_xy(poly,xx,zz)
 return (dt(~b)-dt(b))*px
def terrain(grid,OUT):
 scale=.125;left=-72;top=-80;N=1152
 X,Z=np.meshgrid(left+scale*np.arange(N),top+scale*np.arange(N))
 H=grid(X,Z).astype('f')
 w=Polygon(spline(shore,True),[spline(island,True)]).buffer(0)
 w2=Polygon([(31,4),(32,-2),(34,-6),(38,-9),(48,-11),(51,-9),(61,-13),(73,-13),(73,15),(40,14),(35,16),(26,20)]).buffer(0)
 water=sdf(w.union(w2),X,Z,scale)
 paths=None
 for line,width in pathSegments:
  edge=LineString(spline(line)).buffer(width)
  paths=edge if paths is None else paths.union(edge)
 walk=sdf(paths,X,Z,scale)
 # Only the height in excavated water, bridge clearance and flat plinth is corrected.
 H0=H.copy()
 def blend0(h,h2,t):
  t=np.clip(t,0,1)
  return h+(h2-h)*t*t*(3-2*t)
 H=blend0(H,np.minimum(H,water*.38),(.58-water)/.8)
 H=np.where(water<-.36,np.maximum(-1.3,-.14+.18*(water+.37)),H)
 H=np.where((water>.02)&(H<.043),np.minimum(np.maximum(.042,.136*water),.23),H)
 # The lidar interpolates through the narrow channel under the pedestrian crossing.
 u=(X-10.42)*.713-(Z+.60)*.701;v=(X-10.42)*.701+(Z+.60)*.713
 H=blend0(H,np.minimum(H,-.24+np.maximum(abs(u)-.78,0)*1.42),np.minimum((2.0-abs(u))/.62,(2.1-abs(v))/.69))
 H=blend0(H,.759+.018*(abs(u)-1.57),np.minimum((abs(u)-1.21)/.38,np.minimum((2.50-abs(u))/.79,(1.53-abs(v))/.64)))
 c=np.cos(.42930233);t=np.sin(.42930233)
 u=X*c+Z*t;v=-X*t+Z*c
 d=np.maximum(abs(u),abs(v))
 H=blend0(H,1.184+.009*v-.015*u,(3.16-d)/1.41)
 H=nd.gaussian_filter(H,.71)
 with (OUT/'site.bin').open('wb') as f:
  f.write(struct.pack('<Ifff',N,scale,left,top))
  f.write(np.stack((H,water,walk,H0),axis=-1).astype('<f4').tobytes())
 np.savetxt(OUT/'shore.dat',np.concatenate([np.c_[np.zeros(len(shore)),shore],np.c_[np.ones(len(island)),island]]),fmt='%.3f')
 print('Terrain',H.min(),H.max(),N)
def canopy(ex,alt,s,hag,cl,OUT):
 # Summarise 1.53 m cells for unclassified returns above the height threshold.
 sel=(abs(ex)<65)&(s>-71)&(s<36)&(hag>3.6)&(cl==1)
 pp=np.column_stack([ex[sel],alt[sel],s[sel]])
 cell=1.53
 ids,idx=np.unique(np.floor(pp/cell).astype('i'),axis=0,return_inverse=True)
 idx=idx.ravel()
 count=np.bincount(idx)
 means=np.stack([np.bincount(idx,weights=p)/count for p in pp.T],axis=1)
 take=count>=7
 means=means[take];count=count[take]
 # Thicker sampling on exposed surfaces of the crowns
 nearCells=cKDTree(means)
 def probed(d):
  dist,_=nearCells.query(means+np.array(d)*cell*1.36)
  return np.clip((dist-.7)*.8,0,1)
 openness=np.mean([probed(a) for a in [(1,0,0),(-1,0,0),(0,0,1),(0,0,-1),(0,1,0),(0,-1,0)]],axis=0)
 np.savetxt(OUT/'crown.dat',np.c_[means,count,openness],fmt='%.3f')
 print('crown cells',len(means),'returns',len(pp))
def point_cloud(ex,alt,s,rgb,cl,OUT):
 # Inspectable colour cloud in Blender axes. Cropped to the garden study.
 keep=(ex>-32)&(ex<27)&(s>-43)&(s<16)
 pts=np.stack([ex[keep],-s[keep],alt[keep]],axis=1)
 colors=rgb[keep]
 print('Cropped returns',pts.shape[0])
 dt=np.dtype([('pos','<f4',3),('rgb','u1',3),('cl','u1')])
 obs=np.empty(len(pts),dt);obs['pos']=pts;obs['rgb']=colors;obs['cl']=cl[keep]
 with (OUT/'Gyoen_LiDAR.ply').open('wb') as f:
  f.write(('ply\nformat binary_little_endian 1.0\ncomment Tokyo Metropolitan Government Digital Twin Project 09LD1761 CC BY 4.0. Crop, translation and RGB quantisation.\nelement vertex %d\nproperty float x\nproperty float y\nproperty float z\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nproperty uchar classification\nend_header\n'%len(pts)).encode())
  obs.tofile(f)


if __name__=='__main__':
    main()
