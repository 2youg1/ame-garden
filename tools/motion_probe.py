#!/usr/bin/env python3
"""Track local three-frame arcs in a rendered shot with optional OpenCV.

Follow native-resolution features in both directions, reject occlusions by
round trip, then measure speed, curvature and mid-frame photometric error.
A highlight and a real collision can also create a high residual. Use the
ranked frames for review rather than treating every outlier as a glitch.
"""
from argparse import ArgumentParser
from pathlib import Path
import json
import numpy as np

def analyse(path, roi, first=0, stride=1):
    import cv2 as cv
    cv.setNumThreads(1)
    cv.setRNGSeed(1093)
    cap=cv.VideoCapture(str(path))
    if not cap.isOpened():
        raise ValueError(f"Cannot decode {path}")
    expected=int(cap.get(cv.CAP_PROP_FRAME_COUNT))
    fps=cap.get(cv.CAP_PROP_FPS)
    mask=None
    rows=[]
    prev=[]
    decoded=0
    try:
        while True:
            ok,bgr=cap.read()
            if not ok:
                break
            decoded+=1
            img=cv.cvtColor(bgr, cv.COLOR_BGR2GRAY)
            h,w=img.shape
            if mask is None:
                left,top,right,bottom=np.rint(np.array(roi)*[w,h,w,h]).astype(int)
                mask=np.zeros_like(img)
                mask[max(top,14):min(h-14,bottom),max(left,14):min(w-14,right)]=255
                if not mask.any():
                    raise ValueError("ROI is outside the usable image")
            smooth=cv.GaussianBlur(img,(5,5),.82)
            prev.append((smooth,cv.GaussianBlur(img,(3,3),.54)))
            if len(prev)<3:
                continue
            start,centre,end=prev
            prev.pop(0)
            if (decoded-3)%stride:
                continue
            p=cv.goodFeaturesToTrack(centre[0],420,.009,max(5,round(w/181)),mask=mask,blockSize=4)
            if p is None or len(p)<8:
                continue
            valid=np.ones(len(p),dtype=bool)
            tracks=[]
            lum=[]
            for side in [start,end]:
                def flow(a,b,points):
                    return cv.calcOpticalFlowPyrLK(a,b,points,None,winSize=(19,19),maxLevel=3)
                q,ok1,_=flow(centre[0],side[0],p)
                back,ok2,_=flow(side[0],centre[0],q)
                valid &= ((ok1[:,0]>0)&(ok2[:,0]>0)&
                          (np.linalg.norm(back[:,0]-p[:,0],axis=1)<.37)&
                          (q[:,0,0]>=4)&(q[:,0,1]>=4)&(q[:,0,0]<w-4)&(q[:,0,1]<h-4))
                tracks.append(q[:,0]-p[:,0])
                lum.append(cv.remap(side[1],q,None,cv.INTER_CUBIC)[:,0].astype(float))
            if valid.sum()<8:
                continue
            centreY=cv.remap(centre[1],p,None,cv.INTER_CUBIC)[:,0].astype(float)
            left,right=(t[valid] for t in tracks)
            speed=np.linalg.norm(.5*(right-left),axis=1)
            bend=np.linalg.norm(left+right,axis=1)
            err=abs(centreY-.5*(lum[0]+lum[1]))[valid]
            rows.append([first+decoded-2,valid.mean(),*np.percentile(speed,[50,95]),
                         *np.percentile(bend,[50,95]),*np.percentile(err,[50,95])])
    finally:
        cap.release()
    if not rows:
        raise ValueError("No reliable matches")
    data=np.asarray(rows)
    def values(v):
        return np.round(np.asarray(v),4).tolist()
    keys=['match_rate','speed50','speed95','acceleration50','acceleration95',
          'midpoint_error50','midpoint_error95']
    by_arc=sorted(rows,key=lambda r:r[4],reverse=True)[:5]
    by_light=sorted(rows,key=lambda r:r[-1],reverse=True)[:5]
    return dict(frames=decoded,reported_frames=expected,size=[w,h],fps=fps,
                region=roi,intervals=len(rows),units="pixels per frame, pixels per frame squared, 8-bit codes",
                median=dict(zip(keys,values(np.median(data[:,1:],axis=0)))),
                max_median_acceleration_frame=round(by_arc[0][0]),
                max_median_acceleration=round(float(by_arc[0][4]),4),
                review_bend=[int(r[0]) for r in by_arc],
                review_light=[int(r[0]) for r in by_light],fields=['frame',*keys],samples=values(data))

if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('video',type=Path)
    parser.add_argument('--roi',type=float,nargs=4,default=[0,0,1,1],metavar=('LEFT','TOP','RIGHT','BOTTOM'))
    parser.add_argument('--first',type=int,default=0,help="frame number assigned to the first decoded picture")
    parser.add_argument('--stride',type=int,default=1,help="spacing of sampled midpoint frames")
    parser.add_argument('--output',type=Path)
    a=parser.parse_args()
    x,y,X,Y=a.roi
    if not(0<=x<X<=1 and 0<=y<Y<=1 and a.stride>0):
        parser.error('Use normalized ascending ROI bounds and positive stride')
    result=analyse(a.video,a.roi,a.first,a.stride)
    if a.output:
        a.output.write_text(json.dumps(result,ensure_ascii=False,indent=2)+'\n')
    del result['samples'],result['fields']
    print(json.dumps(result,ensure_ascii=False))
