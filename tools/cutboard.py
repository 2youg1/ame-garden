#!/usr/bin/env python3
"""Compare the active editorial takes at a common output size and transfer.
Each card retains the exact source stamp and frame index for later review.
"""
from pathlib import Path
from io import BytesIO
from subprocess import check_output
from argparse import ArgumentParser
from timeline import CUTS, FPS
import hashlib, json
from PIL import Image, ImageDraw, ImageFont
import numpy as np

def probe(source, picture, w, frame):
    encoded=check_output(['ffmpeg','-nostdin','-v','error','-threads','1','-ss',str(frame/FPS),
        '-i',str(source),'-frames:v','1','-vf',f'scale={w}:{w*9//16}:flags=area:in_color_matrix=bt709',
        '-filter_threads','1','-threads','1','-vcodec','png','-f','image2pipe','-'])
    image=Image.open(BytesIO(encoded)).convert('RGB')
    image.save(picture,compress_level=2)
    return image

def analysis(image):
    c=np.asarray(image,np.float32)/255
    y=.2126*c[:,:,0]+.7152*c[:,:,1]+.0722*c[:,:,2]
    mx=c.max(axis=2)
    grad=np.hypot(*np.gradient(y))
    return dict(luma=np.quantile(y,[.02,.2,.5,.8,.98]).round(4).tolist(),
                white=float(np.mean(y>=.981)),clip=float(np.mean(mx>=.992)),
                chroma95=float(np.quantile(mx-c.min(axis=2),.95)),
                gradient95=float(np.quantile(grad,.95)))

def main():
    q=ArgumentParser(description=__doc__)
    q.add_argument('directory',type=Path)
    q.add_argument('output',type=Path)
    q.add_argument('--width',type=int,default=336)
    q.add_argument('--columns',type=int,default=4)
    q.add_argument('--frames',nargs='*',help='Optional shot=frame pairs')
    args=q.parse_args()
    cols=args.columns
    w=args.width
    if w%16 or not 64<=w<=1920 or not 1<=cols<=8:q.error('Invalid card size')
    h=w*9//16
    folder=args.output
    folder.mkdir(exist_ok=True,parents=True)
    picks=dict([map(int,a.split('=')) for a in args.frames]) if args.frames else {}
    data=[]
    canvas=Image.new('RGB',(cols*(w+4)+4,((len(CUTS)-2+cols)//cols)*(h+25)+4),'#0e1719')
    pen=ImageDraw.Draw(canvas)
    for i,(first,last) in enumerate(zip(CUTS,CUTS[1:])):
        f=picks.get(i,int((last-first)*(.53 if i!=23 else .41)))
        if not 0<=f<last-first:raise ValueError((i,f))
        source=args.directory/f'{i:02d}.mkv'
        info=source.stat()
        signature=hashlib.sha256(f'{info.st_size} {info.st_mtime_ns} {info.st_ino}'.encode()).hexdigest()[:11]
        picture=folder/f'{i:02d}-{f}-{w}-{signature}.png'
        image=Image.open(picture).convert('RGB') if picture.exists() else probe(source,picture,w,f)
        stats=analysis(image)
        x,y=4+(i%cols)*(w+4),4+(i//cols)*(h+25)
        canvas.paste(image,(x,y))
        time=(first+f)/FPS
        pen.text((x+4,y+h+4),f'{i:02}    {int(time//60):02}:{int(time%60):02}    f {f:03}',fill='#aed8d1')
        data.append(dict(shot=i,frame=f,seconds=time,source=picture.name,**stats))
        print(i,f,round(100*stats['clip'],2),flush=True)
    canvas.save(folder/'overview.jpg',quality=96,subsampling=0)
    (folder/'probes.json').write_text(json.dumps(data,indent=1)+'\n')

if __name__=='__main__':
    main()
