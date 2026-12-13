"""Procedural wave packets and a shallow-water shader for Cycles."""
from nodes import Graph
import bpy
from materials import transparent_shadow


def ripple_group():
    """One circular wave train per stochastic cell, attenuated before its boundary."""
    tree=bpy.data.node_groups.new('Rain   /   gravity and capillary waves','ShaderNodeTree')
    g=Graph(tree)
    for title,kind in (('Position','Vector'),('Seconds','Float'),('Density','Float'),('Speed','Float')):
        tree.interface.new_socket(name=title,in_out='INPUT',socket_type='NodeSocket'+kind)
    tree.interface.new_socket(name='Height',in_out='OUTPUT',socket_type='NodeSocketFloat')
    inlet=g.node('NodeGroupInput')
    p,t,spacing,speed=inlet.outputs[:4]
    cells=g.node('TexVoronoi','Impulse centres',voronoi_dimensions='2D',feature='F1')
    edge=g.node('TexVoronoi','Neighbouring centres',voronoi_dimensions='2D',feature='F2')
    for v in (cells,edge):
        g.feed(v,'Vector',p)
        g.feed(v,'Scale',spacing)
    radius=cells.outputs['Distance']
    random_phase=g.split(cells.outputs['Color'])[0]
    age=g.op('FRACT',g.op('MULTIPLY_ADD',t,speed,random_phase),label='Time since impact')
    clearance=g.op('SUBTRACT',edge.outputs['Distance'],radius)
    clearance=g.scale(clearance,.0,.109,.0,1.,'Fade across cells','SMOOTHSTEP')
    attack=g.scale(age,0.,.061,0.,1.,'Impact','SMOOTHSTEP')
    decay=g.scale(age,.06,.89,1.,0.,'Dissipation','SMOOTHSTEP')
    envelope=g.op('MULTIPLY',clearance,g.op('MULTIPLY',attack,decay))
    # Group velocity subtly decelerates. Shorter, weaker waves follow.
    distance=g.op('MULTIPLY',age,g.op('MULTIPLY_ADD',age,-.113,.537))
    d=g.op('SUBTRACT',radius,distance)
    x=g.op('DIVIDE',d,g.op('MULTIPLY_ADD',age,.012,.0147))
    wave=g.op('COSINE',g.op('MULTIPLY',x,3.84))
    centre=g.op('ADD',x,.374)
    falloff=g.op('EXPONENT',g.op('MULTIPLY',-.785,g.op('MULTIPLY',centre,centre)))
    shape=g.op('MULTIPLY',falloff,wave)
    n=g.node('NodeGroupOutput')
    g.feed(n,'Height',g.op('MULTIPLY',shape,envelope))
    g.layout(n)
    return tree


def water_nodes(g,p,clock,shot,rain):
    """Compose reflection, capillary structure and short-range transport in the pond."""
    winter=shot in (21,22)
    macro=shot in (0,1,2,3,5,10,15,16,19,23)
    raw=g.vector('MULTIPLY',p,(1.,1.62,1.))
    offset=g.vector('SCALE',(.042,.135,0.),clock)
    drift=g.vector('ADD',offset,raw,'Current')
    t=g.op('MULTIPLY',.229,clock)
    large=g.noise(drift,1.77,2.31,.468,'Swell',t)
    field=g.vector('MULTIPLY',p,(1.13,3.68,1.))
    small=g.noise(g.vector('ADD',field,offset),7.82,1.83,.531,'Wind ripples',t)
    n=g.make('Bump','Swell',Height=large,Distance=.00413 if macro else .0215,Strength=.937)
    n=g.make('Bump','Short crests',Normal=n,Height=small,Distance=.000591 if macro else .00233,Strength=.832)
    if rain>0.:
        group=ripple_group()
        def packets(label,co,density,speed):
            v=g.node('Group',label,node_tree=group)
            g.feed(v,'Position',co)
            g.feed(v,'Seconds',clock)
            g.feed(v,'Density',density)
            g.feed(v,'Speed',speed)
            return v.outputs['Height']
        jitter=g.vector('ADD',p,(9.31,13.71,0.))
        spacing=2.83 if macro else 1.027
        a=packets('Splash   /   long crests',p,spacing,1.126)
        b=packets('Splash   /   drips',jitter,spacing*1.968,1.497)
        height=g.op('ADD',a,g.op('MULTIPLY',b,.396*min(1.,rain*2.5)))
        lift=(.000221 if macro else .000861)*min(1.,.61+rain*1.49)
        n=g.make('Bump','Expanding wave trains',Normal=n,Height=height,Distance=lift,Strength=.957)
    wet=g.make('BsdfPrincipled','Fresh water',IOR=1.333,Base_Color=(.964,.992,1.),
               Transmission_Weight=1.,Roughness=.019,Normal=n)
    # A reflected bank has travelled through air to reach the water. Mist
    # pass compositing alone misses that leg of the path. The algal tint and
    # ambient sky lobe compensate without a noisy second scattering volume.
    patch=g.noise(p,.217,4.13,.584,'Submerged colour')
    fac=g.scale(patch,.31,.758,.0,1.,'Shaded water','SMOOTHSTEP')
    pigment=g.mix(fac,(.014,.042,.092) if winter else (.006,.036,.056),
                  (.108,.173,.237) if winter else (.057,.171,.099))
    fresnel=g.make('Fresnel',IOR=1.333,Normal=n)
    grazing=g.scale(fresnel,0.,1.,.311,1.08,'Horizon fill')
    mirror=g.make('BsdfAnisotropic','Surface film',Color=(.894,.968,1.),Normal=n,Roughness=.016)
    film=g.scale(fresnel,.011,.973,.037,.389,'Image at grazing angles')
    wet=g.blend(film,wet,mirror,'Wet surface reflection')
    outscatter=g.make('Emission','Skylight and suspended particles',Color=pigment,
                     Strength=g.op('MULTIPLY',grazing,.624 if shot!=3 else .19))
    surface=g.node('AddShader','Reflection and suspension')
    g.feed(surface,0,wet)
    g.feed(surface,1,outscatter)
    shaded=transparent_shadow(g,surface.outputs[0],(.743,.88,.794))
    colour=(.299,.619,.684) if winter else (.155,.587,.417)
    absorption=g.make('VolumeAbsorption',Color=colour,Density=.51 if shot==3 else 1.76)
    g.material(shaded,absorption)
