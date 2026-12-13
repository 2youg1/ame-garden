"""Translate species markings and the film's grain-aligned UVs to editable layers."""
import numpy as np
from stream import K

def curve(a,b,x):
    t=np.clip((x-a)/(b-a),0,1)
    return t*t*(3-2*t)

def paint(layer,faces):
    mat=layer.mat
    kinds=mat['kind']
    color=np.array(mat['rgb'],np.float32)
    present=set(kinds)
    for name in ('IRIS','FISH','KOIFIN','ABDOMEN','CHITIN','FACET_EYE','COROLLA'):
        if K[name] not in present:
            continue
        m=kinds==K[name]
        u,v=layer.attr[faces[m],3:5].mean(axis=1).T
        a,b=mat['params'][m].T
        col=color[m]
        def mix(rgb,amount):
            weight=np.asarray(amount,dtype=np.float32)[:,None]
            col[:]=col*(1-weight)+np.array(rgb,dtype=np.float32)*weight
        if name=='IRIS':
            x=np.abs(u)
            fall=a<.5
            var=.094*np.sin(u*47+v*6+b)
            base=curve(.72,.29,v+.16*x+var)
            nectar=curve(.486,.393,v+.19*u*u)*curve(.22,.11,x-.032-.039*np.sin(v*8))
            mix((.92,.79,.97),.79*base*fall)
            mix((1.,.58,.012),nectar*fall)
            mix((.65,.51,1.),(a==1)*(.22+.43*base))
            mix((.95,.89,.97),(a==2)*(.34+.35*base))
            veins=curve(.79,1.,np.cos((u+.026*np.cos(4*v+b))*(46.+v*13)+.11*np.sin(v*27)))
            col*=1-(veins*(1-nectar))[:,None]*np.array((.51,.45,.24))
        elif name=='FISH':
            x,up=np.sin(v),np.cos(v)
            noise=.031*np.sin(56*u+5*v)+.014*np.sin(173*u-11*v)
            t=u+noise
            col[:]=(.95,.89,.714)
            hi=np.zeros_like(x)
            for pos,radius,off,w in ((.142,.109,-.09,.91),(.392,.094,.31,.73),
                                     (.651,.137,-.11,1.13),(.818,.05,.21,.58)):
                e=((t-pos-.023*x)/radius)**2+((x-off)/w)**2+.31*(1-up)
                hi=np.maximum(hi,curve(1.06,.92,e))
            mix((.98,.057,.011),np.maximum(hi*(a==0),((a==3)&(u<.2))|(a==4)))
            mix((.95,.57,.097),a==1)
            mix((.24,.38,.39),a==2)
            mix((.016,.024,.029),((a==2)|((a==3)&(u>.19)))*curve(.32,.61,np.sin(t*27+np.cos(v))))
            mix((.77,.75,.68),curve(-.21,-.91,up))
        elif name=='KOIFIN':
            mix((.86,.65,.39),np.ones_like(a))
            mix((.04,.062,.076),a==2)
        elif name=='ABDOMEN':
            col[:]=(.009,.017,.019)
            mix((.036,.36,.24),curve(-.16,-.26,np.cos(u)))
            mix((.012,.47,.94),(a==8)|((a==9)&(np.cos(u)<.2)))
            mix((.004,.011,.017),curve(.08,0.,v)+curve(.88,.98,v))
        elif name=='FACET_EYE':
            mix((.004,.011,.018),curve(.54,.42,v))
        elif name=='CHITIN':
            r=np.cos(np.pi*v)+.51*np.cos(2*np.pi*u)*np.sin(np.pi*v)
            mix((.013,.016,.025),(a==4)*(((r>.28)&(r<.52))|(r>.75)))
        elif name=='COROLLA':
            mix((.32,.007,.062),curve(.74,.998,np.sin(u*58+np.sin(v*13)))*curve(.83,.31,v)*.7)
        color[m]=col
    return color

def uv_for_cycles(layer,faces):
    uv=layer.attr[faces,3:5].copy()
    kind=layer.mat['kind']
    present=set(kind)
    for name in ('SEAT','POST','BRANCH','BARK','VERDIGRIS','CAST','EARTH','QUARTZ','WOOD','HEARTWOOD',
                 'ENDGRAIN','STONE','ROCKSCAN','TILE','WETSOIL','SNOW','SILT'):
        if K[name] not in present:
            continue
        take=kind==K[name]
        a,b=layer.mat['params'][take].T
        u,v=np.moveaxis(uv[take],-1,0)
        if name=='SEAT':
            u,v=u*.581+a[:,None],(np.floor(a[:,None]*12)+.46+.335*v)/13.
        elif name=='POST':
            u,v=v*.55,(u*2.64+1)*a[:,None]
        elif name in {'BRANCH','BARK'}:
            u*=np.maximum(.38,a*3.46)[:,None]
            v*=.556
        elif name=='VERDIGRIS':
            p=layer.p[faces[take]]
            u,v=p[:,:,0]*.417,p[:,:,2]*.417
        elif name in {'CAST','WETSOIL','SILT'}:
            u,v=u*.67,v*.67
        elif name=='SNOW':
            p=layer.p[faces[take]]
            u,v=p[:,:,0]*.79,p[:,:,2]*.79
        uv[take,:,0]=u
        uv[take,:,1]=1-v
    return uv


def iris_layer(layer,faces):
    """Pigment and two arclengths on undeformed tissue, in millimetres."""
    uv=layer.attr[:,3:5]
    u,v=uv.T
    meta=layer.mat
    ids=faces.reshape(-1)
    index=np.zeros(len(uv),np.int32)
    index[ids]=np.repeat(np.arange(len(meta),dtype=np.int32),3)
    hue=meta['rgb'][index].copy()
    kind,seed=meta['params'][index].T
    fall=kind<.5
    spread=np.abs(u)
    fine=.18*np.cos(17*u+4.3*v+seed)+.36*np.sin(u*28.43+seed+v*1.2)
    base=curve(.699,.277,v+.22*spread+.079*fine)
    throat=curve(.34,.061,spread)*curve(.51,.29,v+.086*fine)
    nectar=curve(.485,.39,v+.19*u*u)*curve(.223,.117,spread-.031-.039*np.sin(v*8))
    def mix(rgb,weight):
        w=np.asarray(weight,np.float32)[:,None]
        hue[:]=hue*(1-w)+np.asarray(rgb,np.float32)*w
    mix((.83,.79,.96),np.clip(.73*base+.54*throat,0.,1.)*fall)
    mix((.97,.73,.037),nectar*fall)
    mix((.96,.35,.023),.42*curve(.02,.23,v)*nectar*fall)
    mix((.68,.51,1.),(kind==1)*(.23+.52*curve(.4,.17,v)))
    mix((.93,.93,.97),(kind==2)*(.34+.31*curve(.86,.02,v)))
    tint=(.867+.147*fine+.101*curve(.43,1.,v))
    hue*=tint[:,None]
    # The high-detail falls are regular sheets with v ascending by row.
    # A fixed UV frequency would pinch into dark rays at their thin tips.
    if layer.name.startswith('Shore/05.a'):
        stride=int(np.count_nonzero(v==v[0]))
        if stride<3 or len(uv)%stride:raise ValueError('Invalid iris chart')
        xyz=(layer.p.astype('f8')*1000.).reshape(-1,stride,3)
        middle=stride//2
        arc=np.zeros(xyz.shape[:2])
        arc[:,1:]=np.linalg.norm(np.diff(xyz,axis=1),axis=2).cumsum(axis=1)
        run=np.zeros(len(xyz))
        run[:-1]=np.cumsum(np.linalg.norm(np.diff(xyz[:,middle],axis=0),axis=1)[::-1])[::-1]
        X=arc-arc[:,middle,None]
        Y=np.broadcast_to(run[:,None],X.shape)
        margin=np.minimum(Y,np.minimum(arc,arc[:,-1,None]-arc))
        coords=np.stack((X,Y,margin),axis=-1).reshape(-1,3)
    else:
        coords=np.column_stack((u*17,(1-v)*60,np.minimum((1-spread)*17,(1-v)*60)))
    return hue,coords
