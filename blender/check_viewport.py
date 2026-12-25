import bpy,sys,numpy as np,math
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'blender'))
from stream import xyz
if 'ame_garden_dxr' in sys.modules:
    import ame_garden_dxr as ag
else:
    import viewport_addon as ag
    ag.register()
    bpy.ops.wm.open_mainfile(filepath=str(root/'build/Ame-Garden-Viewport-205.blend'),load_ui=True,use_scripts=False)
s=bpy.context.scene
p=s.ame
print(ag.__file__,s.camera.name,p.shot,p.vp_level,flush=True)
assert s.render.engine==ag.AGEngine.bl_idname
assert s.camera['ag_take']==17 and p.shot=='17'
tracks=np.load(root/'build/viewport_tracks.npz')
def do(a,n=0):
    assert bpy.ops.ame.desk(action=a,value=n)=={'FINISHED'}
def check(i,f):
    cam=s.camera
    v=tracks[str(i)][f-1]
    mat=np.array(cam.matrix_world)
    assert np.max(np.abs(mat[:3,3]-xyz(v['position'])))<.0001,(i,f,mat[:3,3],v['position'])
    for k,n in enumerate(('right','up','back')):
        assert np.max(np.abs(mat[:3,k]-xyz(v[n])))<.0001,(i,f,n)
    assert abs(math.degrees(cam.data.angle_x)-v['fov'])<.001,(i,f,cam.data.angle_x,v['fov'])
    assert ag.current(s).shot==str(i) and ag.local_frame(s)==f
    assert not list(ag.issues(s)),list(ag.issues(s))
def count():
    bpy.context.view_layer.update()
    return sum(1 for x in bpy.context.evaluated_depsgraph_get().object_instances if x.is_instance)
settings=ag.snapshot(p)
print('start instances',count(),flush=True)
for level,step in [('OFF',0),('WOOD',0),('FAST',32),('MID',12),('HIGH',4),('USER',9)]:
    if level=='USER':p.vp_stride=9
    p.vp_level=level
    n=count()
    expected=sum((o['Plants']+step-1)//step for o in s.objects if 'ag_stride' in o) if step else 0
    print(level,n,expected,flush=True)
    assert n==expected
    assert ag.snapshot(p)==settings
p.vp_level='FAST'
p.vp_ground=False
assert 0<count()<2100
p.vp_ground=True
for i in range(24):
    do('shot',i)
    assert s.camera['ag_take']==i and s.frame_end==len(tracks[str(i)])
    for x in (0,50,100):
        do('jump',x)
        check(i,s.frame_current)
print('SHOTS_OK',flush=True)
do('film')
assert s.frame_end==4350 and s.camera['ag_take']==24
for i in range(24):
    for f in (1,len(tracks[str(i)])):
        s.frame_set(ag.CUTS[i]+f)
        check(i,f)
        assert all(o.hide_viewport==(ag.variant(i) not in o['ag_variant'].split()) for o in s.objects if 'ag_variant' in o)
print('FILM_OK',flush=True)
do('local')
do('duplicate')
assert p.custom and s.camera.get('ag_take') is None
check(23,s.frame_current)
print('DUPLICATE_OK',ag.pose(s),flush=True)
do('shot',0)
print('VISIBLE',sum(len(o.data.polygons) for o in s.objects if o.type=='MESH' and o.visible_get()),flush=True)
print('VIEWPORT_OK',flush=True)
