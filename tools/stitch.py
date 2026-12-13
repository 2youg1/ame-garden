#!/usr/bin/env python3
"""Recheck accepted 10-bit blocks in cut order and write an editing intermediate."""
import argparse
from contextlib import closing
import hashlib
import json
from pathlib import Path
import re
import subprocess as sp
import tempfile

from timeline import CUTS, FPS
from receive_render import require, sha
from render_shots import verify


def inputs(paths, complete=True):
    entries = []
    for path in paths:
        require(re.fullmatch('take-[a-f0-9]{20}', path.stem), 'Expected a ticket file name')
        require(path.is_file() and not path.is_symlink(), 'Missing master file')
        report = json.loads(path.with_suffix('.report.json').read_bytes())
        cfg = report['task']
        encoded = json.dumps(cfg, sort_keys=True, separators=(',', ':')).encode()
        key = 'take-' + hashlib.sha256(encoded).hexdigest()[:20]
        require(key == report['ticket'] == path.stem, 'Ticket does not match its master')
        identity = tuple(report[k] for k in ('field', 'renderer', 'embree', 'encoder'))
        identity += tuple(cfg[k] for k in ('version', 'shot', 'width', 'samples', 'quality'))
        identity += (report.get('timber'),)
        require(all(identity == entry[0] for entry in entries), 'Mismatched build or render settings')
        entries.append((identity, path, report))
    entries.sort(key=lambda e: e[2]['task']['first'])
    task = entries[0][2]['task']
    shot, width = task['shot'], task['width']
    require(0 <= shot < len(CUTS)-1 and width in (640,768,960,1280,1920), 'Bad take')
    first, last = 0, CUTS[shot+1] - CUTS[shot]
    if not complete:
        first = task['first']
        final = entries[-1][2]['task']
        last = final['first'] + final['frames']
        require(0 <= first < last <= CUTS[shot+1]-CUTS[shot], 'Off the timeline')
    i = first
    for _, path, report in entries:
        cfg = report['task']
        require(i == cfg['first'], f'Gap or overlap at {i}')
        for part in report['parts']:
            require(i == part['first'] and 1 <= part['frames'] <= 12, 'Non-contiguous blocks')
            require(len(part['frame_hashes']) == part['frames'] and len(part['yuv444p10le_sha256'])==64,
                    'Missing frame or block digest')
            i += part['frames']
        require(i == cfg['first'] + cfg['frames'], 'Partial batch')
    require(i == last, f'Take {shot} ends at {i}, expected {last}')
    return entries, width, first, last


def pictures(path, report):
    """Read one native frame at a time. Exhaust the iterator to validate the last digest."""
    width = report['task']['width']
    stride = width * (width * 9 // 16) * 6
    command = ['ffmpeg','-nostdin','-v','error','-xerror','-threads','2','-i',str(path),
               '-map','0:v:0','-fps_mode','passthrough','-pix_fmt','yuv444p10le',
               '-threads:v','1','-f','rawvideo','pipe:1']
    with sp.Popen(command, stdout=sp.PIPE) as proc:
        with proc.stdout:
            for part in report['parts']:
                h = hashlib.sha256()
                for _ in range(part['frames']):
                    data = proc.stdout.read(stride)
                    require(len(data) == stride, 'Unexpected end of decoded picture')
                    h.update(data)
                    yield data
                require(h.hexdigest() == part['yuv444p10le_sha256'], 'Picture digest mismatch')
            require(not proc.stdout.read(1), 'Extra frame')
        require(proc.wait() == 0, 'Decode error')
    print(f"Verified {path.stem}: {report['task']['frames']} frames",flush=True)


def decoded(path, report, encoder):
    with closing(pictures(path, report)) as data:
        for frame in data:
            if encoder is not None:
                encoder.write(frame)


def splice_plan(entries, patch):
    """Allow a renderer revision only between two identical witness pictures."""
    first = entries[0][2]['task']['first']
    stop = entries[-1][2]['task']
    last = stop['first'] + stop['frames']
    build, source, change = patch
    before = entries[0][0]
    # Asset bundle, ray kernel, encoder, shot, width, sampling and quality
    # must agree. Renderer and build tag can change.
    require(before[0:1]+before[2:4]+before[5:] == build[0:1]+build[2:4]+build[5:],
            'Replacement does not match scene and render settings')
    left = change['task']['first']
    right = left + change['task']['frames'] - 1
    require(first <= left < right < last and right-left > 1, 'Invalid witness range')

    def hashes(reports):
        return [v for r in reports for p in r['parts'] for v in p['frame_hashes']]

    old = hashes(r for _, _, r in entries)
    new = hashes([change])
    for i in (left, right):
        require(old[i-first] == new[i-left], f'RGB witness at frame {i} differs')
    return {'ticket': source.stem, 'first': left+1, 'stop': right, 'witness': [left, right]}


def splice(entries, patch, plan, encoder):
    left, right = plan['witness']
    with closing(pictures(patch[1], patch[2])) as replacements:
        for _, path, report in entries:
            with closing(pictures(path, report)) as original:
                for i, value in enumerate(original, report['task']['first']):
                    if left <= i <= right:
                        updated = next(replacements)
                        if i in (left, right):
                            require(value == updated, f'YUV witness at frame {i} differs')
                        else:
                            value = updated
                    encoder.write(value)
        require(next(replacements, None) is None, 'Unexpected extra replacement frame')


def remux(entries, pending, width, count):
    """Join the native encoder's closed GOPs without a second quantisation.

    Fragments are IDR-started, have no B pictures and use constant FPS.
    Rebuild the *entire* time axis from the display index. Concatenating
    rounded MKV durations would accumulate subframe drift at the splices.
    Verify the decoded 10-bit planes against each original block digest.
    """
    stamp = f"setts=pts=N*1000/{FPS}:dts=N*1000/{FPS}:duration=1000/{FPS}:time_base=1/1000"
    cmd = ['ffmpeg','-nostdin','-v','error','-xerror','-f','h264','-framerate',str(FPS),
           '-i','pipe:0','-an','-c:v','copy','-bsf:v',stamp,str(pending)]
    parts = []
    with sp.Popen(cmd, stdin=sp.PIPE) as mux:
        with mux.stdin:
            for _, path, report in entries:
                sp.run(['ffmpeg','-nostdin','-v','error','-xerror','-i',str(path),
                        '-map','0:v:0','-c:v','copy','-bsf:v','h264_mp4toannexb',
                        '-f','h264','pipe:1'],stdout=mux.stdin,check=True)
                parts.extend(report['parts'])
        require(mux.wait()==0, 'Remux failed')
    info=json.loads(sp.check_output(['ffprobe','-v','error','-select_streams','v:0',
         '-show_entries','stream=has_b_frames,time_base:packet=pts','-of','json',str(pending)]))
    require(info['streams']==[{'has_b_frames':0,'time_base':'1/1000'}],
            'Expected a native batch with no B frames and millisecond timestamps')
    stamps=[p['pts'] for p in info['packets']]
    require(len(stamps)==count and all(abs(t*FPS-i*1000)*2<=FPS for i,t in enumerate(stamps)),
            'Unexpected packet count or timing')
    decoded(pending, {'task':{'width':width,'frames':count},'parts':parts}, None)


def run(a):
    entries, width, first, last = inputs(a.input, not a.selection)
    patch = plan = None
    if a.patch:
        require(not a.copy, 'A patch needs a fresh encode')
        patch = inputs([a.patch], complete=False)[0][0]
        plan = splice_plan(entries, patch)
    out = a.output
    sources = {e[1].resolve() for e in entries}
    if patch:
        sources.add(a.patch.resolve())
    require(out.suffix == '.mkv' and out.resolve() not in sources,
            'Use a separate Matroska destination')
    out.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        pending = Path(tmp)/out.name
        if a.copy:
            remux(entries,pending,width,last-first)
        else:
            cmd=['ffmpeg','-v','error','-nostdin','-f','rawvideo','-s',f'{width}x{width*9//16}',
                 '-pix_fmt','yuv444p10le','-framerate',str(FPS),'-i','pipe:0','-an','-filter_threads','1','-vf','setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=tv','-c:v','libx264',
                 '-threads',str(a.threads),'-g',str(FPS),'-crf',str(a.crf),'-preset','medium',
                 '-color_range','tv','-colorspace','bt709','-color_primaries','bt709','-color_trc','bt709',
                 '-pix_fmt','yuv444p10le',str(pending)]
            with sp.Popen(cmd,stdin=sp.PIPE) as proc:
                with proc.stdin:
                    if patch:
                        splice(entries,patch,plan,proc.stdin)
                    else:
                        for _, path, report in entries:
                            decoded(path,report,proc.stdin)
                require(proc.wait()==0,'Intermediate encode failed')
        verify(pending,last-first,width)
        digest=sha(pending)
        pending.replace(out)
        print(json.dumps({**({'patch':plan} if plan else {}),
                          'frames':last-first,'first':first,'sha256':digest,'file':out.name,
                          'crf':None if a.copy else a.crf,'mode':'copy' if a.copy else 'encode','source':[r['ticket'] for _,_,r in entries]}))


if __name__ == '__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('input',nargs='+',type=Path)
    p.add_argument('-o','--output',type=Path,required=True)
    p.add_argument('--selection',action='store_true',help='An excerpt only, still contiguous')
    p.add_argument('--patch',type=Path,help='Use the interior of one revised take with matching first and last frames')
    options=p.add_mutually_exclusive_group()
    options.add_argument('--copy',action='store_true',
        help='keep native 10-bit planes exactly, verify every decoded block and timestamp')
    options.add_argument('--crf',type=int,default=9,choices=range(0,19))
    p.add_argument('--threads',type=int,default=3,choices=range(1,17))
    run(p.parse_args())
