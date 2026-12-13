"""Small helpers to construct readable, unbaked Cycles node graphs."""
from collections import defaultdict
import bpy


def rgba(value):
    if isinstance(value,(list,tuple)) and len(value)==3:
        return (*value,1.)
    return value


class Graph:
    def __init__(self,tree):
        self.tree=tree
        tree.nodes.clear()

    def node(self,kind,label='',**props):
        n=self.tree.nodes.new(kind if kind.startswith(('Node','Compositor','GeometryNode','FunctionNode')) else 'ShaderNode'+kind)
        if label:
            n.label=label
        for key,value in props.items():
            setattr(n,key,value)
        return n

    def feed(self,node,key,source):
        dest=node.inputs[key]
        if isinstance(source,bpy.types.NodeSocket):
            self.tree.links.new(source,dest)
        else:
            dest.default_value=rgba(source) if dest.type=='RGBA' else source

    def make(self,kind,label='',**inputs):
        n=self.node(kind,label)
        for key,value in inputs.items():
            self.feed(n,key.replace('_',' '),value)
        return n.outputs[0]

    def attr(self,name,socket='Fac',inst=False):
        n=self.node('Attribute',name,attribute_name=name,attribute_type='INSTANCER' if inst else 'GEOMETRY')
        return n.outputs[socket]

    def op(self,kind,*inputs,label=''):
        n=self.node('Math',label,operation=kind)
        for i,value in enumerate(inputs):
            self.feed(n,i,value)
        return n.outputs[0]

    def vector(self,kind,a,b,label=''):
        n=self.node('VectorMath',label,operation=kind)
        self.feed(n,0,a)
        if b is not None:
            self.feed(n,3 if kind=='SCALE' else 1,b)
        return n.outputs[1 if kind=='DOT_PRODUCT' else 0]

    def split(self,a):
        n=self.node('SeparateXYZ')
        self.feed(n,0,a)
        return tuple(n.outputs)

    def mix(self,f,a,b,kind='MIX',label=''):
        n=self.node('MixRGB',label,blend_type=kind)
        for i,value in enumerate((f,a,b)):
            self.feed(n,i,value)
        return n.outputs[0]

    def blend(self,f,a,b,label=''):
        n=self.node('MixShader',label)
        for i,value in enumerate((f,a,b)):
            self.feed(n,i,value)
        return n.outputs[0]

    def scale(self,value,lo,hi,outlo=0.,outhi=1.,label='',curve='LINEAR'):
        n=self.node('MapRange',label,clamp=True,interpolation_type=curve)
        for key,value in enumerate((value,lo,hi,outlo,outhi)):
            self.feed(n,key,value)
        return n.outputs[0]

    def noise(self,coords,scale,detail=3.,roughness=.6,label='',time=None):
        n=self.node('TexNoise',label)
        if time is not None:
            n.noise_dimensions='4D'
            self.feed(n,'W',time)
        for key,value in zip(('Vector','Scale','Detail','Roughness'),(coords,scale,detail,roughness)):
            self.feed(n,key,value)
        return n.outputs['Fac']

    def layout(self,output):
        """Rank connected nodes from the output, leaving vertical space for exposed values."""
        levels=defaultdict(lambda:-1)
        def visit(n,rank):
            if levels[n]>=rank:
                return
            levels[n]=rank
            for sock in n.inputs:
                for link in sock.links:
                    visit(link.from_node,rank+1)
        visit(output,0)
        for n in list(self.tree.nodes):
            if n not in levels:
                self.tree.nodes.remove(n)
        groups=defaultdict(list)
        for n,rank in levels.items():
            groups[rank].append(n)
        for rank,nodes in groups.items():
            y=280
            for n in nodes:
                width=202
                height=125+23*(sum(1 for s in n.inputs if s.enabled)+len(n.outputs))
                if n.type=='BSDF_PRINCIPLED':
                    height=845
                    width=246
                if n.type in {'TEX_IMAGE','TEX_NOISE','VALTORGB'}:
                    height=425
                    width=238
                if n.type in {'ATTRIBUTE','TEX_COORD'}:
                    height=267
                n.width=width
                n.location=(660-rank*303,y)
                y-=height+39

    def material(self,shader,volume=None):
        out=self.node('OutputMaterial')
        self.feed(out,'Surface',shader)
        if volume:
            self.feed(out,'Volume',volume)
        self.layout(out)
