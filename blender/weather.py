"""A small Geometry Nodes system for the Cycles edition of the rain and flurries."""
from math import cos, sin
import numpy as np
import bpy
from nodes import Graph
from geometry import link, mesh, attribute


def particle_surface(winter):
    name='Airborne powder' if winter else 'Streaks   /   shutter interval'
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    g=Graph(mat.node_tree)
    pos=g.node('NewGeometry','Position').outputs['Position']
    x,y,z=g.split(pos)
    a=.42930233
    i=g.vector('DOT_PRODUCT',pos,(cos(a),-sin(a),0.))
    j=g.vector('DOT_PRODUCT',pos,(sin(a),cos(a),0.))
    d=g.op('MAXIMUM',g.op('ABSOLUTE',i),g.op('ABSOLUTE',j))
    roof=g.op('MULTIPLY_ADD',d,-.22985,3.915)
    beneath=g.op('LESS_THAN',z,roof)
    beneath=g.op('MULTIPLY',beneath,g.scale(d,2.131,2.191,1.,0.),label='Eave shadow')
    clear=g.op('SUBTRACT',1.,beneath)
    depth=g.node('CameraData','Range').outputs['View Distance']
    clear=g.op('MULTIPLY',clear,g.scale(depth,.29,1.924,0.,1.,'Near fade'))
    clear=g.op('MULTIPLY',clear,g.scale(depth,18.43,35.,1.,0.,'Mist'))
    variation=g.attr('Spark','Fac',True)
    alpha=g.op('MULTIPLY',clear,g.scale(variation,0.,1.,.56 if winter else .081,.93 if winter else .23))
    if winter:
        flake=g.make('BsdfPrincipled','Snow crystals',Base_Color=(.79,.891,.981),
                     Roughness=.712,Emission_Color=(.583,.676,.928),
                     Emission_Strength=g.scale(variation,.1,.8,.316,.817))
    else:
        flake=g.make('BsdfPrincipled','Fresh droplets',Base_Color=(.218,.443,.512),Roughness=.185,
                     IOR=1.333,Emission_Color=(.632,.92,1.),
                     Emission_Strength=g.scale(variation,.0,1.,.061,.64))
    shader=g.blend(alpha,g.make('BsdfTransparent'),flake,'Atmospheric transmission')
    g.material(shader)
    return mat


def cloud_nodes(mat,clock_values,channel,animate,low,high,winter):
    tree=bpy.data.node_groups.new('Air   /   '+('Flurries' if winter else 'Drizzle'),'GeometryNodeTree')
    tree.is_modifier=True
    for direction in ('INPUT','OUTPUT'):
        tree.interface.new_socket(name='Geometry',in_out=direction,socket_type='NodeSocketGeometry')
    g=Graph(tree)
    entry=g.node('NodeGroupInput')
    out=g.node('NodeGroupOutput')
    def field(name,kind='FLOAT_VECTOR'):
        attr=g.node('GeometryNodeInputNamedAttribute',name,data_type=kind)
        g.feed(attr,'Name',name)
        return attr.outputs['Attribute']
    clock=g.node('Value','Elapsed seconds')
    clock.name='Clock'
    action=animate(tree,'Air   /   simulated time')
    channel(action,'nodes["Clock"].outputs[0].default_value',clock_values,'Precipitation')
    t=clock.outputs[0]
    p=g.node('GeometryNodeInputPosition','Initial position').outputs[0]
    v=field('Flow')
    flight=g.vector('ADD',p,g.vector('SCALE',v,t),'Advection')
    if winter:
        spin=field('Spin')
        phase=g.vector('ADD',g.vector('SCALE',spin,t),p)
        eddy=g.vector('MULTIPLY',g.vector('SINE',phase,None),(.162,.087,.127))
        flight=g.vector('ADD',flight,eddy,'Small vortices')
        gust=g.op('MULTIPLY',.271,g.op('SINE',g.op('MULTIPLY',.738,t)))
        flight=g.vector('ADD',flight,g.vector('SCALE',(1.,.17,.088),gust),'Crosswind')
    wrap=g.node('VectorMath','Periodic domain',operation='WRAP')
    for k,s in enumerate((flight,high,low)):
        g.feed(wrap,k,s)
    mover=g.node('GeometryNodeSetPosition','Volume')
    g.feed(mover,'Geometry',entry.outputs[0])
    g.feed(mover,'Position',wrap.outputs[0])
    grain=g.node('GeometryNodeMeshIcoSphere','Crystal' if winter else 'Bead')
    g.feed(grain,'Radius',1.)
    g.feed(grain,'Subdivisions',1 if winter else 2)
    coat=g.node('GeometryNodeSetMaterial','Light scattering')
    g.feed(coat,'Geometry',grain.outputs['Mesh'])
    g.feed(coat,'Material',mat)
    copies=g.node('GeometryNodeInstanceOnPoints','Airborne particles')
    g.feed(copies,'Points',mover.outputs[0])
    g.feed(copies,'Instance',coat.outputs[0])
    orient=g.node('FunctionNodeAxesToRotation','Direction of fall',primary_axis='Z',secondary_axis='X')
    g.feed(orient,'Primary Axis',v)
    g.feed(orient,'Secondary Axis',(1.,0.,0.))
    g.feed(copies,'Rotation',orient.outputs[0])
    g.feed(copies,'Scale',field('Radius'))
    g.feed(out,'Geometry',copies.outputs[0])
    g.layout(out)
    return tree


def precipitation(take,shot,channel,animate):
    winter=shot in (21,22)
    amount=float(np.mean(take['rain']))
    if amount<.01 and not winter:
        return
    # Work in the same east/north/up axes as the georeferenced set.
    low=(-12.,-7.9,.026)
    high=(18.,12.,21.)
    if not winter:
        high=(18.,22.9,21. if shot in (11,20) else 11.62)
    count=42513 if winter else int(21843*amount)
    rng=np.random.default_rng(12763)
    def uniform(a,b):
        return rng.uniform(a,b,size=count)
    centres=rng.uniform(low,high,(count,3)).astype(np.float32)
    spark=uniform(0.,1.)
    if winter:
        radius=uniform(.00119,.00347)+.00277*uniform(.0,1.)**8
        fall=.39+46.1*radius+uniform(-.12,.21)
        flow=np.column_stack((uniform(.091,.361),uniform(-.123,.061),-fall))
        size=np.column_stack((radius,radius*.84,radius+fall*.0038))
    else:
        radius=uniform(.00048,.001383)*(.71+.61*spark)
        fall=uniform(3.7,6.8)+427.*radius
        flow=np.column_stack((.086*fall,uniform(-.079,.21),-fall))
        size=np.column_stack((radius,radius,.0067*fall))
    title=f'Flight   /   {count:,} '+('flakes' if winter else 'rain streaks')
    data=mesh(title,centres)
    attribute(data,'Flow',flow)
    attribute(data,'Radius',size)
    attribute(data,'Spark',spark,kind='FLOAT')
    if winter:
        attribute(data,'Spin',rng.uniform(.74,2.11,(count,3)))
    obj=link('Winter' if winter else 'Rain',title,data)
    obj.color=(.61,.82,.99,1.)
    obj['Particles']=count
    obj.visible_shadow=False
    obj.visible_diffuse=False
    obj.visible_volume_scatter=False
    obj.visible_transmission=False
    obj.visible_glossy=False
    obj.modifiers.new('Crosswind and gravity','NODES').node_group=cloud_nodes(
        particle_surface(winter),take['time'],channel,animate,low,high,winter)
    return obj
