"""Exercise the two guard frames, seam points, byte identity and original validation."""
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import subprocess
import tempfile
import unittest
import stitch

def ticket(where, first, pixels, revision):
    w=64
    frames=[n.to_bytes(2,'little')*(w*w*9//16*3) for n in pixels]
    tag=Path(where)/f'clip-{revision}-{first}.mkv'
    raw=b''.join(frames)
    subprocess.run(['ffmpeg','-v','error','-nostdin','-f','rawvideo','-s','64x36',
                    '-pix_fmt','yuv444p10le','-i','pipe:0','-c:v','ffv1','-threads','1',
                    str(tag)],input=raw,check=True)
    ident=('field',revision,'ray','codec',revision,1,w,24,2)
    info=dict(task=dict(first=first,width=w,frames=len(frames)),parts=[
        dict(first=first,frames=len(frames),frame_hashes=[sha256(f).hexdigest() for f in frames],
             yuv444p10le_sha256=sha256(raw).hexdigest())])
    return ident,tag,info

class Patch(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        at=self.tmp.name
        self.entries=[ticket(at,5,[104,105,106,107],'old'),ticket(at,9,[108,109,110],'old')]
        self.patch=ticket(at,6,[105,566,567,568,109],'revised')

    def cut(self):
        out=BytesIO()
        plan=stitch.splice_plan(self.entries,self.patch)
        stitch.splice(self.entries,self.patch,plan,out)
        return [int.from_bytes(out.getvalue()[q:q+2],'little') for q in range(0,len(out.getvalue()),64*36*6)]

    def test_spans_two_takes(self):
        self.assertEqual(self.cut(),[104,105,566,567,568,109,110])

    def test_missing_handle(self):
        self.patch[2]['parts'][0]['frame_hashes'][0]='0'*64
        with self.assertRaisesRegex(ValueError,'RGB witness'):
            self.cut()

    def test_wrong_exposure(self):
        self.patch=(self.patch[0][:-2]+(23,2),*self.patch[1:])
        with self.assertRaisesRegex(ValueError,'settings'):
            self.cut()

    def test_false_witness(self):
        _,f,_=ticket(self.tmp.name,6,[105,566,567,568,106],'bad')
        self.patch=(self.patch[0],f,self.patch[2])
        with self.assertRaisesRegex(ValueError,'YUV witness'):
            self.cut()

    def test_bad_replaced_block(self):
        self.entries[0][2]['parts'][0]['yuv444p10le_sha256']='a'*64
        with self.assertRaisesRegex(ValueError,'digest'):
            self.cut()

    def test_bad_patch(self):
        self.patch[2]['parts'][0]['yuv444p10le_sha256']='f'*64
        with self.assertRaisesRegex(ValueError,'digest'):
            self.cut()

if __name__=='__main__':
    unittest.main()
