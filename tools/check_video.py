#!/usr/bin/env python3
"""Summarize content, cadence and level changes from the decoded movie."""
from argparse import ArgumentParser
import json,subprocess as sp
from pathlib import Path
import numpy as np

def inspect_video(video):
    cmd=['ffprobe','-v','error','-show_entries','stream=codec_type,codec_name,width,height,pix_fmt,avg_frame_rate,color_space,sample_rate,channels:format=duration,size','-of','json',str(video)]
    report=json.loads(sp.check_output(cmd))
    times=sp.check_output(['ffprobe','-v','error','-select_streams','v:0','-show_entries','packet=pts_time','-of','csv=p=0',str(video)])
    pts=np.array(sorted(float(j.split(b',')[0]) for j in times.strip().splitlines()))
    w,h=384,216
    cmd=['ffmpeg','-v','error','-threads','3','-i',str(video),'-map','0:v:0','-an','-filter_threads','2','-vf',f'scale={w}:{h}:flags=area,format=rgb24','-fps_mode','passthrough','-f','rawvideo','-']
    changes=[];stats=[];prev=None
    with sp.Popen(cmd,stdout=sp.PIPE) as proc:
        while (raw:=proc.stdout.read(w*h*3)):
            frame=np.frombuffer(raw,np.uint8).reshape((h,w,3)).astype(np.float32)
            Y=.2126*frame[:,:,0]+.7152*frame[:,:,1]+.0722*frame[:,:,2]
            stats.append((Y.mean(),(Y>252).mean(),(Y<4).mean(),Y.std()))
            if prev is not None:
                changes.append(float(np.mean(np.abs(frame-prev))))
            prev=frame
        if proc.wait():raise RuntimeError(f'Unable to decode {video}')
    n=len(stats)
    if n!=len(pts):raise RuntimeError('packet and frame counts disagree')
    x=np.array(stats)
    sharp=[(1+int(i),round(changes[i],3)) for i in np.argsort(changes)[::-1][:4]]
    report.update({'frames':n,'cadence_error_ms':round(float(np.max(np.abs(pts-pts[0]-np.arange(n)/24))*1000),3),
                   'mean_luma_span':[round(float(q),3) for q in (x[:,0].min(),x[:,0].max())],
                   'white_%':round(float(x[:,1].mean()*100),3),'black_%':round(float(x[:,2].mean()*100),3),
                   'mean_contrast':round(float(x[:,3].mean()),3),'median_frame_change':round(float(np.median(changes)),3),
                   'biggest_changes':sharp,'unchanged_frames':[i+1 for i,j in enumerate(changes) if j<.0001]})
    return report
if __name__=='__main__':
    ap=ArgumentParser(description=__doc__)
    ap.add_argument('video',type=Path,nargs='+')
    ap.add_argument('--log',type=Path)
    args=ap.parse_args()
    if args.log:args.log.mkdir(exist_ok=True,parents=True)
    for video in args.video:
        report=inspect_video(video)
        print(video,json.dumps(report,ensure_ascii=False),flush=True)
        if args.log:(args.log/(video.stem+'.json')).write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n')
