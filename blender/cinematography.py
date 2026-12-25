"""Camera moves, animated light and wind, and reflections at the pond surface."""
import math
import numpy as np
import bpy
from mathutils import Matrix,Vector
from stream import xyz, INSERTS
from geometry import link, group, mesh
from nodes import Graph
from freshwater import water_nodes

TAKES = (
    'Acer palmatum','At the margin','Release','On the path','Crossing',
    'Hanashōbu','Paired samaras','Shelter','From the bench','Kōhaku','Current',
    'Cloudburst','The eaves','Copper','Over the sill','Shallows','After rain',
    'The far bank','A fallen corolla','Bluetail','June','First snow','Footsteps','Reprise'
)

def curves(action):
    if hasattr(action,'fcurves'):
        return action.fcurves
    if not action.layers:
        action.layers.new('Animation').strips.new(type='KEYFRAME')
    return action.layers[0].strips[0].channelbag(action.slots[0],ensure=True).fcurves

def channel(action,path,values,group_name=''):
    array=np.asarray(values,dtype=np.float32)
    if array.ndim==1:
        array=array[:,None]
    times=np.arange(1,len(array)+1,dtype=np.float32)
    for index,column in enumerate(array.T):
        group_key='action_group' if hasattr(action,'fcurves') else 'group_name'
        fc=curves(action).new(data_path=path,index=index,**{group_key:group_name})
        # Save only the endpoints when a property is constant over a shot.
        co=np.column_stack((times,column))
        if len(co)>2 and np.ptp(column)<1.e-8:
            co=co[[0,-1]]
        fc.keyframe_points.add(len(co))
        fc.keyframe_points.foreach_set('co',co.ravel())
        for pt in fc.keyframe_points:
            pt.interpolation='LINEAR'
        fc.update()

def animate(obj,name):
    action=bpy.data.actions.new(name)
    data=obj.animation_data_create()
    if not hasattr(action,'fcurves'):
        action.slots.new(obj.id_type,obj.name)
    data.action=action
    if not hasattr(action,'fcurves'):
        data.action_slot=action.slots[0]
    return action

def wind_action(take):
    action=bpy.data.actions.new('Breeze   /   foliage displacement')
    if hasattr(action,'fcurves'):
        action.id_root='KEY'
    else:
        action.slots.new('KEY','Breeze')
    channel(action,'key_blocks["Breeze"].value',take['wind'],'Foliage')
    return action

def quaternions(values):
    result=[]
    for r in values:
        if result and result[-1].dot(r)<0:
            r.negate()
        result.append(r)
    return np.array(result,dtype=np.float32)

def cameras(scene,source):
    for id,take in source.tracks.items():
        title=f'{id:02d}  /  {TAKES[id]}'
        d=bpy.data.cameras.new(title)
        obj=link('Camera',title,d)
        obj.rotation_mode='QUATERNION'
        obj.hide_render=True
        if id!=source.shot:
            obj.hide_set(True)
        else:
            scene.camera=obj
        d.clip_start=.00052 if id in (0,1,2,3,5,6,9,10,12,13,14,15,16,18,19,23) else .015
        d.clip_end=326.
        d.sensor_fit='HORIZONTAL'
        d.sensor_width=36.
        d.display_size=.063 if id in (0,1,2,3,5,6,13,16,18,19) else .36
        d.passepartout_alpha=1.
        d.dof.use_dof=True
        d.dof.aperture_blades=9
        d.dof.aperture_rotation=math.radians(8)
        a=animate(obj,'Dolly   /   '+title)
        channel(a,'location',xyz(take['position']),'Lens carriage')
        transforms=np.stack(tuple(xyz(take[k]) for k in ('right','up','back')),axis=-1)
        r=quaternions(Matrix(mat).to_quaternion() for mat in transforms)
        channel(a,'rotation_quaternion',r,'Lens carriage')
        f=animate(d,'Optics   /   '+title)
        length=18./np.tan(np.deg2rad(take['fov'])*.5)
        channel(f,'lens',length,'35 mm equivalent')
        channel(f,'dof.focus_distance',take['focus'],'Focus')
        channel(f,'dof.aperture_fstop',np.clip(length/np.maximum(.00001,2000.*take['iris']),.1,128.),'Aperture')
        # Local frame j, counted from zero, cuts away immediately after
        # Blender frame j. Keep the previous lens through that exposure.
        changes = INSERTS.get(id, ())
        if changes:
            obj['Cut frames'] = [j+1 for j in changes]
            for action in (a, f):
                for fc in curves(action):
                    for point in fc.keyframe_points:
                        if int(point.co[0]) in changes:
                            point.interpolation='CONSTANT'
            if id == source.shot:
                for j, label in zip(changes, ('Impact', 'Suspended drop')):
                    scene.timeline_markers.new(label, frame=j+1)
        obj['Take']=id
        obj['Local frame span']=(1,len(take))
        obj['Negative format']='36 × 20.25 mm'
        obj['Source exposure']=source.frame+1 if id==source.shot else 0
    scene.frame_start=1
    scene.frame_end=len(source.tracks[source.shot])
    scene.timeline_markers.new('Exposure   /   '+TAKES[source.shot],frame=source.frame+1)

def sun(scene,take,winter):
    data=bpy.data.lights.new('Daylight through the crown','SUN')
    obj=link('Light','Key   /   broken cloud',data)
    obj.location=xyz(take['sun'][0])*19
    obj.rotation_mode='QUATERNION'
    orient=quaternions(Vector(p).to_track_quat('Z','Y') for p in xyz(take['sun']))
    channel(animate(obj,'Sun direction'),'rotation_quaternion',orient,'Azimuth and height')
    values=take['kelvin']/np.max(take['kelvin'],axis=1)[:,None]
    channel(animate(data,'Passing cloud'),'energy',np.maximum(.061,take['sunlight'])*5.65,'Irradiance')
    data.color=values[0]
    data.angle=math.radians(3.47 if winter else 1.29)
    return obj

def sky(scene,take,f,winter):
    world=bpy.data.worlds.new('Tokyo   /   break in the rain')
    scene.world=world
    world.use_nodes=True
    g=Graph(world.node_tree)
    normal=g.node('TexCoord','Sky direction').outputs['Generated']
    h=g.split(normal)[2]
    z=g.scale(h,-.012,.87,0.,1.,'Horizon glow','SMOOTHSTEP')
    top=(.48,.63,1.) if winter else (.398,.689,1.)
    low=(.856,.94,1.17) if winter else (.92,1.168,1.21)
    gradient=g.mix(z,low,top)
    cloud_tex=g.vector('MULTIPLY',normal,(1.,1.,2.28))
    cloud=g.noise(cloud_tex,3.51,6.,.61,'Broken cloud')
    light=g.scale(cloud,.37,.618,.67,1.47,'Soft edges','SMOOTHSTEP')
    base=g.vector('SCALE',gradient,light)
    mu=g.vector('DOT_PRODUCT',normal,tuple(xyz(take['sun'][f])))
    halo=g.op('POWER',g.op('MAXIMUM',mu,.0),41.)
    sky_color=g.vector('ADD',base,g.vector('SCALE',(1.83,1.43,.936),halo))
    out=g.node('OutputWorld')
    background=g.make('Background',Color=sky_color,Strength=float(take['fill'][f])*1.442)
    g.feed(out,'Surface',background)
    g.layout(out)
    world.color=(.12,.18,.21)

def pond(scene,take,shot,f):
    # A closed water body avoids total internal reflection at the far side.
    # The ground survey cuts the silhouette of both shores.
    level=float(take['water'][f])
    def box(x,y,dx,dy,depth):
        coords=[(x+dx*a,y+dy*b,c) for c in (level-depth,level)
                for a,b in ((-1,-1),(1,-1),(1,1),(-1,1))]
        faces=[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
        me=mesh('Water volume',np.array(coords),np.array(faces))
        for polygon in me.polygons:
            polygon.use_smooth=False
        return me
    if shot==3:
        me=box(5.18,-3.67,1.32,1.12,.18)
    else:
        me=box(0,11.,60.,54.,2.7)
    title='Surface   /   microcapillary waves'
    obj=link('Pond',title,me)
    obj.color=(.011,.139,.15,1.)
    water=bpy.data.materials.new('Upper Pond   /   Fresnel and absorption')
    me.materials.append(water)
    water.use_nodes=True
    g=Graph(water.node_tree)
    p=g.node('NewGeometry').outputs['Position']
    t=g.node('Value','Wave time')
    t.name='Wave time'
    t.outputs[0].default_value=.0
    key=animate(water.node_tree,'Current   /   clock')
    channel(key,'nodes["Wave time"].outputs[0].default_value',take['time'],'Water')
    water_nodes(g,p,t.outputs[0],shot,float(take['rain'][f]))
    obj['Datum']=28.615+level

def atmosphere(scene,take,f,winter):
    # A mist pass follows the active camera and leaves all emissive surfaces
    # editable. This also works on CPU-only builds of Blender.
    scene.view_layers[0].use_pass_mist=True
    mist=scene.world.mist_settings
    mist.start=1.31
    mist.depth=1./float(take['fog'][f])
    mist.falloff='LINEAR'
    modern=hasattr(scene,'compositing_node_group')
    if modern:
        tree=bpy.data.node_groups.new('Garden air','CompositorNodeTree')
        tree.interface.new_socket(name='Image',in_out='OUTPUT',socket_type='NodeSocketColor')
        scene.compositing_node_group=tree
    else:
        scene.use_nodes=True
        tree=scene.node_tree
    g=Graph(tree)
    layers=g.node('CompositorNodeRLayers','Cycles   /   linear light')
    haze=g.node('Mix','Humid air',data_type='RGBA') if modern else g.node('CompositorNodeMixRGB','Humid air')
    # The denoised beauty and unfiltered mist diverge around soft
    # silhouettes. Keep a small spatial footprint on the depth mask.
    if scene.get('Macro optics',False):
        smooth=g.node('CompositorNodeBlur','Mist coverage')
        if modern:
            g.feed(smooth,'Size',(3,3))
        else:
            smooth.filter_type='GAUSS'
            smooth.size_x=smooth.size_y=3
        g.feed(smooth,0,layers.outputs['Mist'])
        g.feed(haze,0,smooth.outputs[0])
    else: g.feed(haze,0,layers.outputs['Mist'])
    g.feed(haze,6 if modern else 1,layers.outputs['Image'])
    colour=(.596,.738,1.04) if winter else tuple(float(x)*.903 for x in take['air'][f])
    g.feed(haze,7 if modern else 2,colour)
    grade=g.node('CompositorNodeHueSat','Foliage response')
    g.feed(grade,'Image',haze.outputs[2 if modern else 0])
    g.feed(grade,'Saturation',1.036 if winter else 1.174)
    bloom=g.node('CompositorNodeGlare','Mist around highlights')
    if modern:
        g.feed(bloom,'Type','Fog Glow')
        g.feed(bloom,'Quality','High')
        g.feed(bloom,'Threshold',1.08)
        g.feed(bloom,'Strength',.281)
    else:
        bloom.glare_type='FOG_GLOW'
        bloom.quality='HIGH'
        bloom.size=7
        bloom.threshold=1.08
        bloom.mix=-.719
    g.feed(bloom,'Image',grade.outputs[0])
    out=g.node('NodeGroupOutput' if modern else 'CompositorNodeComposite')
    g.feed(out,0,bloom.outputs[0])
    g.layout(out)

def return_light(scene,shot):
    """Use broad photographic bounce sources to lift very deep canopy shade."""
    def card(label,position,target,size,energy,colour):
        data=bpy.data.lights.new(label,'AREA')
        data.shape='DISK'
        data.size=size
        data.energy=energy
        data.color=colour
        data.spread=math.radians(122.)
        obj=link('Light',label,data)
        obj.location=position
        obj.rotation_euler=(Vector(target)-Vector(position)).to_track_quat('-Z','Y').to_euler()
        obj.visible_glossy=False
        obj.visible_transmission=False
        obj.visible_volume_scatter=False
        return obj
    amount=.47 if shot in (21,22) else .86 if shot in (7,8,11) else 1.
    card('Bounce   /   Upper Pond',(.87,5.496,1.93),(-.08,.38,2.29),5.84,422.*amount,(.697,.906,1.))
    card('Bounce   /   warm eaves',(-2.638,4.09,4.72),(.37,.09,2.66),2.38,177.*amount,(1.,.794,.569))
    card('Bounce   /   pale gravel',(3.35,-1.29,1.644),(.18,.39,2.516),3.451,152.*amount,(1.,.834,.667))
    if shot==5:
        # Two small apertures beyond the ridge. An area source remains
        # visible to refraction, with its own solid angle and occlusion.
        pt=(1.404,8.283,1.061)
        # Broad sources supply diffuse energy. Keep the much smaller
        # glints visible in specular paths and through the liquid film.
        card('Dapple   /   overhead break',(1.107,8.689,1.606),pt,.732,12.34,(1.,.896,.837))
        card('Dapple   /   return from the pond',(1.486,7.948,.836),pt,.751,3.84,(.881,.915,1.))
        card('Dapple   /   back of the bloom',(1.858,8.719,1.124),pt,.538,4.42,(1.,.915,.864))
        for label,pos,d,w,energy,col in (
            ('Canopy   /   cool slit',(1.017,8.79,1.389),.224,.036,1.765,(.73,.861,1.)),
            ('Canopy   /   sun fleck',(1.118,8.821,1.296),.058,.025,.63,(1.,.983,.873)),
            ('Pond   /   kick',(2.01,7.825,1.284),.214,.058,1.224,(.67,.951,.941))):
            bounce=card(label,pos,pt,d,energy,col)
            bounce.data.shape='ELLIPSE'
            bounce.data.size_y=w
            bounce.visible_glossy=bounce.visible_transmission=True
    if shot==17:
        card('Bounce   /   clear north sky',(-.19,16.76,4.937),(.81,7.62,3.2),8.42,1246.,(.648,.884,1.))
        card('Bounce   /   creek',(6.79,10.52,2.766),(5.78,6.27,2.334),4.38,231.,(.724,.919,.946))
    if shot in (0,1,2,16,23):
        card('Edge   /   maple leaves',(3.187,11.83,.873),(3.43,10.83,.16),.91,17.,(1.,.836,.561))
