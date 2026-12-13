"""Rebuild animated iris tissue and topology-changing water in Blender.

Each continuous interval of fixed connectivity gets a single mesh and
absolute, linear shape keys. Visibility cuts at the exact first exposure
of the replacement surface. No dependencies on a ply reader, cache
modifier, driver namespace or frame-change callback in the saved file.
"""
from dataclasses import dataclass
from pathlib import Path
import mmap
import numpy as np
from stream import Module, Scene, MATERIAL, K, xyz

@dataclass
class Segment:
    first: int
    data: Module
    poses: list

    @property
    def last(self):
        return self.first+len(self.poses)-1

    @property
    def name(self):
        return f'{self.data.name}   ·   {self.first:03d}'

class Motion:
    read_u32 = Scene.read_u32
    array = Scene.array

    def __init__(self,path):
        with Path(path).open('rb') as fp:
            self.file=mmap.mmap(fp.fileno(),0,access=mmap.ACCESS_READ)
        if self.file.read(8)!=b'AMEMOT01':
            raise ValueError('Unsupported deformation version')
        self.shot,self.count=self.read_u32(2)
        if self.shot!=5 or not 1<=self.count<=2000:
            raise ValueError('Invalid iris take')
        self.segments=[]
        active={}
        for n in range(1,self.count+1):
            size,=self.read_u32(1)
            if not 7<=size<=9: raise ValueError('Unexpected number of animated layers')
            present=set()
            for j in range(size):
                length,=self.read_u32(1)
                name=self.file.read(length).decode('utf-8')
                fresh,nv,nf=self.read_u32(3)
                if not name.startswith('Shore/05.') or name in present or not nv or not nf or fresh>1:
                    raise ValueError('Invalid animation record')
                present.add(name)
                p=self.array('<f4',nv,3)
                if not np.isfinite(p).all():raise ValueError('Non-finite animation coordinates')
                if fresh:
                    attr=self.array('<f4',nv,7)
                    faces=self.array('<i4',nf,3)
                    mat=self.array(MATERIAL,nf)
                    if faces.min()<0 or faces.max()>=nv or not np.isfinite(attr).all():raise ValueError('Invalid changing surface')
                    if not np.isin(mat['kind'],[K['IRIS'],K['DEW']]).all():raise ValueError('Unexpected iris material')
                    data=Module(name,p,None,attr,faces,mat,(),(),())
                    segment=Segment(n,data,[p])
                    self.segments.append(segment)
                    active[name]=segment
                else:
                    seg=active[name]
                    if seg.last+1!=n or len(seg.data.p)!=nv or len(seg.data.faces)!=nf:
                        raise ValueError('Mismatched topology or gap in the sequence')
                    seg.poses.append(p)
        if self.file.tell()!=len(self.file):raise ValueError('Unexpected motion trailer')

def interval(action,path,points,mode):
    fc=action.fcurves.new(data_path=path)
    for f,value in points:
        k=fc.keyframe_points.insert(f,value,options={'FAST'})
        k.interpolation=mode
    fc.update()
    return fc

def install(scene,source,surfaces,path):
    import bpy
    from geometry import mesh_module,as_buffer
    from cinematography import animate
    motion=Motion(path)
    if source.shot!=motion.shot or len(source.tracks[source.shot])!=motion.count:
        raise ValueError('The .moves sequence must match the active flower take')
    scene['Iris segments']=len(motion.segments)
    scene['Iris samples']=sum(len(m.poses) for m in motion.segments)
    guide=bpy.data.texts.new('IRIS   •   exposure keys')
    guide.write("""HANASHŌBU     /     Iris ensata

All three mobile falls, their beads, the two impact patches, and
the pendant, thread and remnant at the lip move on this timeline.
The scene holds a complete sequence of editable meshes in layer 05.
No external playback cache is required.

Stable intervals have absolute linear shape keys. Where a water
surface changes connectivity a visibility cut exchanges the mesh.
Frame numbers here start at 1. Use the shape key evaluation time
to inspect an interval. At a topology cut, enable only one surface.
The source renders its own sub-frame sampling. These meshes
correspond to the centre of each exposure at 24 frames per second.

FRAMES        TRIANGLES        MODEL
""")
    for segment in motion.segments:
        n=len(segment.poses)
        first,last=segment.first,segment.last
        obj=mesh_module(segment.data,surfaces,None,None,custom_normals=(n==1))
        obj.name=segment.name.partition('/')[2]
        obj['First iris frame']=first
        obj['Last iris frame']=last
        obj.data.name=obj.name
        if n>1:
            base=obj.shape_key_add(name=f'{first:03d}   /   Basis',from_mix=False)
            keys=obj.data.shape_keys
            keys.name='Iris   /   '+obj.name
            keys.use_relative=False
            base.interpolation='KEY_LINEAR'
            origin=np.array(obj.location,dtype=np.float32)
            for f,pose in enumerate(segment.poses[1:],first+1):
                block=obj.shape_key_add(name=f'{f:03d}   /   Exposure',from_mix=False)
                block.interpolation='KEY_LINEAR'
                block.data.foreach_set('co',as_buffer(xyz(pose)-origin))
            action=animate(keys,'Exposure   /   '+obj.name)
            interval(action,'eval_time',((first,base.frame),(last,block.frame)),'LINEAR')
        if first>1 or last<motion.count:
            action=animate(obj,'Cut   /   '+obj.name)
            points=([(1,1.)] if first>1 else [])+[(first,0.)]
            if last<motion.count:points.append((last+1,1.))
            for prop in ('hide_viewport','hide_render'):
                interval(action,prop,points,'CONSTANT').update_autoflags(obj)
        guide.write(f'{first:3} – {last:3}     {len(segment.data.faces):9,}        {obj.name}\n')
    print(f"Iris motion: {scene['Iris samples']} sampled meshes on {len(motion.segments)} editable objects",flush=True)
