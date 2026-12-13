"""Reopen a saved garden and compare camera, lighting and geometry with its source."""
from pathlib import Path
import sys
import argparse
import json

sys.path.insert(0,str(Path(__file__).resolve().parent))
import numpy as np
import bpy
from stream import Scene, xyz


def compare(scene,data):
    report={}
    linked=[im for im in bpy.data.images if im.source=='FILE' and not im.packed_file]
    if linked:
        raise ValueError(f'Missing image pack {linked[0].name}')
    images=[im for im in bpy.data.images if im.source=='FILE' and im.packed_file]
    if len(images)!=scene['Image maps'] or not images:
        raise ValueError('Incorrect number of maps')
    report['packed_maps']=len(images)
    for im in images:
        if im.size[0]!=2048 or im.size[1]!=2048:
            raise ValueError(f'Invalid image dimensions in {im.name}')
        if not im.filepath.startswith('//'):
            raise ValueError('An absolute texture link remains')
    report['cameras']=len([o for o in scene.objects if o.type=='CAMERA'])
    if report['cameras']!=len(data.tracks):
        raise ValueError('Missing camera track')
    report['source_faces']=int(sum(len(ob.data.polygons) for ob in scene.objects if ob.type=='MESH'))
    report['instanced_plants']=int(sum(ob.get('Plants',0) for ob in scene.objects))
    report['projected_faces']=report['source_faces']+sum((ob['Plants']-1)*ob['Triangles per specimen'] for ob in scene.objects if 'Plants' in ob)
    report['survey_points']=int(sum(len(ob.data.vertices) for ob in scene.objects if 'Origin in metres' in ob))
    report['shape_key_objects']=len([ob for ob in scene.objects if ob.type=='MESH' and ob.data.shape_keys])
    report['viewport_instances']=0
    report['airborne']=0
    for instance in bpy.context.evaluated_depsgraph_get().object_instances:
        if not instance.is_instance:
            continue
        if 'Particles' in instance.parent:
            report['airborne']+=1
        if 'Plants' in instance.parent:
            report['viewport_instances']+=1
    if report['airborne']!=scene.get('Airborne particles',0):
        raise ValueError('Mismatched particle population')
    if report['instanced_plants'] and not report['viewport_instances']:
        raise ValueError('Empty vegetation layer')
    for item in scene.objects:
        if item.type=='MESH' and 'Plants' in item:
            if len(item.modifiers)!=1 or not item.modifiers[0].show_render:
                raise ValueError('Incomplete render population')
    camera=scene.camera
    take=data.tracks[data.shot]
    if scene.frame_end!=len(take) or int(scene.render.fps)!=24:
        raise ValueError('Incorrect camera duration')
    worst=np.zeros(5)
    for f in sorted({0,len(take)//2,data.frame,len(take)-1}):
        scene.frame_set(f+1)
        ref=take[f]
        cd=camera.data
        pose=np.asarray(camera.matrix_world)
        axes=np.stack(tuple(xyz(ref[k]) for k in ('right','up','back')),axis=-1)
        current=[abs(pose[:3,3]-xyz(ref['position'])).max(),
                 abs(pose[:3,:3]-axes).max(),
                 abs(cd.dof.focus_distance-ref['focus']),
                 abs(np.rad2deg(cd.angle_x)-ref['fov']),0.]
        for ob in scene.objects:
            if ob.type=='MESH' and ob.data.shape_keys:
                if 'First iris frame' in ob:
                    keys=ob.data.shape_keys
                    if keys.use_relative or not keys.animation_data or not keys.animation_data.action:
                        raise ValueError('Missing absolute iris animation')
                    start,end=ob['First iris frame'],ob['Last iris frame']
                    if start<=f+1<=end:
                        target=keys.key_blocks[f+1-start].frame
                        action=keys.animation_data.action
                        actual=action.fcurves.find('eval_time').evaluate(f+1)
                        if abs(target-actual)>.01:
                            raise ValueError(f'Wrong absolute key time in {ob.name}, exposure {f+1}, expected {target} got {actual}')
                    continue
                key=ob.data.shape_keys.key_blocks['Breeze']
                current[-1]=max(current[-1],abs(key.value-ref['wind']))
        worst=np.maximum(worst,current)
    scene.frame_set(data.frame+1)
    report['errors']=dict(zip(('location_m','matrix','focus_m','fov_deg','breeze'),worst.tolist()))
    if worst.max()>.0005:
        raise ValueError('Take no longer matches the camera export. '+json.dumps(report))
    return report

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('data',type=Path)
    ap.add_argument('--log',type=Path)
    args=ap.parse_args(sys.argv[sys.argv.index('--')+1:])
    report=compare(bpy.context.scene,Scene(args.data))
    payload=json.dumps(report,indent=2)
    print(payload)
    if args.log:
        args.log.write_text(payload+'\n')

if __name__=='__main__':
    main()
