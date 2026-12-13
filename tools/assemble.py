#!/usr/bin/env python3
"""Make a 24 fps viewing copy or retain the 4:4:4 10-bit shot encodes in a master."""
from argparse import ArgumentParser
from pathlib import Path
import subprocess as sp
import tempfile
from timeline import Edit, FPS, TAKES, probe

CREDITS=(
    'Terrain, roof fit and vegetation derived from Tokyo Metropolitan Government, '
    'Digital Twin Project, Tokyo 23 wards point cloud, tile 09LD1761. '
    'https://www.geospatial.jp/ckan/dataset/tokyopc-23ku-2024 · '
    'CC BY 4.0 https://creativecommons.org/licenses/by/4.0/ · '
    'Cropped, resampled and modified. Surface scans by Poly Haven, CC0.'
)

def filters(width):
    # Do the conversion in video range, with the same BT.709 coefficients
    # as the loss-minimised 4:4:4 clips. Rebuild presentation timestamps
    # from frame indices to remove Matroska millisecond rounding.
    available=sp.check_output(['ffmpeg','-hide_banner','-filters'],text=True,stderr=sp.DEVNULL)
    if ' zscale ' in available:
        resize=f'w={width}:h={width*9//16}:' if width else ''
        convert=(f'zscale={resize}rangein=limited:range=limited:matrixin=709:matrix=709:'
                 'dither=error_diffusion:filter=spline36')
    else:
        resize=f'w={width}:h={width*9//16}:' if width else ''
        convert=f'scale={resize}in_range=tv:out_range=tv:flags=lanczos+accurate_rnd'
    return f'settb=expr=1/{FPS},setpts=N,{convert},format=yuv420p,setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709'

def mux(args,edit,manifest,dest):
    cmd=['ffmpeg','-loglevel','warning','-nostdin','-hide_banner','-y','-threads',str(args.threads),
         '-f','concat','-safe','1','-i',str(manifest)]
    audio = [path for path in (args.audio,args.score) if path]
    for path in audio:
        cmd+=['-ss',f'{edit.start:.9f}','-i',str(path)]
    # Explicit stream maps keep any cover artwork or extra data streams out.
    cmd+=['-map','0:v:0']
    for i in range(len(audio)):
        cmd+=['-map',f'{i+1}:a:0']
    cmd+=['-map_metadata','-1','-map_chapters','-1','-sn','-dn',
          '-metadata',f'title={args.title}','-metadata',f'comment={CREDITS}']
    if args.audio and args.music_credit:
        cmd+=['-metadata',f'composer={args.music_credit}']
    if args.master:
        cmd+=['-c:v','copy','-bsf:v','h264_metadata=colour_primaries=1:transfer_characteristics=1:matrix_coefficients=1:video_full_range_flag=0','-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-color_range','tv']
    else:
        marks=','.join(f'{f/FPS:.8f}' for f in edit.boundaries())
        cmd+=['-filter_threads',str(args.threads),'-vf',filters(args.width),
              '-r',str(FPS),'-fps_mode','cfr','-force_key_frames',marks,
              '-c:v','libx264','-threads',str(args.threads),'-profile:v','high','-preset',args.preset,
              '-crf',str(args.crf),'-tune','film','-video_track_timescale','24000',
              '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709',
              '-color_range','tv','-movflags','+faststart']
    for i,path in enumerate(audio):
        # Preserve the cue's exact sample count if it ends less than
        # half a frame after the picture. Don't pad an incomplete score.
        info=probe(path)
        available=float(info['format'].get('duration',0.))-edit.start
        if available<edit.duration-.5/FPS:
            raise ValueError('The supplied audio ends before the selected edit')
        t=available if abs(available-edit.duration)<=.5/FPS else edit.duration
        cmd+=[f'-filter:a:{i}',f'atrim=end={t:.9f},asetpts=PTS-STARTPTS']
        if len(audio)>1:
            label=('雨音と音楽 / Music and weather','音楽のみ / Music only')[i]
            cmd+=[f'-metadata:s:a:{i}',f'title={label}',f'-metadata:s:a:{i}',f'handler_name={label}',
                  f'-metadata:s:a:{i}','language=zxx',f'-disposition:a:{i}','default' if i==0 else '0']
    if audio:
        if args.master:
            cmd+=['-c:a','flac','-compression_level','8']
        else:
            cmd+=['-c:a','aac','-b:a','320k','-ac','2']
    cmd+=[str(dest)]
    sp.run(cmd,check=True)

def attach_cover(video,frame,threads):
    """Select one display frame and store it in MP4 cover metadata.

    Both passes copy the programme streams. The first exposure, sample
    count and all timestamps stay on the original cut.
    """
    directory=video.parent
    image=directory/'cover.png'
    target=directory/'covered.mp4'
    ff=['ffmpeg','-nostdin','-loglevel','error','-threads',str(threads)]
    # Only the selected frame is decoded to RGB. Its video-range BT.709
    # levels are expanded for a full-range PNG with no EXIF or source tags.
    sp.run([*ff,'-ss',f'{frame/FPS:.9f}','-i',str(video),'-map','0:v:0',
            '-map_metadata','-1','-frames:v','1','-vf',
            'scale=in_color_matrix=bt709:in_range=tv:out_range=full,format=rgb24',
            '-threads','1','-compression_level','6','-update','1',str(image)],check=True)
    sp.run([*ff,'-i',str(video),'-i',str(image),'-map','0:v:0','-map','0:a?',
            '-map','1:v:0','-map_metadata','0','-map_chapters','-1','-c','copy',
            '-disposition:v:1','attached_pic','-movflags','+faststart',
            '-video_track_timescale','24000',str(target)],check=True)
    embedded=sp.check_output([*ff,'-i',str(target),'-map','0:v:1','-c','copy',
                              '-f','image2pipe','-'])
    if embedded!=image.read_bytes():
        raise ValueError('Embedded artwork differs from the selected frame')
    return target

def main():
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('folder',type=Path)
    parser.add_argument('output',type=Path)
    parser.add_argument('--first',type=int,default=0)
    parser.add_argument('--last',type=int,default=TAKES-1)
    parser.add_argument('--audio',type=Path)
    parser.add_argument('--score',type=Path,help='Optional original music track selectable alongside --audio')
    parser.add_argument('--music-credit',default='')
    parser.add_argument('--cover-frame',type=int,help='Zero-based frame in this edit for the embedded PNG cover')
    parser.add_argument('--title',default='青時雨   /   Shinjuku Gyoen')
    parser.add_argument('--crf',type=int,default=14)
    parser.add_argument('--preset',default='slow')
    parser.add_argument('--threads',type=int,default=4)
    parser.add_argument('--width',type=int,default=0,help='Screening width in pixels, multiples of 32 give an even 16:9 image')
    parser.add_argument('--master',action='store_true',help='Matroska, video stream copy, optional FLAC')
    args=parser.parse_args()
    if args.threads<1 or args.threads>128 or args.width%32 or args.width<0 or not 0<=args.crf<=51:
        parser.error('Use 1 to 128 threads, a width divisible by 32, and CRF 0 to 51')
    suffix='.mkv' if args.master else '.mp4'
    if args.output.suffix.lower()!=suffix:
        parser.error(f'This mode writes a {suffix} file')
    if args.master and args.width:
        parser.error('A stream copy retains the input dimensions')
    edit=Edit(args.first,args.last)
    if args.cover_frame is not None and (args.master or not 0<=args.cover_frame<edit.frames):
        parser.error('Select a frame within the MP4 edit for the cover')
    for i in edit.ids:
        if (args.folder/f'{i:02}.mkv').resolve()==args.output.resolve():
            parser.error('The output would replace an input shot')
    if args.score and not args.audio:
        parser.error('--score adds an alternate track alongside --audio')
    if any(path and path.resolve()==args.output.resolve() for path in (args.audio,args.score)):
        parser.error('The output would replace the input audio')
    reference=edit.verify(args.folder)
    print('Verified source frames',edit.frames,reference,flush=True)
    args.output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.NamedTemporaryFile(mode='w',dir=args.folder,suffix='.ffconcat') as listing:
        listing.write(edit.manifest())
        listing.flush()
        with tempfile.TemporaryDirectory(dir=args.output.parent) as staging:
            final=Path(staging)/('garden'+suffix)
            mux(args,edit,Path(listing.name),final)
            if args.cover_frame is not None:
                final=attach_cover(final,args.cover_frame,args.threads)
            report=probe(final,True)
            streams=report['streams']
            count=1+bool(args.audio)+bool(args.score)+(args.cover_frame is not None)
            if len(streams)!=count or int(streams[0]['nb_read_frames'])!=edit.frames:
                raise ValueError(f'Unexpected output streams {streams}')
            if abs(float(report['format']['duration'])-edit.duration)>.045:
                raise ValueError('The ending differs from the timeline by more than a frame')
            final.replace(args.output)
            print(f'Wrote {args.output.name}. {edit.frames} frames in {edit.duration:.3f} s.')

if __name__=='__main__':
    main()
