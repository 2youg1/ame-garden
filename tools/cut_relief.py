#!/usr/bin/env python3
"""Recover a scale-calibrated, band-limited fibre field for the close bench.

Use the intact half of Rob Tuytel's Rough Wood (Poly Haven, CC0).
Only residual log reflectance and differential shape survive. Remove the
source colour, global form, source tilt, large splits and very steep edges.
The model supplies the billet, tool marks and larger geometry.
"""
import argparse
import json
import struct
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.fft import rfftfreq, fftfreq, irfft2, rfft2
from scipy.ndimage import uniform_filter

from prepare_assets import ASSETS, fetch

W, H = 2560, 5120
STEP = 250.0/W  # millimetres


def sample(path):
    with Image.open(path) as im:
        if im.size != (8192,8192) or im.mode != 'RGB':
            raise ValueError('Expected the registered 8K maps')
        # The split on the left of the board is outside this strip.
        image=im.crop((3952,0,8048,8192)).resize((W,H),Image.Resampling.LANCZOS)
        return np.asarray(image,dtype=np.float32)/255


def reflectance(path):
    rgb=sample(path)
    v=np.log(np.maximum(0.11,rgb @ np.array([.4,.5,.1],np.float32)))*2.19
    # Three box filters approximate a 2.3 x 4.2 mm Gaussian. Do not
    # transfer an outdoor plank's stains or its illumination gradient.
    mean=v
    for _ in range(3):
        mean=uniform_filter(mean,size=(87,47))
    relative=v-mean
    return .79*np.tanh(relative/.79)


def solve(gx,gz,step,scale=(.075,.096),screen=5.6):
    """Screened Poisson least squares in metric coordinates.

    Minimise squared gradient error plus a small height penalty. The
    frequency response tends to zero at DC. Input and output have no
    unknown constant lighting term. Callers pad to avoid an FFT seam.
    """
    h,w=gx.shape
    kx=(2*np.pi*rfftfreq(w,d=step)).astype(np.float32)[None,:]
    kz=(2*np.pi*fftfreq(h,d=step)).astype(np.float32)[:,None]
    spectrum=rfft2(gx)*kx
    spectrum+=rfft2(gz)*kz
    spectrum*=-1j
    spectrum/=kx*kx+kz*kz+(2*np.pi/screen)**2
    spectrum*=np.exp(-.5*((kx*scale[0])**2+(kz*scale[1])**2))
    return irfft2(spectrum,s=(h,w))


def relief(path):
    n=sample(path)*2-1
    z=np.maximum(n[...,2],.35)
    sx=.64*np.tanh(-n[...,0]/(z*.64))
    sz=.42*np.tanh(n[...,1]/(z*.42))
    del n,z
    # The x derivative is odd under reflection across x. Similarly
    # the z derivative changes sign across the ends of the source.
    pad=96
    x=np.pad(sx,pad,mode='reflect')
    y=np.pad(sz,pad,mode='reflect')
    x[:,:pad]*=-1
    x[:,-pad:]*=-1
    y[:pad]*=-1
    y[-pad:]*=-1
    sl=(slice(pad,-pad),)*2
    h=solve(x,y,STEP)[sl]
    # Gentle physical compression near deep open checks.
    h=.158*np.tanh(h/.158)
    z,x=np.gradient(h,STEP)
    return h,x,z


def encode(a,limit):
    return np.rint(np.clip(a/limit,-1,1)*127).astype('i1')


def levels(tone,height,x,z):
    # Finest pitch 97.656 µm. Extra levels are sampled directly in
    # physical coordinates. Keep the displacement gradient independent
    # from the reflectance prefilter.
    smoothed=height
    for _ in range(3):
        smoothed=uniform_filter(smoothed,size=(23,5))
    residual=height-smoothed
    along,across=np.gradient(residual,STEP)
    for level in range(5):
        yield np.stack([encode(tone,.88),encode(across,.53),encode(along,.28),
                        encode(residual,.16)],axis=-1)
        def halve(a):
            rows,cols=a.shape
            return a.reshape(rows//2,2,cols//2,2).mean(axis=(1,3))
        tone,across,along,residual=map(halve,(tone,across,along,residual))
    # One ordinate plus both derivatives for actual mesh displacement.
    field=smoothed[2::4,2::4].copy()
    along,across=np.gradient(field,4*STEP)
    yield np.stack([encode(field,.16),encode(across,.41),encode(along,.18),
                    np.zeros_like(field,dtype='i1')],axis=-1)


def assemble(folder,output,offline):
    data=json.loads((ASSETS/'relief.json').read_text())
    folder.mkdir(parents=True,exist_ok=True)
    if data['extent_mm']!=[500,500]:
        raise ValueError('Incorrect reference scale')
    inputs={}
    for source in data['sources']:
        path=folder/source['url'].rsplit('/',1)[-1]
        fetch(path,source,offline)
        inputs[source['channel']]=path
    tone=reflectance(inputs['Diffuse'])
    h,x,z=relief(inputs['nor_gl'])
    print('Measured pitch %.5f mm, RMS heights %.4f mm, x/z slopes %.4f %.4f'
          %(STEP,h.std(),x.std(),z.std()))
    output.parent.mkdir(exist_ok=True,parents=True)
    with tempfile.NamedTemporaryFile(dir=output.parent,delete=False) as file:
        tmp=Path(file.name)
    try:
        with tmp.open('wb') as f:
            f.write(struct.pack('<8sII',b'AMEFIB01',W,H))
            for channel in levels(tone,h,x,z):
                f.write(channel.tobytes())
        tmp.replace(output)
    finally:
        tmp.unlink(missing_ok=True)


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--source',type=Path,default=ASSETS/'maps')
    cli.add_argument('--output',type=Path,default=ASSETS/'flitch.bin')
    cli.add_argument('--offline',action='store_true')
    a=cli.parse_args()
    assemble(a.source,a.output,a.offline)
