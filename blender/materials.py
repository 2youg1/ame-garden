"""Wet-surface shaders. Pigment, growth axes, roughness and cut masks remain editable."""
import json
from pathlib import Path
import numpy as np
import bpy
from stream import ROOT, K, KINDS
from geometry import attribute, as_buffer
from pigments import paint, uv_for_cycles, iris_layer
from nodes import Graph

LEAVES={'CANOPY','REED','SMALLLEAF','FROND','SWORD','GRASS','ZELKOVALEAF','COPPERLEAF',
        'MAPLEBLADE','SERRATED','IRISLEAF','PETAL','IRIS','COROLLA','SAMARA','CLUMP','CALYX'}
GLASS={'BEAD','GLASS','DEW','FLOORDEW','CROWN','JET','WATERLENS','PATHPOOL'}
SURFACE_MAP={
    'SEAT':2, 'POST':2, 'HEARTWOOD':12, 'ENDGRAIN':12,
    'TILE':9, 'CAST':8, 'QUARTZ':9, 'VERDIGRIS':15, 'SILT':10,
    'WETSOIL':5, 'SNOW':16, 'STONE':7, 'COPPER':17,
}
NAMES={
    'DUFF':'Leaf litter', 'TRICHOME':'Trichomes', 'CALYX':'Azalea calyx',
    'BRANCH':'Bark', 'CAST':'Aged concrete', 'EARTH':'Bank, path and forest floor',
    'ROCKSCAN':'Scanned shore stone', 'CANOPY':'Crown foliage', 'ENDGRAIN':'Exposed end grain',
    'MAPLEBLADE':'Seven lobes', 'ZELKOVALEAF':'Zelkova', 'IRIS':'Hanashōbu', 'QUARTZ':'Dressed granite',
    'CHITIN':'Cuticle','FLOORDEW':'Beads on timber','SAMARA':'Maple keys','MEMBRANE':'Wing interference',
    'VERDIGRIS':'Patinated hip roof','PATHPOOL':'Puddle','COPPERLEAF':'Copper leaf','POST':'Round posts',
    'SWORD':'Reed under load','COROLLA':'Azalea corolla','REED':'Sedge','PETAL':'Flower cluster',
    'SEAT':'Hinoki bench','SMALLLEAF':'Understorey','IRISLEAF':'Iris foliage','NERVURE':'Wing veins',
    'FACET_EYE':'Ommatidia','SERRATED':'Detached shoot','TWIG':'Twigs and pedicels',
    'FISH':'Nishikigoi','KOIFIN':'Koi • rays and fins','KOIEYE':'Koi • eyes'
}

def transparent_shadow(g,bsdf,tint=(1.,1.,1.),weight=1.):
    mask=g.node('LightPath','Direct illumination').outputs['Is Shadow Ray']
    if weight!=1.:
        mask=g.op('MULTIPLY',mask,weight)
    transparent=g.make('BsdfTransparent',Color=tint)
    return g.blend(mask,bsdf,transparent,'Shadow transmission')

def daylight_glass(g, colour=(.996,.999,1.),roughness=.016):
    return transparent_shadow(g,g.make('BsdfGlass','Water · 20 °C',Color=colour,IOR=1.333,Roughness=roughness),
                              (.91,.98,.965))

class SurfaceLibrary:
    def __init__(self,folder, pack=True):
        catalogue=json.loads((ROOT/'assets'/'materials.json').read_text('utf8'))
        self.assets={r['id']:(key,r) for key,r in catalogue.items()}
        self.folder=Path(folder)
        self.pack=pack
        self.images={}
        self.materials={}
        self.groups={}

    def load(self,index,channel):
        name,rec=self.assets[index]
        fn=rec['files'][channel]
        if fn in self.images:
            return self.images[fn]
        source=self.folder/fn
        if not source.exists():
            raise FileNotFoundError(f'Run tools/prepare_assets.py first. Missing {fn}')
        im=bpy.data.images.load(str(source),check_existing=True)
        if channel:
            im.colorspace_settings.name='Non-Color'
        if self.pack:
            im.pack()
            im.filepath_raw='//maps/'+fn
            for packed in im.packed_files:
                packed.filepath='//maps/'+fn
        self.images[fn]=im
        return im

    def sample(self,g,index,uv):
        name,rec=self.assets[index]
        if index not in self.groups:
            tree=bpy.data.node_groups.new('Scan   /   '+name.replace('_',' '),'ShaderNodeTree')
            graph=Graph(tree)
            for socket,direction,kind in (('UV','INPUT','Vector'),('Albedo','OUTPUT','Color'),
                                          ('Normal','OUTPUT','Color'),('Roughness','OUTPUT','Float'),
                                          ('Cavity','OUTPUT','Float')):
                tree.interface.new_socket(name=socket,in_out=direction,socket_type='NodeSocket'+kind)
            inlet=graph.node('NodeGroupInput')
            out=graph.node('NodeGroupOutput')
            maps=[]
            for channel in range(3):
                tex=graph.node('TexImage',rec['channels'][channel],image=self.load(index,channel),interpolation='Linear')
                graph.feed(tex,'Vector',inlet.outputs[0])
                maps.append(tex.outputs['Color'])
            graph.feed(out,'Albedo',maps[0])
            graph.feed(out,'Normal',maps[1])
            if rec['channels'][2]=='Rough':
                graph.feed(out,'Roughness',maps[2])
                # The two rock scans have no packed occlusion map.
                graph.feed(out,'Cavity',1.)
            else:
                r,green,_=graph.split(maps[2])
                graph.feed(out,'Roughness',green)
                graph.feed(out,'Cavity',r)
            graph.layout(out)
            self.groups[index]=tree
        n=g.node('Group',name.replace('_',' '),node_tree=self.groups[index])
        g.feed(n,'UV',uv)
        return tuple(n.outputs)

    def material(self,kind,index,instanced):
        key=kind,index,instanced
        if key in self.materials:
            return self.materials[key]
        name=NAMES.get(kind,kind.replace('_',' ').title())
        if index>=0:
            name+='   /   '+self.assets[index][0].replace('_',' ')
        if instanced:
            name+='   ·   nursery'
        mat=bpy.data.materials.new(name)
        mat.use_nodes=True
        g=Graph(mat.node_tree)
        texco=g.node('TexCoord','Coordinates')
        coords=g.node('NewGeometry','Metres').outputs['Position']
        uv=texco.outputs['UV']
        base=g.attr('Pigment','Vector')
        if instanced and kind not in {'TWIG','BRANCH'}:
            base=g.vector('MULTIPLY',base,g.attr('Sprig','Color',True),'Seasonal tint')
        if kind in GLASS:
            result=daylight_glass(g)
        elif kind=='TWIG':
            fibre=g.noise(coords,26.73,5.,.638,'Wood fibres')
            dark=g.vector('MULTIPLY',base,(.419,.663,.827))
            tinted=g.mix(g.scale(fibre,.381,.697,.0,.37),dark,(.054,.078,.037))
            normal=g.make('Bump','Bark',Height=fibre,Strength=.42,Distance=.006)
            result=g.make('BsdfPrincipled',Base_Color=tinted,Normal=normal,Roughness=.687,
                          Coat_Weight=.086,Coat_IOR=1.333,Coat_Roughness=.142)
        elif kind=='MEMBRANE':
            foil=g.make('BsdfPrincipled','Chitin film',Base_Color=(.58,.77,.87),Roughness=.14,
                        Metallic=.57,Thin_Film_Thickness=497.,Thin_Film_IOR=1.49)
            fac=g.node('LayerWeight').outputs['Fresnel']
            result=g.blend(g.scale(fac,.0,1.,.054,.75),g.make('BsdfTransparent'),foil)
        elif kind=='IRIS':
            result=self.iris(g)
        elif kind in LEAVES:
            result=self.leaves(g,kind,base,uv,coords)
        elif kind=='EARTH':
            result=self.earth(g,uv,coords)
        elif index>=0:
            result=self.pbr(g,kind,index,base,uv,coords)
        else:
            metallic={'COPPER':.83,'BRASS':.77,'METAL':.81,'NERVURE':.38}.get(kind,0.)
            gloss={'FACET_EYE':.108,'KOIEYE':.083,'CHITIN':.248,'ABDOMEN':.293,
                   'BRASS':.33,'FISH':.234,'METAL':.339,'TWIG':.539,'GRIT':.67,
                   'DUFF':.841,'TRICHOME':.703}.get(kind,.49)
            result=g.make('BsdfPrincipled',Base_Color=base,Metallic=metallic,Roughness=gloss)
        g.material(result)
        self.materials[key]=mat
        return mat

    def earth(self,g,uv,coords):
        coarse=g.noise(coords,2.76,4.0,.65,'Bed moisture')
        fine=g.noise(coords,37.1,2.3,.67,'Drainage')
        path=g.op('ADD',g.attr('Path distance'),g.scale(coarse,.28,.72,-.14,.14))
        path=g.op('ADD',path,g.scale(fine,.18,.79,-.057,.057))
        grit=g.scale(path,-.076,.09,1.,0.,'Gravel boundary','SMOOTHSTEP')
        damp=g.scale(g.attr('Shore distance'),-.05,.68,1.,0.,'High-water mark')
        puddle=g.op('MULTIPLY',grit,g.scale(coarse,.528,.63,0.,1.,'Standing water','SMOOTHSTEP'))
        def maps(k,repeat):
            return self.sample(g,k,g.vector('SCALE',uv,repeat))
        gravel,stone_norm,stone_rough,_=maps(5,.84)
        soil,loam_norm,_,_=maps(6,.319)
        lawn,grass_norm,_,_=maps(11,.56)
        moss=g.scale(coarse,.28,.66,.21,.96,'Grass islands')
        green=g.mix(.8,lawn,(.394,.782,.29),'MULTIPLY')
        forest=g.mix(moss,soil,green)
        base=g.mix(grit,forest,gravel,label='Walkway')
        base=g.mix(damp,base,(.36,.491,.391),'MULTIPLY')
        base=g.mix(puddle,base,(.51,.53,.51),'MULTIPLY')
        nm=g.mix(grit,g.mix(moss,loam_norm,grass_norm),stone_norm)
        normal=g.make('NormalMap','Soil grains',Color=nm,Strength=g.scale(puddle,0.,1.,.82,.028))
        rough=g.mix(puddle,g.mix(grit,(.69,.69,.69),stone_rough),(.048,.048,.048))
        coat=g.scale(grit,0.,1.,.12,.54)
        return g.make('BsdfPrincipled',Base_Color=base,Roughness=rough,Normal=normal,
                      Coat_Weight=coat,Coat_IOR=1.333,Coat_Roughness=g.scale(puddle,0.,1.,.198,.017),
                      Coat_Normal=normal)

    def pbr(self,g,kind,index,base,uv,coords):
        colour,nm,micro,cavity=self.sample(g,index,uv)
        stone=kind in {'STONE','ROCKSCAN','CAST'}
        trunk=kind in {'BARK','BRANCH'}
        plank=kind in {'WOOD','POST','SEAT','HEARTWOOD','ENDGRAIN'}
        variation=g.noise(coords,2.83,4.,.666,'Rain cover')
        tint=.49 if stone or trunk else .61 if plank else .24
        colour=g.mix(tint,colour,base,'MULTIPLY','Weathering')
        colour=g.mix(.33,colour,cavity,'MULTIPLY','Surface cavities')
        if kind=='ROCKSCAN':
            high=g.split(coords)[2]
            bank=g.scale(high,.03,.19,1.,0.,'Waterline')
            colour=g.mix(bank,colour,(.37,.554,.472),'MULTIPLY')
            top=g.split(g.node('NewGeometry').outputs['Normal'])[2]
            growth=g.op('MULTIPLY',g.scale(top,.21,.83),g.scale(variation,.32,.754))
            colour=g.mix(growth,colour,(.039,.089,.018),'MIX','Water-fed moss')
        if kind=='VERDIGRIS':
            colour=g.mix(.72,colour,(.153,.236,.219),'MIX','Oxide layer')
        if kind=='SNOW':
            colour=g.mix(.76,colour,(.819,.91,.996))
        if plank:
            sun_bleach=g.scale(variation,.38,.69,.09,.39,'Weathered grain')
            colour=g.mix(sun_bleach,colour,(.51,.51,.47),'MULTIPLY')
        if trunk:
            colour=g.mix(g.scale(variation,.36,.79,.28,.68),colour,(.48,.55,.42),'MULTIPLY')
        power=.84 if stone or trunk else .47 if plank else .27 if kind!='VERDIGRIS' else .12
        norm=g.make('NormalMap',Color=nm,Strength=power)
        rough=g.scale(micro,.0,1.,.16,.674 if trunk or stone else .46,'Damp roughness')
        wet=g.scale(variation,.379,.67,.097,.57 if not trunk else .25,'Wet film')
        if kind=='SNOW':
            wet=.03
            rough=.84
        metallic=.56 if kind=='VERDIGRIS' else .73 if kind=='COPPER' else 0.
        return g.make('BsdfPrincipled',Base_Color=colour,Normal=norm,Metallic=metallic,Roughness=rough,
                      Coat_Weight=wet,Coat_Normal=norm,Coat_IOR=1.333,Coat_Roughness=.091 if plank else .143)

    def iris(self,g):
        base=g.attr('Iris pigment','Vector')
        rest=g.attr('Iris arclength · mm','Vector')
        x,y,margin=g.split(rest)
        xy=g.make('CombineXYZ',X=x,Y=y)
        den=g.vector('MULTIPLY',xy,(.68,.156,0.),'Vein direction')
        coarse=g.noise(den,1.,3.42,.551,'Vascular zones')
        roll=g.scale(coarse,.193,.8,-.41,.41)
        shift=g.op('ADD',g.op('ADD',x,g.op('MULTIPLY',y,.031)),roll)
        raised=g.make('CombineXYZ',X=shift,Y=y)
        atlas=g.vector('MULTIPLY',raised,(2.87,.416,0.),'Ridges along each fall')
        ribs=g.noise(atlas,1.,2.41,.494,'Capillary grooves')
        groove=g.scale(ribs,.531,.691,0.,.275,'Darker fibres','SMOOTHSTEP')
        stain=g.vector('SCALE',base,g.scale(coarse,.25,.81,.785,1.153))
        ink=g.vector('MULTIPLY',base,(.136,.222,.389))
        stain=g.mix(groove,stain,ink,label='Violet streaks')
        stain=g.mix(g.scale(margin,.031,.697,.183,0.),stain,(.816,.689,.93),label='Translucent lip')
        grain=g.noise(xy,22.63,2.15,.502,'Upper epidermis')
        relief=g.op('ADD',ribs,g.op('MULTIPLY',grain,.272))
        normal=g.make('Bump','Papillae',Strength=.224,Distance=.000041,Height=relief)
        rough=g.scale(grain,.21,.74,.173,.372,'Micrometre-scale roughness')
        skin=g.make('BsdfPrincipled','Wax and rain film',Base_Color=stain,Roughness=rough,
                    Specular_IOR_Level=.31,Coat_IOR=1.3338,Coat_Weight=.213,Coat_Roughness=.183,Normal=normal)
        # A shorter effective absorption path at thin, backlit margins.
        # Keep the colour in linear light. The surface and transmission
        # share the same vascular and pigment patterns as the petal bends.
        channels=g.split(stain)
        path=g.scale(margin,.023,1.7,.46,.61,'Optical thickness','SMOOTHSTEP')
        light=g.make('CombineXYZ','Through the fall',
            **{axis:g.op('POWER',g.op('MAXIMUM',v,.0),path)
               for axis,v in zip(('X','Y','Z'),channels)})
        thin=g.make('BsdfTranslucent','Light through the tissue',Color=light,Normal=normal)
        shader=g.blend(g.scale(margin,.013,1.45,.603,.478),skin,thin,'Thinner at the edge')
        return transparent_shadow(g,shader,(.931,.678,.962),.481)

    def leaves(self,g,kind,base,uv,coords):
        flower=kind in {'PETAL','IRIS','COROLLA'}
        fine=kind in {'MAPLEBLADE','ZELKOVALEAF','SERRATED','SWORD','IRISLEAF','IRIS','SAMARA','COROLLA'}
        ao=g.scale(g.attr('Sky access'),.18,1.,.66,1.087,'Growth habit')
        pigment=g.vector('SCALE',base,ao)
        normal=None
        if fine:
            u,v,_=g.split(uv)
            abs_u=g.op('ABSOLUTE',u)
            mid=g.scale(abs_u,.009,.046,.47,0.,'Midrib')
            slope=g.op('SUBTRACT',g.op('MULTIPLY',v,11.3),g.op('MULTIPLY',abs_u,1.33))
            lines=g.op('FRACT',slope)
            forks=g.scale(g.op('ABSOLUTE',g.op('SUBTRACT',lines,.5)),.0,.071,.251,0.)
            veins=g.op('ADD',mid,g.op('MULTIPLY',forks,g.scale(abs_u,.0,.92,1.,.01)))
            cell=g.noise(coords,393.,2.8,.591,'Surface cells')
            pigment=g.mix(veins,pigment,(1.,.83,.72) if flower else (.47,.67,.075))
            pigment=g.vector('SCALE',pigment,g.scale(cell,.24,.78,.813,1.219),'Fine pigment')
            normal=g.make('Bump',Strength=.214,Distance=.000171,Height=g.op('ADD',cell,veins))
        p=g.node('BsdfPrincipled','Wax and rain film')
        for k,v in [('Base Color',pigment),('Roughness',.292 if fine else .435),('Specular IOR Level',.353),
                    ('Coat IOR',1.333),('Coat Weight',.46 if fine else .194),('Coat Roughness',.127)]:
            g.feed(p,k,v)
        if normal:
            g.feed(p,'Normal',normal)
            g.feed(p,'Coat Normal',normal)
        light=g.vector('MULTIPLY',pigment,(1.362,1.16,.839) if not flower else (1.21,1.12,1.199))
        through=g.make('BsdfTranslucent','Leaf transmission',Color=light)
        shader=g.blend(.455 if fine else .383,p.outputs[0],through,'Double-sided tissue')
        return transparent_shadow(g,shader,(.611,.887,.492) if not flower else (.932,.529,.643),.38)

    def assign(self,module,me,faces):
        mat=module.mat
        pigment=paint(module,faces)
        attribute(me,'Pigment',pigment,'FACE')
        uv=uv_for_cycles(module,faces)
        layer=me.uv_layers.new(name='Grain and growth')
        layer.uv.foreach_set('vector',as_buffer(uv))
        attribute(me,'Sky access',module.attr[:,5],kind='FLOAT')
        kind=mat['kind']
        if np.any(kind==K['IRIS']):
            colour,arc=iris_layer(module,faces)
            attribute(me,'Iris pigment',colour)
            attribute(me,'Iris arclength · mm',arc)
        options=np.full(len(kind),-1,np.int32)
        for value in np.unique(kind):
            key=KINDS[value]
            mask=kind==value
            if key in ('WOOD','ROCKSCAN'):
                options[mask]=np.rint(mat['params'][mask,0]).astype(np.int32)
            elif key in ('BRANCH','BARK'):
                options[mask]=(mat['params'][mask,0]<=.26).astype(np.int32)
            elif key in SURFACE_MAP:
                options[mask]=SURFACE_MAP[key]
        unique, slots=np.unique(kind*32+options+1,return_inverse=True)
        for code in unique:
            name=KINDS[code//32]
            index=int(code%32)-1
            surface=self.material(name,index,module.is_instanced)
            me.materials.append(surface)
        me.polygons.foreach_set('material_index',as_buffer(slots,np.int32))
        mean=pigment.mean(axis=0)
        if module.name.startswith('Survey/'):
            mean=np.array((.19,.274,.089))
        if 'roof' in module.name.lower():
            mean=np.array((.149,.231,.218))
        return mean
