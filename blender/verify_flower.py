"""Check every stored iris exposure against a reopened Blender animation."""
from pathlib import Path
import argparse
import sys
import json

sys.path.insert(0,str(Path(__file__).resolve().parent))
import bpy
import numpy as np
from stream import xyz
from flower_motion import Motion
from geometry import align_faces


def check(scene, motion):
    if scene['Take']!=motion.shot or scene.frame_end!=motion.count or scene.frame_start!=1:
        raise ValueError('Wrong scene range')
    meshes={o.name:o for o in scene.objects if 'First iris frame' in o}
    if len(meshes)!=len(motion.segments) or len(meshes)!=scene['Iris segments']:
        raise ValueError('Wrong number of iris objects')
    if bpy.data.libraries or bpy.data.cache_files:
        raise ValueError('Unexpected external dependencies')
    if [o for o in scene.objects if o.get('Film layer','').startswith('Shore/05.') and o.name not in meshes]:
        raise ValueError('Additional static iris actor')
    pairs=[]
    shape_count=0
    for seg in motion.segments:
        obj=meshes[seg.name.partition('/')[2]]
        if obj['First iris frame']!=seg.first or obj['Last iris frame']!=seg.last:
            raise ValueError('Unmatched interval in '+obj.name)
        if len(seg.poses)>1:
            if not obj.data.shape_keys or obj.data.shape_keys.use_relative or len(obj.data.shape_keys.key_blocks)!=len(seg.poses):
                raise ValueError('Missing absolute keys in '+obj.name)
            shape_count+=len(seg.poses)
        indices=np.empty(len(obj.data.loops),np.int32)
        obj.data.loops.foreach_get('vertex_index',indices)
        if not np.array_equal(indices.reshape(-1,3),align_faces(seg.data)):
            raise ValueError('Triangle correspondence failure in '+obj.name)
        pairs.append((seg,obj))
    error=0.
    worst=None
    total=0
    exposures=0
    counts=[]
    for f in range(1,motion.count+1):
        scene.frame_set(f)
        dep=bpy.context.evaluated_depsgraph_get()
        names=set()
        for seg,obj in pairs:
            visible=seg.first<=f<=seg.last
            if obj.hide_render==visible or obj.hide_viewport==visible:
                raise ValueError(f'Exposure visibility mismatch on {obj.name}, f{f}')
            if not visible:continue
            if seg.data.name in names:raise ValueError(f'Two poses of {seg.data.name} at f{f}')
            names.add(seg.data.name)
            ob=obj.evaluated_get(dep)
            coords=np.empty((len(ob.data.vertices),3),np.float32)
            ob.data.vertices.foreach_get('co',coords.ravel())
            world=np.asarray(ob.matrix_world,dtype=np.float64)
            if not np.array_equal(world[:3,:3],np.eye(3)):raise ValueError('Unexpected root transform')
            target=xyz(seg.poses[f-seg.first])
            d=np.linalg.norm(coords+(world[:3,3]-target),axis=1)
            maximum=float(d.max())
            if not np.isfinite(maximum) or maximum>1.3e-6:
                raise ValueError(f'Error {maximum} m in {obj.name}, f{f}')
            if maximum>error: error=maximum;worst=[obj.name,f]
            total+=len(coords)
            exposures+=1
        counts.append(len(names))
        if f%24==0: print(f'Tested {f} frames and {total:,} vertices',flush=True)
    if exposures!=scene['Iris samples']:raise ValueError('Lost exposures')
    return {'frames':motion.count,'meshes':len(meshes),'absolute_keys':shape_count,
            'active_layers':[min(counts),max(counts)],'poses':exposures,'vertex_samples':total,
            'worst_micrometres':error*1e6,'where':worst}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('motion',type=Path)
    parser.add_argument('--log',type=Path)
    args=parser.parse_args(sys.argv[sys.argv.index('--')+1:])
    stats=check(bpy.context.scene,Motion(args.motion))
    encoded=json.dumps(stats,ensure_ascii=False,indent=2)
    if args.log: args.log.write_text(encoded+'\n','utf8')
    print(encoded)
