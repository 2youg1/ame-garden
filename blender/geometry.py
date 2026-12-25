"""Editable mesh layers, vegetation libraries and georeferenced survey returns."""
from pathlib import Path
import struct
import time
import numpy as np
import bpy
from stream import ROOT, K, KINDS, xyz

PALETTE = {
    'Survey': ('01', 'Surface survey', 'COLOR_04'),
    'Azumaya': ('02', 'Azumaya • timber and copper', 'COLOR_03'),
    'Stream': ('03', 'Footbridge', 'COLOR_03'),
    'Path': ('04', 'Promenade', 'COLOR_03'),
    'Shore': ('05', 'Stone shore', 'COLOR_02'),
    'Trees': ('06', 'Zelkova and pine', 'COLOR_04'),
    'Garden': ('07', 'Undergrowth', 'COLOR_04'),
    'Canopy': ('08', 'Tree crowns', 'COLOR_04'),
    'Acer': ('09', 'Acer palmatum', 'COLOR_04'),
    'Reeds': ('10', 'Reeds', 'COLOR_04'),
    'Pond': ('11', 'Upper Pond', 'COLOR_05'),
    'Rain': ('12', 'Runoff', 'COLOR_05'),
    'Winter': ('13', 'Snowpack', 'COLOR_06'),
    'Camera': ('14', 'Motion and focus', 'COLOR_08'),
    'Light': ('15', 'Daylight', 'COLOR_03'),
    'Library': ('90', 'Plant nursery', 'COLOR_07'),
    'LiDAR': ('91', 'Survey returns • 09LD1761', 'COLOR_01'),
}
COLLECTIONS = {}

def group(key):
    if key not in COLLECTIONS:
        i, name, colour = PALETTE.get(key, ('16', key, 'COLOR_08'))
        collection = bpy.data.collections.new(i + '   ' + name)
        bpy.context.scene.collection.children.link(collection)
        collection.color_tag = colour
        if key in {'Library','LiDAR'}:
            collection.hide_viewport = True
            collection.hide_render = True
        COLLECTIONS[key] = collection
    return COLLECTIONS[key]

def as_buffer(arr, dtype=np.float32):
    return np.ascontiguousarray(arr, dtype=dtype).reshape(-1)

def attribute(me, name, arr, domain='POINT', kind='FLOAT_VECTOR'):
    data = me.attributes.new(name=name, type=kind, domain=domain)
    prop = 'vector' if kind.startswith('FLOAT_VECTOR') else 'value'
    data.data.foreach_set(prop, as_buffer(arr, np.int32 if kind=='INT' else np.float32))

def colour(me, name, values, domain='POINT', precision='FLOAT_COLOR'):
    data = me.color_attributes.new(name=name,type=precision,domain=domain)
    m = np.ones((len(values),4),np.float32)
    m[:,:3]=values
    data.data.foreach_set('color',m.reshape(-1))

def mesh(name, coords, faces=None):
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(coords))
    me.vertices.foreach_set('co', as_buffer(coords))
    if faces is not None:
        count, size = faces.shape
        me.loops.add(count*size)
        me.loops.foreach_set('vertex_index', as_buffer(faces,np.int32))
        me.polygons.add(count)
        me.polygons.foreach_set('loop_start', np.arange(0,count*size,size,dtype=np.int32))
        me.polygons.foreach_set('use_smooth', np.ones(count,np.bool_))
    me.update(calc_edges=faces is not None)
    return me

def link(target, name, data):
    obj=bpy.data.objects.new(name,data)
    group(target).objects.link(obj)
    return obj

def site_masks(me, coords):
    with (ROOT / 'assets' / 'site.bin').open('rb') as src:
        n, step, left, top = struct.unpack('<Ifff',src.read(16))
        field = np.fromfile(src,dtype='<f4').reshape(n,n,4)
    x = np.clip((coords[:,0]-left)/step,0,n-1.0005)
    y = np.clip((coords[:,2]-top)/step,0,n-1.0005)
    i,j = x.astype(np.int32), y.astype(np.int32)
    h,v = (x-i).astype(np.float32),(y-j).astype(np.float32)
    for k,label in [(1,'Shore distance'),(2,'Path distance'),(3,'Survey height')]:
        a = field[j,i,k]*(1-h)+field[j,i+1,k]*h
        b = field[j+1,i,k]*(1-h)+field[j+1,i+1,k]*h
        attribute(me,label,a*(1-v)+b*v,kind='FLOAT')

def make_cloud():
    path=ROOT / 'assets' / 'Gyoen_LiDAR.ply'
    if not path.exists():
        return
    with path.open('rb') as fp:
        line=b''
        while line!=b'end_header\n':
            line=fp.readline()
            if not line:
                raise ValueError('Unexpected survey header')
        pts=np.fromfile(fp,dtype=[('p','<f4',3),('rgb','u1',3),('class','u1')])
    title = f'Airborne survey  ·  {len(pts):,} returns'
    me=mesh(title,pts['p'])
    colour(me,'Survey colour',(pts['rgb']/255.)**2.2,precision='BYTE_COLOR')
    me.color_attributes.active_color=me.color_attributes.get('Survey colour')
    attribute(me,'LAS class',pts['class'],kind='INT')
    cloud=link('LiDAR',title,me)
    cloud['Source']='Tokyo Metropolitan Government, Digital Twin Project · CC BY 4.0'
    cloud['Projection']='JGD2011 / Japan Plane Rectangular CS IX, EPSG 6677'
    cloud['Origin in metres']=(-11335.31937068,-34960.8701883,28.615)
    cloud['Changes']='Crop, local origin, 8-bit colour. One point per laser return.'
    cloud.show_in_front=True
    cloud.hide_render=True
    cloud.color=(.075,.51,.79,1.)

def scattering():
    """Reusable instancing group. The viewport thins a deterministic subset only."""
    tree=bpy.data.node_groups.new('Nursery   /   orientation, scale and density','GeometryNodeTree')
    tree.is_modifier=True
    tree.interface.new_socket(name='Geometry',in_out='INPUT',socket_type='NodeSocketGeometry')
    source=tree.interface.new_socket(name='Specimen',in_out='INPUT',socket_type='NodeSocketObject')
    stride=tree.interface.new_socket(name='Viewport stride',in_out='INPUT',socket_type='NodeSocketInt')
    stride.default_value=6
    stride.min_value=1
    stride.max_value=100
    stride.description='Keep every nth plant for navigation. Rendering always uses all specimens.'
    tree.interface.new_socket(name='Geometry',in_out='OUTPUT',socket_type='NodeSocketGeometry')
    def node(kind, pos, label='', **props):
        n=tree.nodes.new(kind)
        n.location=pos
        n.label=label
        for k,v in props.items():
            setattr(n,k,v)
        return n
    connect=tree.links.new
    first=node('NodeGroupInput',(-1120,460))
    last=node('NodeGroupOutput',(580,350))
    src=node('GeometryNodeObjectInfo',(-750,250),'Local-space branch',transform_space='ORIGINAL')
    src.inputs['As Instance'].default_value=True
    connect(first.outputs['Specimen'],src.inputs['Object'])
    emit=node('GeometryNodeInstanceOnPoints',(265,350))
    connect(first.outputs['Geometry'],emit.inputs['Points'])
    connect(src.outputs['Geometry'],emit.inputs['Instance'])
    def field(name,y):
        n=node('GeometryNodeInputNamedAttribute',(-520,y),name,data_type='FLOAT_VECTOR')
        n.inputs['Name'].default_value=name
        return n.outputs['Attribute']
    basis=node('FunctionNodeAxesToRotation',(-213,68),'Local trunk frame', primary_axis='Z',secondary_axis='X')
    connect(field('Axis Z',0),basis.inputs['Primary Axis'])
    connect(field('Axis X',-162),basis.inputs['Secondary Axis'])
    connect(basis.outputs[0],emit.inputs['Rotation'])
    connect(field('Plant scale',-337),emit.inputs['Scale'])
    index=node('GeometryNodeInputIndex',(-1115,746))
    modulo=node('ShaderNodeMath',(-851,760),'Preview interval',operation='MODULO')
    connect(index.outputs[0],modulo.inputs[0])
    connect(first.outputs['Viewport stride'],modulo.inputs[1])
    viewport=node('GeometryNodeIsViewport',(-855,535))
    select=node('FunctionNodeBooleanMath',(-529,705),'Full count for F12',operation='NAND')
    connect(modulo.outputs[0],select.inputs[0])
    connect(viewport.outputs[0],select.inputs[1])
    connect(select.outputs[0],emit.inputs['Selection'])
    connect(emit.outputs[0],last.inputs[0])
    return tree, source.identifier, stride.identifier

def scatter_module(bundle, layer, species):
    tree, src, stride=bundle
    target, title=layer.name.split('/',1)
    poses = layer.basis
    me=mesh(title+' • origins',xyz(poses[:,3]))
    x,z=xyz(poses[:,0]),xyz(poses[:,1])
    scales=np.linalg.norm(poses[:,:3],axis=2)[:,(0,2,1)]
    if (scales < 1e-9).any():
        raise ValueError('Invalid scatter scale')
    attribute(me,'Axis X',x/scales[:,0,None])
    attribute(me,'Axis Z',z/scales[:,2,None])
    attribute(me,'Plant scale',scales)
    colour(me,'Sprig',layer.tint)
    attribute(me,'Sky access',layer.ao,kind='FLOAT')
    obj=link(target,title,me)
    obj.color=tuple(np.clip(layer.tint.mean(axis=0),0,1))+(1.,)
    obj['Plants']=len(poses)
    obj['Triangles per specimen']=len(layer.faces)
    mod=obj.modifiers.new('Instance on points','NODES')
    mod.node_group=tree
    interval=18 if target=='Canopy' else 7 if len(poses)>600 else 4
    if hasattr(mod,'properties') and hasattr(mod.properties,'inputs'):
        getattr(mod.properties.inputs,src).value=species
        getattr(mod.properties.inputs,stride).value=interval
    else:
        mod[src]=species
        mod[stride]=interval
    return obj

def align_faces(module):
    # The CPU ray tracer is two sided. In Cycles, refraction also needs
    # winding to point out of each water bead. Use the source shading normals.
    faces=module.faces.copy()
    batch_size=130000
    for j in range(0,len(faces),batch_size):
        f=faces[j:j+batch_size]
        a,b,c=module.p[f[:,0]], module.p[f[:,1]], module.p[f[:,2]]
        normals=module.attr[f[:,0],:3]+module.attr[f[:,1],:3]+module.attr[f[:,2],:3]
        flip=np.einsum('ij,ij->i',np.cross(b-a,c-a),normals)<0
        f[flip,1],f[flip,2]=f[flip,2],f[flip,1]
    return faces

def mesh_module(module, surface, bundle, breeze, custom_normals=True):
    target,title=module.name.split('/',1)
    if module.is_instanced:
        target='Library'
        title='Source  /  '+title
    # Give each small prop a useful pivot. Coordinates stay georeferenced
    # after adding the translation back. Prototypes turn about their root.
    p=xyz(module.p)
    pivot=(p.min(axis=0)+p.max(axis=0))*.5
    if target in {'Survey','Library'}:
        pivot=np.zeros(3,np.float32)
    faces=align_faces(module)
    me=mesh(title,p-pivot,faces)
    obj=link(target,title,me)
    obj.location=pivot
    obj['Film layer']=module.name
    col=surface.assign(module,me,faces)
    obj.color=tuple(np.clip(col,.002,1))+(1.,)
    if target=='Survey':
        site_masks(me,module.p)
    if custom_normals and target not in {'Survey'}:
        ns=xyz(module.attr[:,:3])
        ns/=np.maximum(1e-12,np.linalg.norm(ns,axis=1)[:,None])
        me.normals_split_custom_set_from_vertices(ns)
    if module.q is not None and np.max(np.abs(module.q-module.p))>0.0000001:
        obj.shape_key_add(name='Still air',from_mix=False)
        wind=obj.shape_key_add(name='Breeze',from_mix=False)
        wind.data.foreach_set('co',as_buffer(xyz(module.q)-pivot))
        wind.value=.5
        data=me.shape_keys.animation_data_create()
        data.action=breeze
        if not hasattr(breeze,'fcurves'):
            data.action_slot=breeze.slots[0]
    if module.is_instanced:
        return scatter_module(bundle,module,obj)
    return obj

def build_geometry(source, surface, breeze, detail, smooth, skip_flower=False):
    wanted = {
        'joinery':{'Azumaya','Survey','Path','Stream','Rain'},
        'bank':{'Azumaya','Survey','Path','Stream','Shore','Rain','Pond','Acer','Reeds'},
        'field':{'Azumaya','Survey','Path','Stream','Garden','Canopy','Shore','Reeds','Pond','Rain','Winter'},
    }.get(detail)
    forest=scattering()
    started=time.monotonic()
    for module in source:
        if skip_flower and module.name.startswith("Shore/05."):
            continue
        parent=module.name.partition('/')[0]
        if wanted and parent not in wanted:
            continue
        print(f'{time.monotonic()-started:7.2f}   {module.name}',flush=True)
        mesh_module(module,surface,forest,breeze,custom_normals=smooth)
    make_cloud()
