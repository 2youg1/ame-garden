#!/usr/bin/env python3
"""Compare decoded audio with the matching span of a supplied stereo track."""
from argparse import ArgumentParser
import json
import subprocess as sp
from pathlib import Path

import numpy as np
from scipy.signal import correlate

from timeline import Edit, TAKES


def pcm(path,rate,start=0,stream=0):
    # Use float PCM for both streams. This preserves the 16- or 24-bit
    # integer samples of a lossless source without clipping AAC overs.
    seek=['-ss',f'{start:.12f}'] if start else []
    out=sp.check_output(['ffmpeg','-nostdin','-v','error',*seek,'-i',str(path),
                         '-map',f'0:a:{stream}','-ac','2','-ar',str(rate),'-f','f32le','-'])
    return np.frombuffer(out,'<f4').reshape(-1,2)


def inspect_audio(sound,movie,edit,stream=0):
    info=json.loads(sp.check_output(['ffprobe','-v','error','-show_entries',
        'stream=codec_type,codec_name,start_time,channels,sample_rate,duration',
        '-of','json',str(movie)]))
    videos=[s for s in info['streams'] if s['codec_type']=='video']
    audio=[s for s in info['streams'] if s['codec_type']=='audio']
    if len(videos)!=1 or not 0<=stream<len(audio):
        raise ValueError('Expected one video stream and the specified audio track')
    video,track=videos[0],audio[stream]
    if (video['codec_type'],track['codec_type'],track['channels'])!=('video','audio',2):
        raise ValueError('Expected a picture track followed by stereo sound')
    offset=float(track['start_time'])-float(video['start_time'])
    rate=int(track['sample_rate'])
    original=pcm(sound,rate,edit.start)
    length=len(original) if abs(len(original)/rate-edit.duration)<1./48. else int(edit.duration*rate+.5)
    ref=original[:length]
    test=pcm(movie,rate,stream=stream)
    if length>len(ref) or len(test)<length-1 or len(test)>length+1024:
        raise ValueError(f'Expected {length} samples, found {len(test)}')
    n=min(len(test),len(ref))
    exact=bool(np.array_equal(ref[:n],test[:n]))
    peaks=np.max(np.abs(test),axis=0)
    diff=ref[:n]-test[:n]
    snr=10*np.log10(np.maximum(1.e-30,np.sum(ref[:n]**2,axis=0,dtype=np.float64))/
                     np.maximum(1.e-30,np.sum(diff**2,axis=0,dtype=np.float64)))
    # Look for a delay of up to one eighth of a second at three different
    # points, so a resampling drift cannot masquerade as an aligned start.
    half=min(n//14,rate)
    pad=min(rate//8,n//50)
    lags=[]
    for mid in (n//6,n//2,5*n//6):
        a,b=mid-half,mid+half
        x,y=ref[a:b].astype(np.float64),test[a-pad:b+pad].astype(np.float64)
        if np.std(x)<1.e-5:
            continue
        delta=sum(correlate(y[:,k],x[:,k],mode='valid',method='fft') for k in range(2))
        lags.append(int(np.argmax(delta))-pad)
    report={
        'codec':track['codec_name'],'sample_rate':rate,'start_offset_ms':round(1000*offset,4),
        'samples_expected':length,'samples_decoded':len(test),'identical_pcm':exact and n==length,
        'peak_per_channel':[float(j) for j in peaks],
        'signal_to_error_db':None if exact else [round(j,3) for j in snr.tolist()],
        'lags_in_samples':lags,
    }
    if abs(offset)>.0011 or any(abs(q)>1 for q in lags):
        raise ValueError(f'Audio offset detected {report}')
    if track['codec_name']=='flac' and not report['identical_pcm']:
        raise ValueError(f'PCM mismatch in lossless audio {report}')
    return report


if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('audio',type=Path)
    parser.add_argument('movies',type=Path,nargs='+')
    parser.add_argument('--track',type=int,default=0,help='Audio track number from zero')
    parser.add_argument('--first',type=int,default=0)
    parser.add_argument('--last',type=int,default=TAKES-1)
    args=parser.parse_args()
    for path in args.movies:
        result=inspect_audio(args.audio,path,Edit(args.first,args.last),stream=args.track)
        print(path.name,json.dumps(result,ensure_ascii=False))
