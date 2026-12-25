from pathlib import Path
import sys, bpy, numpy as np, types, time
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'blender'))
import viewport_addon as ag, geometry as geo, cinematography as cine
from stream import Scene,xyz,K,INSERTS
ag.register()
build=root/'build'
if (build/'Ame-Garden-Viewport-205.blend').exists():
    raise FileExistsError('Move the existing viewport .blend first')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(build/'Pavilion.glb'))
bpy.ops.object.select_all(action='DESELECT')
s=bpy.context.scene
s.render.engine=ag.AGEngine.bl_idname
s['ag_studio']=2
ag.setup(s)
s.ame.assets='lean'
s.render.filepath='//frames/shot_17/garden_####'
s.render.use_overwrite=False
s.render.image_settings.file_format='PNG'
s.render.image_settings.color_depth='16'
for ob in list(s.objects):
    if ob.type=='CAMERA':bpy.data.objects.remove(ob,do_unlink=True)
s.timeline_markers.clear()
s.frame_start=1
src=Scene(build/'viewport.scene')
shots=[Scene(build/f'vp{i}.scene') for i in range(24)]
src.tracks={i:v.tracks[i] for i,v in enumerate(shots)}
np.savez(build/'viewport_tracks.npz',**{str(i):t for i,t in src.tracks.items()})
cine.cameras(s,src)
cine.TAKES+=('Full film',)
all_frames=np.concatenate(list(src.tracks.values()))
INSERTS[24]=tuple(ag.CUTS[1:-1])+tuple(ag.CUTS[5]+x for x in INSERTS[5])
cine.cameras(s,types.SimpleNamespace(tracks={24:all_frames},shot=24,frame=0))
s.timeline_markers.clear()
for ob in s.objects:
    if ob.type!='CAMERA':continue
    i=ob['Take']
    ob['ag_take']=i
    ob.name='原片 · '+(f'{i:02} {ag.NAMES[i]}' if i<24 else '全片 4350')
    ob.data.clip_start=.00052 if i==24 else ob.data.clip_start
    ob.hide_set(False)
    ob.hide_select=True
    ob.hide_render=True
    ob.data.display_size=.04
    ob.data.passepartout_alpha=.92
print('CAMERAS',len(all_frames),flush=True)
bundle=geo.scattering()
# Keep the same bounded instance selection in both dependency graphs.
tree=bundle[0]
gate=next(n for n in tree.nodes if n.bl_idname=='FunctionNodeBooleanMath')
tree.links.remove(gate.inputs[1].links[0])
gate.inputs[1].default_value=True
gate.label='Viewport instance budget'
tree.name='雨庭 · 植被实例间隔'
wood_ids=[K[k] for k in ['BARK','BRANCH','TWIG','WOOD','HEARTWOOD','ENDGRAIN']]
def add(m,group,tag='',kind='hero',filter_faces=None):
    faces=m.faces
    p=m.p
    colors=m.mat['rgb']
    ids=m.mat['kind']
    if filter_faces is not None:
        if not np.any(filter_faces):return
        faces=faces[filter_faces]
        colors=colors[filter_faces]
        ids=ids[filter_faces]
        used,idx=np.unique(faces.ravel(),return_inverse=True)
        p=p[used]
        faces=idx.reshape(-1,3)
    name=m.name.split('/',1)[-1]
    me=geo.mesh(name,xyz(p),faces)
    rgb=np.clip(colors,.0,1.).copy()
    bark=np.isin(ids,wood_ids)
    rgb[bark]=np.array([.19,.101,.049])*.75+rgb[bark]*.25
    if group not in ('Shore','Pond','Reeds','Azumaya'):
        rgb[~bark]=np.clip(rgb[~bark]*.52+np.array([.044,.15,.025]),0,.95)
    geo.colour(me,'Garden',np.repeat(rgb,3,axis=0),domain='CORNER',precision='BYTE_COLOR')
    me.color_attributes.active_color_index=0
    if m.is_instanced:
        spec=geo.link('Library',name,me)
        spec.hide_render=True
        obj=geo.scatter_module(bundle,m,spec)
        obj['ag_stride']=bundle[2]
    else:obj=geo.link(group,name,me)
    obj['ag_layer']=kind
    if tag:obj['ag_variant']=tag
    obj.hide_render=True
    obj['ag_source']=m.name
    return obj

for m in src:
    group=m.name.split('/')[0]
    if m.is_instanced:
        add(m,group,kind='canopy' if group=='Canopy' else 'garden')
    elif group=='Trees':
        mask=np.isin(m.mat['kind'],wood_ids)
        add(m,group,kind='wood',filter_faces=mask)
        add(m,group,filter_faces=~mask)
    elif group=='Acer':
        if not m.name.startswith('Acer/02'):add(m,group,'base sky')
    elif group=='Garden':
        add(m,group,kind='hero' if 'maple' in m.name else 'garden')
    elif m.name.startswith(('Shore/04','Shore/05.a','Azumaya/07','Azumaya/09','Reeds/01','Pond/02')):
        add(m,group)
print('BASE',len(s.objects),flush=True)
for i,key in [(0,'opening'),(1,'drop'),(16,'after'),(20,'sky'),(23,'end')]:
    layers=list(shots[i])
    if i==0:layers=layers[7:] # non-overlapping arbour ranges plus the primary maple
    for m in layers:
        add(m,m.name.split('/')[0],key)
    print('VARIANT',i,len(s.objects),flush=True)
s.ame.vp_level='FAST'
s.ame.desk='SHOT'
s.ame.custom=False
s.ame.shot='17'
ag.sync_cut(s,90)
ag.show_trees(s)
s.sync_mode='FRAME_DROP'
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':
            a=area.spaces.active
            a.shading.type='SOLID'
            a.shading.color_type='VERTEX'
            a.shading.light='STUDIO'
            a.overlay.show_overlays=False
            a.camera=s.camera
            a.clip_start=.001
            a.clip_end=500
            a.region_3d.view_perspective='CAMERA'
            a.region_3d.view_camera_zoom=10
            a.region_3d.view_camera_offset=(0,0)
            a.show_region_ui=False
        if area.type=='PROPERTIES':area.spaces.active.context='RENDER'
bpy.context.view_layer.update()
print('BASE CAMERA',s.camera.name,flush=True)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(build/'Ame-Garden-Viewport-205.blend'),compress=True,relative_remap=False)
print('VIEWPORT_BUILT',flush=True)
ag.unregister()
