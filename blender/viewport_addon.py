bl_info = {"name":"Ame Garden DXR", "author":"Ame Garden local tools",
           "version":(2,5,0), "blender":(5,3,0), "category":"Render",
           "description":"205 工作台 2 · 全片运镜与独立植被视口"}
import re, bpy, os, ctypes, subprocess, tempfile, time, math
from pathlib import Path
from typing import NamedTuple
from mathutils import Vector
from bpy.props import EnumProperty, IntProperty, FloatProperty, BoolProperty, PointerProperty

ROOT = Path(os.environ.get("AME_GARDEN_ROOT", Path(__file__).resolve().parents[1])).resolve()
RUNTIME = ROOT/'build/runtime'
NATIVE = ROOT/'build/garden-blender-v205.exe'
PORTABLE = RUNTIME/NATIVE.name
# A copied workspace must not assume the build host's ISA is available.
def select_binary():
    stamp=NATIVE.with_suffix('.cpu')
    local=os.environ.get('PROCESSOR_IDENTIFIER','')
    if os.getenv("AME_DXR_PORTABLE")=="1":return PORTABLE
    if local and NATIVE.is_file() and stamp.is_file() and stamp.read_text('utf8').strip()==local:
        return NATIVE
    return PORTABLE
BIN=select_binary()
CUTS=(0,182,342,538,687,902,1074,1203,1364,1544,1724,1910,2115,2258,2394,2535,2712,2864,3043,3223,3358,3571,3810,3990,4350)
NAMES="枫叶 岸边 飘落 小径 横渡 花菖蒲 翅果 避雨 长椅 锦鲤 水流 骤雨 屋檐 铜槽 漫溢 浅滩 雨后 对岸 落花 蓝尾蜻蜓 六月 初雪 足迹 尾声".split()
WIDE_SHOTS={"4","6","8","11","20","22","23"}
OPTICAL_SHOTS={"1","2","3","5","9","10","12","13","14","15","16","18","19"}
FISH_SHOTS={"9","10","15"}
FOG_SHOTS={"4","8","11","17","20","21","22"}
FOLIAGE_SHOTS={"4","8","11","17","20"}|FISH_SHOTS
BATCH_SHOTS=WIDE_SHOTS|OPTICAL_SHOTS|{"0","7","17","21"}
RIPPLE_SHOTS={"23","14","19","0","4","8","9","10","11","15","17","20"}
RAIN_SHOTS={"0","4","6","7","8","11","17","20","23"}
DROP_SHOTS={"4","8","11","20"}
RAIN_LIGHT_SHOTS={"4","6","7","8","11","20"}
OPTIONS=[(str(i),f'{i:02}  {n}',n) for i,n in enumerate(NAMES)]
OVERRIDES=[("exp","曝光","EXPOSURE",1.,20.),("rain","降雨","PRECIP",.7,4.),
 ("vis","雨丝可见度","GARDEN_RAIN_VIS",1.,5.),("water","水面波纹","RINGS",1.,5.),
 ("rf","反射强度","RF",.8,1.),("fill","补光","FILL",1.,5.),
 ("grain","颗粒","GARDEN_GRAIN",0.,10.),("focus","对焦距离 (m)","FOCUS",10.,500.),
 ("iris","光圈半径 (m)","IRIS",.01,.1)]
def span(p):
    i=int(p.shot)
    return CUTS[i+1]-CUTS[i]

class AGSettings(bpy.types.PropertyGroup):
    shot: EnumProperty(name="镜头",items=OPTIONS,default="17")
    backend: EnumProperty(name="渲染后端",items=[
        ("cpu","原版 CPU","Embree 求交与 CPU 着色"),
        ("hybrid","DXR 混合","DXR 光照与可用的批量求交，保留 CPU 材质"),
        ("gpu","GPU 优先","在适用镜头启用 GPU 材质与光学，其他部分保留 CPU")],default="gpu")
    assets: EnumProperty(name="资产精度",items=[
        ("full","原始完整","不裁剪植被"),("balanced","均衡","保留更多画外植被与中景"),
        ("lean","精简","大幅裁剪画外及远景植被，可能改变阴影与倒影"),
        ("custom","自定义 LOD","控制植被保留率与远景叶片网格")],default="full")
    preset: EnumProperty(name="渲染品质",items=[
        ("quick","快速预览","2 采样，品质 0"),("efficient","效率","按镜头使用已测采样预算"),
        ("fidelity","保真","10 采样，品质 0"),("custom","自定义采样","手动控制采样与品质")],default="efficient")
    lod_distance: FloatProperty(name="远景起点 (m)",min=3,max=200,default=24)
    lod_outside: FloatProperty(name="画外保留率",subtype='PERCENTAGE',min=0,max=100,default=10)
    lod_keep: FloatProperty(name="远景保留率",subtype='PERCENTAGE',min=0,max=100,default=49)
    lod_far: FloatProperty(name="极远景保留率",subtype='PERCENTAGE',min=0,max=100,default=23)
    lod_coarse: BoolProperty(name="简化远景叶片网格",default=True)
    gpu_blade_echo: BoolProperty(name="DXR 湿叶反射",description="镜头 13 效率档，批量求交后使用原版遮挡距离、灯光和材质",default=True)
    gpu_film: EnumProperty(name="GPU 像素合成",description="合成已雾化的树叶、枝条及积雪，跨景深层或可见性不确定时回退",items=[
        ("auto","按镜头","根据效率档实测列表启用，其他显卡可用开关复测"),
        ("on","开启","符合条件的像素在 GPU 上合成"),
        ("off","关闭","沿用 CPU 合成路径")],default="auto")
    gpu_camera_fog: BoolProperty(name="GPU 主光线雾化",description="随树叶、细枝和积雪主光线着色一起计算雾，08 和 11 包含雨幕及贴水薄雾，22 另积分屋檐遮挡",default=True)
    stone_detail: BoolProperty(name="实验性石材细节",description="镜头 06、07 交给 GPU 计算切面磨损和矿物纹理。实测性能随场景和设备波动",default=False)
    single_shade: BoolProperty(name="平坦区域单次着色",description="四或六采样命中同一三角形、深度差很小时只着色一次，可能影响细微高光",default=True)
    water_budget: BoolProperty(name="GPU 水面自适应着色",description="水面采样齐全、法线及反射命中相近时保留两次着色。保留每条反射射线",default=True)
    gpu_tile_grain: BoolProperty(name="GPU 石材纹理",description="镜头 06 的石材底色、污渍和矿物斑点。保留原水膜与倒影材质",default=True)
    gpu_terrace: BoolProperty(name="GPU 水洼反射与地表优化",description="镜头 07，跳过完全被覆盖的旧地表。水洼倒影单独求交并保留原材质",default=True)
    gpu_echo: BoolProperty(name="GPU 湿地面反射求交",description="06 和 07 效率档 4 采样，20 效率档 6 采样且开启倒影前景。20 的提前停止采样使用反射叠加前的底色",default=True)
    gpu_echo_light: BoolProperty(name="GPU 倒影材质",description="镜头 07，倒影使用简化材质、三角面法线与近似雾，省略独立动态物体，未命中时保留原版天空",default=True)
    gpu_wood_echo: BoolProperty(name="同时处理湿木材反射",description="与地面共用反射批次，带水珠或非线性调色的木材保持 CPU 计算",default=True)
    gpu_spill_drop: BoolProperty(name="GPU 溢流雨滴光路",description="镜头 14 效率档，GPU 计算椭球雨滴的反射、折射及光照，CPU 按快门顺序叠加雨丝",default=True)
    parallel_hits: BoolProperty(name="并行整理主光线命中",description="CPU 分块整理 GPU 返回的材质数据和水面反射任务。小批次、岩石细节和压缩数据自动使用串行路径",default=True)
    gpu_terrace_segments: BoolProperty(name="GPU 庭院雨滴分段",description="镜头 07 效率档四采样，GPU 计算雨滴遮挡、内部反射和折射。关闭后由 CPU 生成出射光线，保留 GPU 出射求交与光照",default=True)
    gpu_terrace_hedge: BoolProperty(name="GPU 近景灌木",description="镜头 07 试验项。复用叶脉贴图和四点光照，消耗额外显存",default=False)
    gpu_terrace_canopy: BoolProperty(name="GPU 庭院树冠",description="效率档镜头 06 和 07，使用 GPU 地表数据计算叶片透光，近景灌木默认由 CPU 着色",default=True)
    gpu_ground: BoolProperty(name="GPU 地表近距遮挡",description="镜头 06 和 07，主光线命中静态泥土和碎石时计算 4.4 厘米内的遮挡",default=True)
    gpu_mist: BoolProperty(name="GPU 雾气积分",description="镜头 17 复用树冠阴影图计算雾气，细窄光束仍由 CPU 处理",default=True)
    gpu_twig: BoolProperty(name="GPU 枝条着色",description="包含树皮、苔藓和简化细枝反射，需开启树冠着色",default=True)
    custom: BoolProperty(name="使用 Blender 活动相机",default=False)
    samples: IntProperty(name="采样",min=1,max=512,default=10)
    quality: IntProperty(name="品质",min=0,max=3,default=0)
    threads: IntProperty(name="CPU 线程",min=1,max=min(32,os.cpu_count() or 8),default=min(8,os.cpu_count() or 8))
    rays: EnumProperty(name="主光线与水面反射",items=[
        ("auto","自动","根据实测选择 DXR 或 Embree"),
        ("1","优先 DXR","固定快门下批量计算世界几何，动态物体仍用 CPU"),
        ("0","Embree","主光线与反射回到 CPU，保留 DXR 光照")],default="auto")
    secondary_wind: BoolProperty(name="简化次级射线风动",description="仅 CPU 的次级反射、雨滴和局部遮挡使用原始风动姿态。GPU 主画面与池面倒影仍逐帧更新。镜头 18 独立更新花瓣几何。会额外占用内存，实测值见统计面板",default=True)
    gpu_refit: BoolProperty(name="复用风动网格加速结构",description="复用场景时，仅更新风动三角形包围盒。若有异常可关闭以完整重建",default=True)
    gpu_glints: BoolProperty(name="GPU 枫树池面高光",description="镜头 00 在计算波纹时合并林冠透光和闪光",default=True)
    gpu_koi_depth: BoolProperty(name="GPU 鱼池折射深度",description="沿折射光线迭代寻找池底，接触水面的局部区域沿用 CPU。需要 GPU 水面材质及波纹",default=True)
    gpu_water_sun: BoolProperty(name="GPU 水面阴影",description="镜头 23 在生成倒影时查询阴影，三种水纹各用 8 位，日照用 6 位",default=True)
    gpu_water_detail: BoolProperty(name="GPU 水面材质",description="在计算倒影时生成浅滩、光斑和鱼池弧纹等纹理，保留原版的混色和遮挡",default=True)
    gpu_ripples: BoolProperty(name="GPU 水面波纹",description="支持水面批处理镜头的波纹、法线和倒影方向。镜头 17 开启 GPU 倒影树冠着色后也计算水面底色、阴影和闪光",default=True)
    gpu_foliage: BoolProperty(name="GPU 树冠着色",description="04、08、11、17 及效率档 09、10、15、20 的树冠与环境叶片，需要 GPU 主光线生成",default=True)
    gpu_mirror_material: BoolProperty(name="GPU 倒影树冠着色",description="池面倒影里的树冠和环境叶片，关闭时保留 DXR 求交",default=True)
    gpu_snow: BoolProperty(name="GPU 积雪着色",description="21 远景积雪，22 近景脚印与冰晶。薄雪沿用 CPU 材质",default=True)
    gpu_mirror_snow: BoolProperty(name="GPU 倒影积雪着色",description="冬景水面倒影直接复用静态积雪着色，关闭后仍保留 GPU 水面波浪和池底",default=True)
    gpu_swell: BoolProperty(name="GPU 冬景水面",description="镜头 21 合并波浪采样、岸边遮蔽、反射和折射，需 GPU 主光线、积雪阴影图和池底着色",default=True)
    gpu_pond: BoolProperty(name="GPU 池底着色",description="镜头 21 配合 DXR 反射求交，使用简化的池底漫反射材质",default=True)
    gpu_rock: BoolProperty(name="GPU 岩石表面",description="镜头 17 扫描岩石的纹理、法线和水膜，首次约增加 217 MiB 显存",default=True)
    winter_leaves: BoolProperty(name="GPU 冬景树冠",description="镜头 21，复用积雪光照表计算树冠叶脉、蜡质反光和覆雪",default=True)
    winter_mirror: BoolProperty(name="GPU 冬景倒影树冠",description="镜头 21，在冬景水面求交时计算倒影中的树冠",default=True)
    winter_rock: BoolProperty(name="GPU 冬景岩石（实验）",description="镜头 21 额外占用约 242 MiB，连续预览可能变慢",default=False)
    gpu_shelf: BoolProperty(name="GPU 池底光照",description="镜头 00 的池底纹理、光线衰减和水下散射。水草仍由 CPU 处理",default=True)
    gpu_cone: BoolProperty(name="GPU 反射滤波",description="镜头 00 的反射模糊、近岸遮挡和焦点。需要 GPU 池底光照",default=True)
    gpu_maple_paint: BoolProperty(name="GPU 池面着色",description="镜头 00，按原版公式计算镜面、池水颜色和散射，依赖动态枫树和 GPU 高光",default=True)
    gpu_crown: BoolProperty(name="GPU 动态枫树",description="镜头 00 效率档，使用 DXR 计算动态树冠、枝叶透光、水草受光和倒影预计算。少数次级路径忽略枫树或雨滴遮挡",default=True)
    gpu_budget: BoolProperty(name="GPU 自适应着色",description="效率档对同一三角形且深度相近的采样减少重复着色，细小反光可能变化",default=True)
    gpu_petal: BoolProperty(name="GPU 花瓣细节",description="镜头 18，沿花瓣原始纹理坐标求花脉、斑点和表皮细胞",default=True)
    gpu_petal_window: BoolProperty(name="GPU 花瓣透光阴影",description="固定快门下计算透过多层花瓣到达木座的彩色光照",default=True)
    gpu_folded: BoolProperty(name="DXR 水面反射与折射",description="镜头 02 和 03 效率档，第一层求交使用 GPU，包括 02 入水时的水下网格，更深的反弹保留原算法",default=True)
    gpu_windows: BoolProperty(name="GPU 倒影光源",description="镜头 02 在首层反射求交时计算天空光斑，日照强度按帧更新。每条反射光线增加 4 字节回读",default=True)
    gpu_tide: BoolProperty(name="GPU 透射光",description="镜头 02 在首层光线求交时计算水下亮度和阴影，要求效率档 4 采样和合并起点",default=True)
    gpu_pairs: BoolProperty(name="合并光线起点",description="镜头 02、03 的反射和折射共用起点，每对减少 20 字节上传",default=True)
    wet_reduce: BoolProperty(name="实验性水量汇总",description="复用网格并在 GPU 分组求和，回读更少，本机实测未提速",default=False)
    gpu_wet_volume: BoolProperty(name="GPU 水量求解",description="小径水面由 GPU 估算等值面偏移，CPU 核验最终体积",default=True)
    gpu_live_mirror: BoolProperty(name="DXR 倒影前景",description="把快门内位置固定的前景纳入倒影，移动网格保留 CPU 补交",default=True)
    gpu_actors: BoolProperty(name="DXR 动态前景",description="效率档用快门中点近似动态网格，保留水下和偏移光圈补交",default=True)
    stand_geometry: BoolProperty(name="GPU 复用植被网格",description="固定拓扑的植被按物种共享端点与索引。相同姿态直接复用加速结构，变化姿态由 GPU 插值更新",default=True)
    resident_pose: BoolProperty(name="GPU 常驻风动姿态",description="固定端点的风动使用 GPU 插值，省去重复上传。动态风场或小批次沿用原路径",default=True)
    surface_patterns: BoolProperty(name="GPU 地表与木材纹理",description="主光线命中后在显存内计算木柱、木板与地表的程序纹理，纹理坐标使用 16 位定点重心权重",default=False)
    adapter: IntProperty(name="DXGI 显卡编号",description="按高性能顺序编号，从 0 开始。-1 自动选择支持 DXR 1.1 与 SM 6.5 的设备",min=-1,max=31,default=-1)
    ray_limit: EnumProperty(name="每批光线数上限",items=[
        ("auto","自动","按显存预算调节，最高 524288"),
        ("262144","262144","中等批次，受显存预算限制"),
        ("131072","131072","小批次，减少临时缓冲占用")],default="auto")
    pipeline: EnumProperty(name="主光线流水线",items=[
        ("auto","自动","按首批 GPU 时间决定是否提前提交"),
        ("1","开启","CPU 着色时 GPU 追踪下一批主光线"),
        ("0","关闭","串行处理，供排查和性能对照")],default="auto")
    gpu_camera: BoolProperty(name="GPU 生成主光线",description="原片支持自动批量求交的镜头，按相机参数在显卡生成求交射线",default=True)
    gpu_lens: BoolProperty(name="GPU 景深",description="原片机位已验证镜头的五层景深，宽度 480 到 1920",default=True)
    full_rain: BoolProperty(name="完整雨滴折射角度",description="镜头 07 保留完整角度采样，继续使用 GPU 雨丝合成",default=False)
    gpu_drop_segments: BoolProperty(name="GPU 雨滴遮挡与表面采样",description="将快门分段遮挡、雨滴表面采样及能量累加交给 GPU。需要主光线和固定快门前景，关闭后仍可使用 GPU 内部折射",default=True)
    gpu_drop_light: BoolProperty(name="GPU 雨滴内部光路",description="效率档使用 GPU 计算雨滴内部折射与反射，最多 8 次内部反弹。关闭后由 CPU 生成出射光线",default=True)
    gpu_rain_light: BoolProperty(name="GPU 雨滴光照",description="按三角面近似法线，追踪透叶、天空和水面反射，雨滴倒影省略独立动态物体",default=True)
    gpu_rain_paths: BoolProperty(name="GPU 雨滴出射光线",description="使用主光线加速结构计算出射光线第一次命中",default=True)
    gpu_rain: BoolProperty(name="GPU 雨滴成像",description="适用镜头降低水滴光学采样，GPU 合成雨丝，轨迹仍在 CPU",default=True)
    reuse: BoolProperty(name="复用场景 · 空闲 75 秒释放",default=True)
    controls: BoolProperty(name="覆盖原片参数")
for k,name,var,val,limit in OVERRIDES:
    AGSettings.__annotations__["use_"+k]=BoolProperty(name="覆盖"+name)
    AGSettings.__annotations__[k]=FloatProperty(name=name,min=.001 if k=="focus" else 0.,max=limit,default=val,precision=5)

def pose(scene):
    obj=scene.camera
    if not obj or obj.type!='CAMERA':
        raise ValueError("请选择活动相机")
    c=obj.data
    if c.type!='PERSP' or c.shift_x or c.shift_y:
        raise ValueError("仅支持无偏移的透视相机")
    def xyz(v): return Vector((v.x,v.z,-v.y))
    m=obj.matrix_world
    eye=xyz(m.translation)
    d=xyz(-m.col[2].xyz).normalized()
    r=xyz(m.col[0].xyz).normalized()
    base=d.cross(Vector((0,0,1) if abs(d.y)>.99999 else (0,1,0))).normalized()
    roll=math.degrees(math.atan2(d.dot(base.cross(r)),base.dot(r)))
    v=c.view_frame(scene=scene)[0]
    fov=math.degrees(2*math.atan(abs(v.x/v.z)))
    dof=c.dof
    focus=abs((xyz(dof.focus_object.matrix_world.translation)-eye).dot(d)) if dof.focus_object else dof.focus_distance
    radius=c.lens/(2000*dof.aperture_fstop) if dof.use_dof else 0
    return ' '.join(format(n,'.10g') for n in (*eye,*(eye+d),fov,max(.001,focus),radius,roll))

def free_ram(kernel):
    status=(ctypes.c_uint64*8)()
    status[0]=64
    if not kernel.GlobalMemoryStatusEx(ctypes.byref(status)):
        raise ctypes.WinError()
    return status[2]/2**30

# Authoring settings remain untouched when switching to the fast profile.
# Only the sampling budget changes. Never replace the film's geometry here.
def load_profile():
    import json
    try:
        table=json.loads((ROOT/"tools/efficiency.json").read_text("utf-8-sig"))
        samples=table["samples"]
        if table["version"]!=1 or not isinstance(samples,dict) or not all(
                k in {item[0] for item in OPTIONS} and type(n) is int and 1<=n<=10
                for k,n in samples.items()):
            raise ValueError("Invalid shot profile")
        def shots(key):
            return {str(i) for i in table.get(key,[]) if str(i) in samples}
        return samples,shots("adaptive_shots"),shots("single_shots"),shots("water_budget_shots"),shots("film_resolve_shots")
    except (OSError,KeyError,TypeError,ValueError) as exc:
        print("Ame Garden profile unavailable, using 10 samples",exc)
        return {},set(),set(),set(),set()

PROFILE,ADAPTIVE_SHOTS,SINGLE_SHOTS,WATER_SHOTS,FILM_SHOTS=load_profile()

def render_options(p):
    mode="original" if p.backend=="cpu" else "fidelity"
    if p.preset=="custom":return mode,p.samples,p.quality
    if p.preset=="quick":return mode,2,0
    if p.preset=="efficient" and not p.custom:return mode,PROFILE.get(p.shot,10),0
    return mode,10,0

def gpu_options(p):
    return p.backend=="gpu" and not p.custom and p.shot in PROFILE and render_options(p)[2]==0

def asset_options(p):
    result={"GARDEN_ASSETS":p.assets}
    if p.assets=="custom":
        result.update(GARDEN_LOD_DISTANCE=str(p.lod_distance),GARDEN_LOD_OUTSIDE=str(p.lod_outside/100),
                      GARDEN_LOD_KEEP=str(p.lod_keep/100),GARDEN_LOD_FAR=str(min(p.lod_keep,p.lod_far)/100),
                      GARDEN_LOD_COARSE=str(int(p.lod_coarse)))
    return result

REASONS={
    "original":"原版 CPU", "manual_cpu":"指定 CPU 求交", "shutter":"高品质快门",
    "special_lens":"专用镜头", "special_path":"动态光路或特殊通道",
    "auto_shot":"当前镜头自动选择 CPU", "small_batch":"采样或宽度偏低",
    "cached_still":"单帧命中光照缓存", "device":"DXR 不可用", "fallback":"批处理失败，回退 CPU",
    "dxr":"DXR 世界求交 + CPU 前景", "no_reuse":"关闭复用的自动单帧"
}
class Stats(NamedTuple):
    shot:str
    frame:int
    seconds:float
    warm:bool
    primary:int
    reflect:int
    reason:str
    light:str
    trace:float
    optics:float
    setup:float
    batch:float
    samples:int
    rain:bool
    cpu_samples:float
    defocus:float
    rain_image:float
    bloom:float
    gpu_clock:bool
    gpu_primary:float
    gpu_reflect:float
    gpu_post:float
    lens_gpu:bool
    rain_gpu:bool
    generated:int
    pond_rays:int
    pond_seconds:float
    snow_hits:int
    leaves:int
    mirror_leaves:int
    refit:bool
    wind_faces:int
    wave_normals:int
    wave_colors:int
    secondary_bytes:int
    cpu_wind:float
    mirror_snow:int
    rock_primary:int
    rock_mirror:int
    rock_batch:float
    rock_gpu:float
    twig_primary:int
    twig_mirror:int
    assets:str
    total:int
    removed:int
    simplified:int
    mist_gpu:bool
    mist_batch:float
    ground_ao:int
    echoes:int
    wood_echoes:int
    rain_paths:int
    rain_lit:int
    echo_lit:int
    evaluated:int
    used:int
    saved:int
    drop_samples:int
    wet_cells:int
    live_faces:int
    mirror_live:bool
    fold_air:int
    fold_wet:int
    queue_span:float
    fence_wait:float
    submits:int
    film_pixels:int
    primary_fog:int
    tile_grain:int
    pool_rays:int
    shell_faces:int
    petal_hits:int
    petal_cells:int
    flower_faces:int
    rain_segments:int
    rain_dispatches:int
    spray_hits:int
    koi_rings:int
    koi_depth:int
    adapter:int
    vram_mb:int
    budget_mb:int
    camera_limit:int
    queued_rays:int
    pose_vertices:int
    pose_reused:bool
    pattern_hits:int
    stand_vertices:int
    stand_reuse:int
    stand_refit:int
    stand_bytes:int
    upload_bytes:int
    read_bytes:int
    primary_bytes:int
    local_bytes:int
    budget_bytes:int
    shelf_hits:int
    cone_hits:int
    terrace_single:int
    water_groups:int
    window_samples:int
    tide_samples:int
    path_pairs:int
    water_sun:int
    closing_masks:int
    wet_read:int
    spill_drops:int
    spill_probes:int
    decode_parallel:int

def fields(report,prefix):
    # Missing or extended diagnostics must never invalidate valid pixels.
    line=next((x for x in reversed(report.splitlines()) if x.startswith(prefix+" ")),"")
    return dict(item.split("=",1) for item in line.split()[1:] if "=" in item)

def stats_for(worker,frame,seconds,warm,report):
    light=fields(report,"AG_LIGHT_V1")
    worker.light=light.get("source",worker.light)
    worker.rain |= "validated rain flight cache" in report
    worker.lod.update(fields(report,"AG_LOD_V1"))
    m=fields(report,"AG_FRAME_V1")
    m.update(worker.lod)
    worker.device.update(fields(report,"AG_DEVICE_V1"))
    m.update(worker.device)
    pose=fields(report,"AG_POSE_V1")
    m["pose_vertices"]=pose.get("pose_vertices",0)
    m["pose_reused"]=pose.get("reused",0)
    m.update(fields(report,"AG_MEMORY_V1"))
    m.update(fields(report,"AG_TRANSFER_V1"))
    stand=fields(report,"AG_STAND_V1")
    for key,field in (("stand_vertices","stand_vertices"),("stand_reuse","reused"),("stand_refit","refit"),("stand_bytes","resident_bytes")):
        m[key]=stand.get(field,0)
    m["pattern_hits"]=fields(report,"AG_PATTERN_V1").get("pattern_hits",0)
    m["queued_rays"]=fields(report,"AG_PIPE_V1").get("queued_rays",0)
    m.update(fields(report,"AG_STAGE_V1"))
    m.update(fields(report,"AG_QUEUE_V1"))
    m.update(fields(report,"AG_FOG_V1"))
    spill=fields(report,"AG_SPILL_DROP_V1")
    if spill.get("gpu")=="1":
        m["spill_drops"]=spill.get("drops",0)
        m["spill_probes"]=spill.get("probes",0)
    m["decode_parallel"]=sum(line.startswith("AG_DECODE_V1 ") and " parallel=1 " in line for line in report.splitlines())
    segment=fields(report,"AG_SEGMENT_V1")
    koi=fields(report,"AG_KOI_V1")
    m["koi_rings"]=koi.get("koi_rings",0)
    m["koi_depth"]=koi.get("koi_depth",0)
    m["spray_hits"]=fields(report,"AG_SPRAY_V1").get("spray_hits",0)
    m["rain_segments"]=segment.get("segments",0)
    m["rain_dispatches"]=segment.get("dispatches",0)
    m["flower_faces"]=fields(report,"AG_FLOWER_V1").get("flower_faces",0)
    m["petal_hits"]=fields(report,"AG_PETAL_V1").get("petal_hits",0)
    m["petal_cells"]=fields(report,"AG_WINDOW_V1").get("cells",0)
    m["shell_faces"]=fields(report,"AG_SHELL_V1").get("uploaded",0)
    for field in ("shelf","cone"):
        m[field+"_hits"]=sum(int(n) for n in re.findall(r"^AG_PAINT_V1 .*?\b"+field+r"=(\d+)",report,re.M))
    m.update(fields(report,"AG_TAP_V1"))
    m.update(fields(report,"AG_WATER_GROUPS_V1"))
    m["tile_grain"]=fields(report,"AG_TILE_V1").get("grain",0)
    m["pool_rays"]=sum(int(n) for n in re.findall(r"^AG_TERRACE_V1 pools=(\d+)",report,re.M))
    m.update(fields(report,"AG_CAMERA_V1"))
    m.update(fields(report,"AG_POND_V1"))
    m.update(fields(report,"AG_SNOW_V1"))
    m.update(fields(report,"AG_FOLIAGE_V1"))
    m.update(fields(report,"AG_WIND_V1"))
    m.update(fields(report,"AG_RIPPLE_V1"))
    m.update(fields(report,"AG_ROCK_V1"))
    m.update(fields(report,"AG_TWIG_V1"))
    m.update(fields(report,"AG_MIST_V1"))
    m.update(fields(report,"AG_GROUND_V1"))
    m.update(fields(report,"AG_ECHO_V1"))
    m.update(fields(report,"AG_RAIN_PATH_V1"))
    m["drop_samples"]=fields(report,"AG_DROP_V1").get("samples",0)
    m.update(fields(report,"AG_USAGE_V1"))
    actor_info=fields(report,"AG_ACTOR_V1")
    m["live_faces"]=actor_info.get("dxr_live",0)
    m["mirror_live"]=actor_info.get("mirror",0)
    m.update(fields(report,"AG_CLOSING_V1"))
    m["film_pixels"]=sum(map(int,re.findall(r"^AG_FILM_V1 pixels=(\d+)",report,re.M)))
    m["water_sun"]=sum(map(int,re.findall(r"^AG_WATER_SUN_V1 paths=(\d+)",report,re.M)))
    m["window_samples"]=sum(map(int,re.findall(r"^AG_WINDOW_V1 window_samples=(\d+)",report,re.M)))
    m["tide_samples"]=sum(map(int,re.findall(r"^AG_TIDE_V1 tide_samples=(\d+)",report,re.M)))
    m["path_pairs"]=sum(int(n) for n in re.findall(r"^AG_PAIR_V1 path_pairs=(\d+)",report,re.M))
    m["wet_read"]=sum(int(n) for n in re.findall(r"^AG_WET_V1 .*?wet_read=(\d+)",report,re.M))
    m["wet_cells"]=sum(int(n) for n in re.findall(r"^AG_WET_V1 cells=(\d+)",report,re.M))
    batches=re.findall(r"^AG_FOLD_V1 air=(\d+) wet=(\d+)",report,re.M)
    m["fold_air"]=sum(int(a) for a,b in batches)
    m["fold_wet"]=sum(int(b) for a,b in batches)
    m.update(fields(report,"AG_WORLD_V2"))
    reason=m.get("reason","unknown")
    if reason=="manual_cpu" and worker.single: reason="no_reuse"
    def number(key,kind=float):
        try:return kind(m.get(key,0))
        except (TypeError,ValueError):return 0
    return Stats(worker.key[0][1],frame+1,seconds,warm,number("primary",int),number("reflection",int),
                 reason,worker.light,number("exposure"),number("optics"),number("setup"),number("batch"),
                 int(worker.key[0][5]),worker.rain,number("cpu_samples"),number("defocus"),
                 number("rain"),number("bloom"),bool(number("gpu_clock",int)),number("gpu_primary"),
                 number("gpu_reflect"),number("gpu_post"),bool(number("lens_gpu",int)),bool(number("rain_gpu",int)),number("generated",int),
                 number("rays",int),number("gpu"),number("shaded",int),number("leaves",int),number("mirror_leaves",int),
                 bool(number("refit",int)),number("faces",int),number("normals",int),number("colors",int),
                 number("bytes",int),number("embree"),number("mirror_snow",int),
                 number("rock_primary",int),number("rock_mirror",int),number("rock_batch"),number("rock_gpu"),
                 number("twig_primary",int),number("twig_mirror",int),
                 m.get("assets","full"),number("total",int),number("removed",int),number("simplified",int),
                 bool(number("mist_gpu",int)),number("mist_batch"),number("ground_ao",int),number("echoes",int),number("wood_echoes",int),number("paths",int),number("rain_lit",int),number("echo_lit",int),number("evaluated",int),number("used",int),number("saved",int),number("drop_samples",int),number("wet_cells",int),number("live_faces",int),bool(number("mirror_live",int)),number("fold_air",int),number("fold_wet",int),number("queue_span"),number("fence_wait"),number("submits",int),number("film_pixels",int),number("primary_fog",int),number("tile_grain",int),number("pool_rays",int),number("shell_faces",int),number("petal_hits",int),number("petal_cells",int),number("flower_faces",int),number("rain_segments",int),number("rain_dispatches",int),number("spray_hits",int),number("koi_rings",int),number("koi_depth",int),
                 number("adapter",int),number("vram_mb",int),number("budget_mb",int),number("camera_limit",int),number("queued_rays",int),
                 number("pose_vertices",int),bool(number("pose_reused",int)),number("pattern_hits",int),
                 number("stand_vertices",int),number("stand_reuse",int),number("stand_refit",int),number("stand_bytes",int),
                 number("upload_bytes",int),number("read_bytes",int),number("primary_bytes",int),number("local_bytes",int),number("budget_bytes",int),
                 number("shelf_hits",int),number("cone_hits",int),number("terrace_single",int),number("water_groups",int),
                 number("window_samples",int),number("tide_samples",int),number("path_pairs",int),number("water_sun",int),number("closing_masks",int),number("wet_read",int),
                 number("spill_drops",int),number("spill_probes",int),number("decode_parallel",int))

# Give a dedicated Windows job ownership of this child only. Windows closes
# the last job handle on host exit, including abnormal Blender termination.
def own_child(process):
    from ctypes import wintypes as w
    class Limits(ctypes.Structure):
        _fields_=[("process_time",ctypes.c_int64),("job_time",ctypes.c_int64),("flags",w.DWORD),
                  ("min_ws",ctypes.c_size_t),("max_ws",ctypes.c_size_t),("active",w.DWORD),
                  ("affinity",ctypes.c_size_t),("priority",w.DWORD),("scheduling",w.DWORD)]
    class Extended(ctypes.Structure):
        _fields_=[("basic",Limits),("io",ctypes.c_uint64*6),("memory",ctypes.c_size_t*4)]
    kernel=ctypes.WinDLL("kernel32",use_last_error=True)
    kernel.CreateJobObjectW.argtypes=[ctypes.c_void_p,w.LPCWSTR]
    kernel.CreateJobObjectW.restype=w.HANDLE
    kernel.SetInformationJobObject.argtypes=[w.HANDLE,w.INT,ctypes.c_void_p,w.DWORD]
    kernel.AssignProcessToJobObject.argtypes=[w.HANDLE,w.HANDLE]
    kernel.CloseHandle.argtypes=[w.HANDLE]
    handle=kernel.CreateJobObjectW(None,None)
    if not handle: raise ctypes.WinError(ctypes.get_last_error())
    try:
        config=Extended()
        config.basic.flags=0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        if not kernel.SetInformationJobObject(handle,9,ctypes.byref(config),ctypes.sizeof(config)):
            raise ctypes.WinError(ctypes.get_last_error())
        if not kernel.AssignProcessToJobObject(handle,int(process._handle)):
            raise ctypes.WinError(ctypes.get_last_error())
        return lambda:kernel.CloseHandle(handle)
    except BaseException:
        kernel.CloseHandle(handle)
        raise

# At most one warm scene in this Blender. No timers or Python background threads.
_worker=None
_busy=False
_last_stats=None

class Worker:
    def __init__(self,cmd,env,key,single):
        self.single=single
        self.light="unknown"
        self.lod={}
        self.device={}
        self.rain=False
        self.disown=None
        self.job=None
        self.key=key
        self.log=tempfile.TemporaryFile()
        self.last=0
        self.warned=False
        try:
            self.job=subprocess.Popen(cmd,cwd=ROOT,env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                stderr=self.log,creationflags=subprocess.CREATE_NO_WINDOW,bufsize=0)
            try:
                self.disown=own_child(self.job)
            except (OSError,AttributeError) as exc:
                print("Ame Garden job unavailable; one frame only",exc)
        except BaseException:
            if self.job is not None:
                self.job.kill()
                self.job.wait()
            self.log.close()
            raise
    def close(self):
        try:
            if self.job.poll() is None: self.job.terminate()
            self.job.wait()
        finally:
            if self.disown: self.disown()
            self.job.stdout.close()
            self.job.stdin.close()
            self.log.close()
    def report(self):
        self.log.seek(0)
        report=self.log.read().decode('utf8',errors='replace')
        self.log.seek(0)
        self.log.truncate()
        self.warned |= 'DXR unavailable' in report or 'Canopy fallback' in report
        return report
    def request(self,engine,kernel,frame,size,mode,warm):
        import msvcrt, struct
        start=time.monotonic()
        self.job.stdin.write(struct.pack('<i',frame))
        handle=ctypes.c_void_p(msvcrt.get_osfhandle(self.job.stdout.fileno()))
        ready=ctypes.c_ulong()
        pixels=bytearray(size+1)
        view=memoryview(pixels)
        last_poll=0
        while view:
            now=time.monotonic()
            if now-last_poll>.12:
                if engine.test_break(): return None
                if free_ram(kernel)<2: raise RuntimeError("可用内存低于 2 GiB，已停止渲染")
                state='复用场景' if warm else '新场景'
                engine.update_stats("Ame Garden",f"{mode} · {state} · {now-start:.1f} s · Esc 取消")
                last_poll=now
            if not kernel.PeekNamedPipe(handle,None,0,None,ctypes.byref(ready),None) or self.job.poll() is not None:
                raise RuntimeError("渲染器提前退出 "+self.report()[-300:])
            if not ready.value:
                time.sleep(.001 if len(view)<size+1 else .04)
                continue
            n=self.job.stdout.readinto(view[:ready.value])
            if not n: raise RuntimeError("像素流中断")
            view=view[n:]
        if pixels[-1]!=30: raise RuntimeError("渲染器帧结束标记异常")
        self.last=time.monotonic()
        global _last_stats
        report=self.report()
        _last_stats=stats_for(self,frame,self.last-start,warm,report)
        if not self.disown: engine.report({'WARNING'},"子进程保护不可用，本次不保留场景")
        print("Ame Garden warm =",warm,"wall =",round(self.last-start,3),report[-1150:])
        if self.warned: engine.report({'WARNING'},"部分 DXR 计算已回退 CPU")
        return memoryview(pixels)[:-1]

def release():
    global _worker
    old,_worker=_worker,None
    if old: old.close()

class AGRelease(bpy.types.Operator):
    bl_idname="ame.release"
    bl_label="释放场景内存"
    @classmethod
    def poll(cls,context):
        return not _busy and _worker is not None and _worker.job.poll() is None
    def execute(self,context):
        if not _busy: release()
        return {'FINISHED'}

@bpy.app.handlers.persistent
def before_load(*args):
    global _last_stats
    _last_stats=None
    if not _busy: release()

def execute(engine,scene,w,h):
    p=current(scene)
    mode,samples,quality=render_options(p)
    env={k:v for k,v in os.environ.items() if not k.startswith('GARDEN_') and k not in
         ['CAMERAS','VIEWS','TEST','VECTORS']+[x[2] for x in OVERRIDES]}
    if p.backend!='cpu':
        if p.adapter>=0:env['GARDEN_ADAPTER']=str(p.adapter)
        if p.ray_limit!='auto':env['GARDEN_CAMERA_LIMIT']=p.ray_limit
        if gpu_options(p) and p.gpu_camera and p.pipeline!='0':env['GARDEN_PIPELINE']=p.pipeline
    env.update(PATH=str(RUNTIME)+os.pathsep+env.get('PATH',''),GARDEN_MODE=mode,GARDEN_THREADS=str(p.threads),
               GARDEN_PIXELS='rgb48le',GARDEN_METER='1')
    env.update(asset_options(p))
    env['GARDEN_RAYS']=p.rays if p.backend!='cpu' else '0'
    if not p.reuse and p.rays=='auto': env['GARDEN_RAYS']='0'
    if gpu_options(p):
        env["GARDEN_EFFICIENCY"]="1"
        if p.reuse and p.gpu_refit:
            if p.resident_pose:env["GARDEN_RESIDENT_POSE"]="1"
            if p.stand_geometry:env["GARDEN_STAND_GEOMETRY"]="1"
        if p.surface_patterns and p.gpu_camera and p.preset=="efficient":env["GARDEN_SURFACE_PATTERNS"]="1"
        if p.shot in OPTICAL_SHOTS:env["GARDEN_OPTICAL_BATCH"]="1"
        if p.preset=="efficient" and p.gpu_camera:
            if p.shot in FOG_SHOTS and p.gpu_camera_fog:env["GARDEN_CAMERA_FOG"]="1"
            if p.gpu_budget and env.get("GARDEN_CAMERA_FOG") and (
                    p.gpu_film=="on" or (p.gpu_film=="auto" and p.shot in FILM_SHOTS)):
                env["GARDEN_FILM_RESOLVE"]="1"
            if p.shot=="20" and p.gpu_echo and p.gpu_actors and p.gpu_live_mirror and samples==6:
                env.update(GARDEN_SUMMER_ECHO="1",GARDEN_ROCK_ECHO="1")
            if p.shot=="22" and p.gpu_snow:env["GARDEN_PATH_SNOW"]="1"
            if p.gpu_ripples:
                if p.shot in {"9","15"} and p.gpu_water_detail:
                    env["GARDEN_KOI_RINGS"]="1"
                    if p.gpu_koi_depth:env["GARDEN_KOI_DEPTH"]="1"
                if p.shot=="23" and samples==4:env["GARDEN_CLOSING_WAVES"]="1"
                if p.shot in {"14","19"}:env["GARDEN_SURFACE_RAYS"]="1"
                if p.shot in {"8","14","19","20","23"} and p.gpu_water_detail:env["GARDEN_WATER_DETAIL"]="1"
                if p.shot=="23" and p.gpu_water_detail and p.gpu_water_sun:env["GARDEN_WATER_SUN"]="1"
            if p.shot=="3" and p.gpu_wet_volume:
                env["GARDEN_WET_MEASURE"]="1"
                if p.wet_reduce:env["GARDEN_WET_REDUCE"]="1"
            if p.shot in BATCH_SHOTS-{"21","22"} and p.gpu_actors:
                env["GARDEN_DXR_ACTORS"]="1"
                if p.shot not in OPTICAL_SHOTS:env["GARDEN_WIDE_ACTORS"]="1"
                if p.gpu_live_mirror:env["GARDEN_MIRROR_ACTORS"]="1"
            if p.shot=="3" and p.gpu_actors and p.gpu_folded and p.reuse and samples==2 and w>=1280:
                env.update(GARDEN_FOLDED="1",GARDEN_APRON="1")
            if p.shot=="18" and p.gpu_petal and p.gpu_camera and samples==2 and p.reuse:
                env["GARDEN_PETAL"]="1"
                if p.gpu_petal_window:env["GARDEN_PETAL_WINDOW"]="1"
            if p.shot in {"6","7"} and p.gpu_camera and samples==4:
                if p.gpu_ground and p.gpu_terrace_canopy:
                    env["GARDEN_TERRACE_CANOPY"]="1"
                    if p.shot=="7" and p.gpu_terrace_hedge:env["GARDEN_TERRACE_HEDGE"]="1"
                if p.shot=="7" and p.gpu_terrace_segments and p.gpu_rain and p.gpu_rain_paths and p.gpu_rain_light and not p.custom:
                    env["GARDEN_TERRACE_SEGMENTS"]="1"
                if p.gpu_ground and (p.gpu_tile_grain if p.shot=="6" else p.stone_detail):
                    env["GARDEN_TILE_GRAIN"]="1"
                    if p.stone_detail:env["GARDEN_STONE_DETAIL"]="1"
            if p.shot=="7" and p.gpu_terrace and p.gpu_echo and samples==4:
                env["GARDEN_TERRACE_ECHO"]="1"
            if p.shot=="2" and p.gpu_actors and p.gpu_folded and p.reuse and samples==4:
                env.update(GARDEN_FOLDED="1",GARDEN_POND_SHELL="1")
            if p.gpu_pairs and env.get("GARDEN_FOLDED"):env["GARDEN_FOLD_PAIR"]="1"
            if p.shot=="2" and p.gpu_tide and env.get("GARDEN_FOLD_PAIR"):env["GARDEN_POND_LIGHT"]="1"
            if p.gpu_windows and env.get("GARDEN_POND_LIGHT"):env["GARDEN_SKY_WINDOWS"]="1"
            if p.gpu_budget or p.shot not in ADAPTIVE_SHOTS:
                if p.shot in ADAPTIVE_SHOTS:env["GARDEN_SAMPLE_BUDGET"]="1"
                if p.shot in SINGLE_SHOTS and p.single_shade:
                    env.update(GARDEN_SAMPLE_BUDGET="1",GARDEN_SINGLE_SHADE="1")
            if p.gpu_ripples and p.shot in WATER_SHOTS and p.water_budget:
                env["GARDEN_RIPPLE_BUDGET"]="1"
            if p.shot=="20" and p.gpu_foliage:env["GARDEN_SUMMER_LEAVES"]="1"
            if p.shot in FISH_SHOTS and p.gpu_foliage:env["GARDEN_FISH_FOLIAGE"]="1"
        if p.secondary_wind and p.reuse and p.rays!="0" and p.shot in ((BATCH_SHOTS-OPTICAL_SHOTS-{"0"})|{"14","18"}):
            env["GARDEN_SECONDARY_WIND"]="1"
            if p.shot=="18":env["GARDEN_FLOWER_SCENE"]="1"
        if p.gpu_refit and p.reuse and p.rays!="0" and p.shot in BATCH_SHOTS:
            env["GARDEN_REFIT"]="1"
        if p.shot=="0" and p.preset=="efficient" and p.gpu_crown and p.gpu_camera and p.gpu_ripples and p.reuse:
            env["GARDEN_DXR_CROWN"]="1"
            if p.gpu_glints and p.gpu_maple_paint:
                env["GARDEN_MAPLE_MATERIAL"]="1"
                if not p.gpu_shelf:env["GARDEN_CPU_SHELF"]="1"
                if not (p.gpu_shelf and p.gpu_cone):env["GARDEN_CPU_CONE"]="1"
        if p.shot=="0" and not p.gpu_glints: env["GARDEN_CPU_GLINTS"]="1"
        if not p.gpu_mirror_snow: env["GARDEN_CPU_MIRROR_SNOW"]="1"
        if not p.gpu_swell: env["GARDEN_CPU_SWELL"]="1"
        if p.shot in RIPPLE_SHOTS and not p.gpu_ripples: env["GARDEN_CPU_RIPPLES"]="1"
        if p.shot=="13" and p.preset=="efficient" and p.gpu_blade_echo: env["GARDEN_BLADE_ECHO"]="1"
        if p.shot in {"6","7"} and not p.gpu_echo: env["GARDEN_CPU_GROUND_ECHO"]="1"
        if not p.gpu_echo_light: env["GARDEN_CPU_ECHO_LIGHT"]="1"
        if not p.gpu_wood_echo: env["GARDEN_CPU_WOOD_ECHO"]="1"
        if not p.gpu_ground: env["GARDEN_CPU_GROUND_AO"]="1"
        if not p.gpu_mist: env["GARDEN_CPU_MIST"]="1"
        if not p.gpu_twig: env["GARDEN_CPU_TWIG"]="1"
        if not p.gpu_foliage and p.shot not in {"6","7"}: env["GARDEN_CPU_FOLIAGE"]="1"
        if not p.gpu_mirror_material: env["GARDEN_CPU_MIRROR_MATERIAL"]="1"
        if not p.gpu_snow: env["GARDEN_CPU_SNOW"]="1"
        if not p.gpu_pond: env["GARDEN_CPU_POND"]="1"
        if p.shot=="17" and not p.gpu_rock: env["GARDEN_CPU_ROCK"]="1"
        if p.shot=="21" and not p.winter_leaves: env["GARDEN_CPU_WINTER_LEAVES"]="1"
        if p.shot=="21" and not p.winter_mirror: env["GARDEN_CPU_WINTER_MIRROR"]="1"
        if p.shot=="21" and p.winter_rock: env["GARDEN_WINTER_ROCK"]="1"
        if not p.parallel_hits: env["GARDEN_SERIAL_HITS"]="1"
        if p.shot=="14" and p.gpu_spill_drop and p.gpu_camera and p.preset=="efficient" and not p.custom:
            env["GARDEN_SPILL_DROP"]="1"
        if not p.gpu_camera: env["GARDEN_CPU_CAMERA"]="1"
        if not p.gpu_lens: env["GARDEN_CPU_LENS"]="1"
        if p.shot=="7" and p.full_rain: env["GARDEN_FULL_RAIN_OPTICS"]="1"
        if p.shot in DROP_SHOTS and p.preset=="efficient" and p.gpu_rain and p.gpu_rain_paths and p.gpu_rain_light and p.gpu_drop_light:
            env["GARDEN_DROP_LIGHT"]="1"
            if p.gpu_drop_segments and p.gpu_actors and p.gpu_camera and not p.custom:
                env["GARDEN_DROP_SEGMENTS"]="1"
        if p.shot!="14":
            if not p.gpu_rain_light: env["GARDEN_CPU_RAIN_LIGHT"]="1"
            if not p.gpu_rain_paths: env["GARDEN_CPU_RAIN_PATHS"]="1"
            if not p.gpu_rain: env["GARDEN_CPU_RAIN"]="1"
    if p.custom: env['GARDEN_CAMERA']=pose(scene)
    if p.controls:
        for key,_,var,_,_ in OVERRIDES:
            if getattr(p,'use_'+key): env[var]=str(getattr(p,key))
    missing={2:"maple.bin",3:"puddle.bin",5:"petal1.bin",13:"rivulet.bin",14:"spill.bin"}.get(int(p.shot))
    if missing and not (ROOT/"assets"/missing).is_file():
        raise RuntimeError(f"镜头 {p.shot} 缺少模拟文件 assets/{missing}，未启动渲染")
    if not BIN.is_file(): raise RuntimeError(f"缺少 {BIN}")
    kernel=ctypes.WinDLL('kernel32',use_last_error=True)
    kernel.CreateMutexW.restype=ctypes.c_void_p
    kernel.CreateMutexW.argtypes=[ctypes.c_void_p,ctypes.c_int,ctypes.c_wchar_p]
    kernel.CloseHandle.argtypes=[ctypes.c_void_p]
    mutex=kernel.CreateMutexW(None,0,r"Local\AmeGardenDXR_Blender")
    err=ctypes.get_last_error()
    if not mutex: raise ctypes.WinError(err)
    global _worker,_busy
    try:
        if err==183 or _busy: raise RuntimeError("已有花园渲染任务")
        _busy=True
        keep=False
        try:
            cmd=[str(BIN),p.shot,'0','1',str(w),str(samples),str(quality)]
            env['GARDEN_SESSION']='1'
            key=(tuple(cmd),sorted(env.items()),BIN.stat().st_mtime_ns)
            if _worker and (not p.reuse or key!=_worker.key or _worker.job.poll() is not None
                            or time.monotonic()-_worker.last>70):
                release()
            warm=_worker is not None
            if not warm:
                if free_ram(kernel)<6: raise RuntimeError("可用内存不足 6 GiB")
                _worker=Worker(cmd,env,key,not p.reuse and p.rays=="auto")
            data=_worker.request(engine,kernel,local_frame(scene)-1,w*h*6,p.backend,warm)
            keep=data is not None and p.reuse and _worker.disown is not None and free_ram(kernel)>5
            return data
        finally:
            try:
                if not keep: release()
            finally: _busy=False
    finally: kernel.CloseHandle(mutex)

class AGEngine(bpy.types.RenderEngine):
    bl_idname="AME_GARDEN_DXR"
    bl_label="Ame Garden DXR"
    bl_use_preview=False
    def render(self,depsgraph):
        if self.is_preview: return
        try:
            import numpy as np
            scene=depsgraph.scene_eval
            r=scene.render
            w,h=[n*r.resolution_percentage//100 for n in (r.resolution_x,r.resolution_y)]
            if not (64<=w<=3840 and w%16==0 and w*9==h*16 and r.pixel_aspect_x==r.pixel_aspect_y and not r.use_border and not r.use_multiview):
                raise ValueError("请使用 16:9 方形像素，宽度 64–3840 且为 16 的倍数，关闭区域渲染及多视图")
            if not 1<=local_frame(scene)<=span(current(scene)): raise ValueError(f"当前镜头可用帧 1–{span(current(scene))}")
            raw=execute(self,scene,w,h)
            if raw is None or self.test_break(): return
            # Apply the exact same transfer function only once per 16-bit code.
            x=np.arange(65536,dtype='f')/65535.
            lut=np.where(x<=.04045,x/12.92,((x+.055)/1.055)**2.4)
            rgb=np.frombuffer(raw,dtype='<u2').reshape(h,w,3)[::-1]
            rgba=np.ones((h,w,4),dtype='f')
            rgba[:,:,:3]=lut[rgb]
            result=self.begin_result(0,0,w,h)
            try:
                layer=result.layers[0].passes["Combined"]
                try:
                    layer.rect.foreach_set(rgba.ravel())
                    print("Ame Garden bulk pixel transfer")
                except (AttributeError,TypeError,RuntimeError,ValueError):
                    layer.rect=rgba.reshape(-1,4)
            finally: self.end_result(result)
            self.update_progress(1.)
        except Exception as error:
            self.report({'ERROR'},str(error))

def setup(s):
    r=s.render
    r.resolution_x,r.resolution_y,r.resolution_percentage=1280,720,100
    r.pixel_aspect_x=r.pixel_aspect_y=1
    r.use_border=r.use_multiview=r.use_compositing=r.use_sequencer=False
    r.fps,r.fps_base=24,1
    s.frame_start,s.frame_end=1,span(s.ame)
    s.frame_set(min(s.frame_end,max(1,s.frame_current)))
    s.display_settings.display_device='sRGB'
    v=s.view_settings
    v.view_transform='Standard'
    v.look='None'
    v.exposure,v.gamma,v.use_curve_mapping=0,1,False

class AGSetup(bpy.types.Operator):
    bl_idname="ame.setup"
    bl_label="同步镜头范围 · 720p"
    bl_description="设为 720p、24 fps 和 Standard，关闭合成、序列、区域与多视图"
    bl_options={'UNDO'}
    def execute(self,context):
        setup(context.scene)
        if context.scene.get('ag_studio'):sync_cut(context.scene,context.scene.frame_current)
        return {'FINISHED'}

import json
from bpy.props import StringProperty

PAGES=[('SHOT','镜头','镜头库和时间轴','CAMERA_DATA',0),
       ('LOOK','画面','原片参数覆盖','LIGHT_SUN',1),
       ('ENGINE','渲染','后端、资产和采样','RENDER_STILL',2),
       ('OUTPUT','输出','分辨率与动画','OUTPUT',3),
       ('AB','对比','两组场景参数','DUPLICATE',4),
       ('INFO','诊断','文件检查与上次渲染','INFO',5)]
KEYS=tuple(AGSettings.__annotations__)
AGSettings.__annotations__.update(
    desk=EnumProperty(items=PAGES,default='SHOT',options=set()),
    slot_a=StringProperty(options={'HIDDEN'}),
    slot_b=StringProperty(options={'HIDDEN'}))

# Viewport data is deliberately separate from render settings and A/B snapshots.
from bisect import bisect_right

class ShotView:
    def __init__(self,s):
        self._settings=s.ame
        self.shot=str(max(0,min(23,bisect_right(CUTS,s.frame_current-1)-1)))
        self.custom=False
    def __getattr__(self,k):return getattr(self._settings,k)

def current(s):
    return ShotView(s) if s.ame.film_view else s.ame

def local_frame(s):
    return s.frame_current-(CUTS[int(current(s).shot)] if s.ame.film_view else 0)

def variant(i):
    return {0:'opening',1:'drop',2:'drop',16:'after',20:'sky',21:'sky',23:'end'}.get(i,'base')

def show_trees(s,only_variant=False):
    p=s.ame
    v=variant(int(current(s).shot))
    step={'OFF':0,'WOOD':0,'FAST':32,'MID':12,'HIGH':4,'USER':p.vp_stride}[p.vp_level]
    for obj in s.objects:
        kind=obj.get('ag_layer')
        if not kind or obj.get('ag_source','').startswith(('Azumaya/','Reeds/','Pond/')):continue
        tag=obj.get('ag_variant')
        if only_variant and not tag:continue
        visible=p.vp_level!='OFF'
        if kind!='wood':visible=visible and step>0
        if kind=='hero':visible=visible and p.vp_hero
        if kind=='garden':visible=visible and p.vp_ground
        if kind=='canopy':visible=visible and p.vp_crown
        if tag:visible=visible and v in tag.split()
        if obj.hide_viewport==visible:obj.hide_viewport=not visible
        if not only_variant and step and 'ag_stride' in obj:
            mod=obj.modifiers.get('Instance on points')
            if not mod:continue
            k=obj['ag_stride']
            inputs=getattr(getattr(mod,'properties',None),'inputs',None)
            if inputs is not None:getattr(inputs,k).value=step
            else:mod[k]=step
            obj.update_tag()

def viewport_update(self,context):
    s=self.id_data
    if s.get('ag_studio'):show_trees(s)

AGSettings.__annotations__.update(
    film_view=BoolProperty(default=False,options={'HIDDEN'}),
    vp_level=EnumProperty(name='视口精度',items=[
        ('OFF','关闭植被','只看基础建筑与地形'),('WOOD','树干','只保留主要木质结构'),
        ('FAST','流畅','每 32 个实例显示 1 个，保留近景网格'),
        ('MID','标准','每 12 个实例显示 1 个，保留近景网格'),
        ('HIGH','精细','每 4 个实例显示 1 个，保留近景网格'),
        ('USER','自定义','单独控制实例间隔')],default='FAST',update=viewport_update,options=set()),
    vp_stride=IntProperty(name='实例间隔',default=16,min=1,max=100,update=viewport_update,options=set()),
    vp_ground=BoolProperty(name='灌草',default=True,update=viewport_update,options=set()),
    vp_crown=BoolProperty(name='树冠',default=True,update=viewport_update,options=set()),
    vp_hero=BoolProperty(name='近景枝叶',default=True,update=viewport_update,options=set()))

@bpy.app.handlers.persistent
def film_switch(s,*args):
    if s.get('ag_studio') and s.ame.film_view and not bpy.app.is_job_running('RENDER'):
        show_trees(s,True)

def select_view(s,i,context=None):
    cam=next((o for o in s.objects if o.type=='CAMERA' and o.get('ag_take')==i),None)
    if not cam:return False
    s.camera=cam
    if context and context.screen:
        for area in context.screen.areas:
            if area.type!='VIEW_3D':continue
            a=area.spaces.active
            a.camera=cam
            a.lock_camera=False
            a.region_3d.view_perspective='CAMERA'
    return True

def view_action(c,a,n):
    s=c.scene
    p=s.ame
    i=int(current(s).shot)
    f=local_frame(s)
    if a=='film':
        if not select_view(s,24,c):return False
        p.custom=False
        p.film_view=True
        s.frame_start,s.frame_end=1,CUTS[-1]
        s.frame_set(CUTS[i]+max(1,min(f,CUTS[i+1]-CUTS[i])))
    elif a=='view' and not p.custom:
        return select_view(s,24 if p.film_view else i,c)
    elif a=='view' and p.custom:
        if not s.camera:return False
        for area in c.screen.areas:
            if area.type=='VIEW_3D':
                area.spaces.active.camera=s.camera
                area.spaces.active.region_3d.view_perspective='CAMERA'
    else:
        if a=='shot':i,f=n,1
        p.film_view=False
        p.custom=False
        p.shot=str(i)
        if not select_view(s,i,c):return False
        sync_cut(s,f)
        if a=='duplicate':
            original=s.camera
            obj=original.copy()
            obj.data=original.data.copy()
            for item in (obj,obj.data):
                if item.animation_data and item.animation_data.action:
                    item.animation_data.action=item.animation_data.action.copy()
            del obj['ag_take']
            obj.name='自由镜头 · '+NAMES[i]
            obj.hide_select=obj.hide_viewport=obj.hide_render=False
            obj.data.display_size=.35
            s.collection.objects.link(obj)
            s.camera=obj
            if c.mode=='OBJECT':
                for other in c.selected_objects:other.select_set(False)
                obj.select_set(True)
                c.view_layer.objects.active=obj
            p.custom=True
            for area in c.screen.areas:
                if area.type=='VIEW_3D':area.spaces.active.camera=obj
    return True

def viewport_box(l,s):
    p=s.ame
    b=l.box()
    row=b.row(align=True)
    button(row,'分镜','local',active=not p.film_view and not p.custom)
    button(row,'全片','film',active=p.film_view)
    button(row,'相机视图','view')
    button(b,'复制原运镜为可编辑相机','duplicate')
    b.prop(p,'vp_level')
    if p.vp_level=='USER':
        b.prop(p,'vp_stride')
        if p.vp_stride<4:b.label(text='高密度实例可能卡顿',icon='ERROR')
    if p.vp_level not in {'OFF','WOOD'}:
        row=b.row(align=True)
        for k in ('vp_crown','vp_ground','vp_hero'):row.prop(p,k,toggle=True)
    b.label(text='静态植被 · 不影响最终渲染')

def size(s):
    r=s.render
    return tuple(n*r.resolution_percentage//100 for n in (r.resolution_x,r.resolution_y))

def issues(s):
    r,p=s.render,s.ame
    w,h=size(s)
    if auto_path(s) and r.filepath.replace(chr(92),'/')!=managed_path(p):yield "请同步镜头范围以更新输出路径"
    if s.get('ag_studio') and not p.film_view and not p.custom and (not s.camera or s.camera.get('ag_take')!=int(p.shot)):yield '相机与原运镜不一致，点击分镜恢复'
    if not BIN.is_file():yield "找不到 205 渲染器"
    if not PROFILE:yield "效率配置缺失，使用 10 采样"
    if not (64<=w<=3840 and w%16==0 and w*9==h*16 and r.pixel_aspect_x==r.pixel_aspect_y):
        yield "请在输出页选择 16:9 尺寸"
    if r.use_border or r.use_multiview:yield "请关闭区域渲染及多视图"
    if r.use_compositing or r.use_sequencer:yield "合成或序列可能改变结果"
    if not 1<=local_frame(s)<=span(current(s)):yield "当前帧超出镜头范围"
    if p.custom:
        try:pose(s)
        except ValueError as e:yield str(e)
    for name in ('site.bin','textures.bin',{2:'maple.bin',3:'puddle.bin',5:'petal1.bin',13:'rivulet.bin',14:'spill.bin'}.get(int(p.shot))):
        if name and not (ROOT/'assets'/name).is_file():yield '缺少 '+name

def managed_path(p):
    return f'//frames/shot_{int(p.shot):02d}/garden_####'

def auto_path(s):
    return bool(re.fullmatch('//frames/shot_[0-9]{2}/garden_####',s.render.filepath.replace(chr(92),'/')))

def sync_cut(s,frame):
    s.ame.film_view=False
    if s.get("ag_studio"):
        if not s.ame.custom:select_view(s,int(s.ame.shot))
        show_trees(s,True)
    if auto_path(s):s.render.filepath=managed_path(s.ame)
    s.frame_start=1
    s.frame_end=span(s.ame)
    s.frame_set(max(1,min(frame,s.frame_end)))

def button(row,text,action,value=0,active=False):
    op=row.operator('ame.desk',text=text,depress=active)
    op.action=action
    op.value=value

class AGDesk(bpy.types.Operator):
    bl_idname='ame.desk'
    bl_label='雨庭工作台'
    bl_options={'UNDO','INTERNAL'}
    action:StringProperty()
    value:IntProperty()
    @classmethod
    def poll(cls,c):return not _busy and not bpy.app.is_job_running('RENDER')
    def execute(self,c):
        s=c.scene
        r,p=s.render,s.ame
        a,n=self.action,self.value
        if s.get('ag_studio') and a in ('film','local','view','duplicate','shot'):
            if not view_action(c,a,n):
                self.report({'WARNING'},'未找到对应相机')
                return {'CANCELLED'}
            return {'FINISHED'}
        if p.film_view and a=='jump':
            i=int(current(s).shot)
            s.frame_set(CUTS[i]+1+round((CUTS[i+1]-CUTS[i]-1)*n/100))
            return {'FINISHED'}
        if a=='engine':r.engine=AGEngine.bl_idname
        elif a=='shot' and 0<=n<len(NAMES):
            p.shot=str(n)
            sync_cut(s,1)
        elif a=='sync':sync_cut(s,s.frame_current)
        elif a=='jump':s.frame_set(1+round((span(p)-1)*n/100))
        elif a=='size' and n in (960,1280,1920,3840):
            r.resolution_percentage=100
            r.resolution_x,r.resolution_y=n,n*9//16
            r.pixel_aspect_x=r.pixel_aspect_y=1
            r.use_border=r.use_multiview=False
        elif a=='clear':
            p.controls=False
            for key,*_ in OVERRIDES:setattr(p,'use_'+key,False)
        elif a=='png':
            r.image_settings.file_format='PNG'
            r.image_settings.color_mode='RGB'
            r.image_settings.color_depth='16'
            r.use_file_extension=True
            r.use_overwrite=False
            r.filepath=managed_path(p)
        elif a=='copy':
            c.window_manager.clipboard='\n'.join(diagnostics(s))
            self.report({'INFO'},'诊断已复制')
        elif a in ('save','load') and n in (0,1):
            key=('slot_a','slot_b')[n]
            if a=='save':
                setattr(p,key,json.dumps([snapshot(p),s.frame_current]))
            else:
                config,frame=read_slot(p,key)
                if not config:return {'CANCELLED'}
                for k in KEYS:setattr(p,k,config[k])
                sync_cut(s,frame)
        else:return {'CANCELLED'}
        return {'FINISHED'}

def snapshot(p):return {k:getattr(p,k) for k in KEYS}

def read_slot(p,key):
    try:
        data,frame=json.loads(getattr(p,key))
        if isinstance(data,dict) and set(data)==set(KEYS) and type(frame)==int:
            for k,v in data.items():
                prop=p.bl_rna.properties[k]
                if type(v)!=type(getattr(p,k)):return None,None
                if prop.type=='ENUM' and v not in prop.enum_items.keys():return None,None
                if prop.type in ('FLOAT','INT') and not prop.hard_min<=v<=prop.hard_max:return None,None
            return data,frame
    except (ValueError,TypeError):pass
    return None,None

class AGSequence(bpy.types.Operator):
    bl_idname='ame.sequence'
    bl_label='确认渲染当前镜头动画'
    @classmethod
    def poll(cls,c):return not _busy and not bpy.app.is_job_running('RENDER')
    def invoke(self,c,event):
        s=c.scene
        return c.window_manager.invoke_confirm(self,event,
            title=f'渲染镜头 {int(s.ame.shot):02d} · {s.frame_start}–{s.frame_end} 帧？',
            message=bpy.path.abspath(s.render.filepath),confirm_text='开始渲染')
    def execute(self,c):
        s=c.scene
        if s.ame.film_view or not 1<=s.frame_start<=s.frame_end<=span(s.ame) or list(issues(s)) or not s.render.filepath.strip():
            self.report({'ERROR'},'请检查输出路径、帧范围和诊断页')
            return {'CANCELLED'}
        return bpy.ops.render.render('INVOKE_DEFAULT',animation=True)

def diagnostics(s):
    p=s.ame
    yield '205 · 2.5.0 · '+('本机版' if BIN==NATIVE else '便携版')
    yield f'{p.backend} / {p.assets} / {p.preset}'
    yield ' · '.join(issues(s)) or '基础文件及画幅检查通过'
    if _last_stats:
        m=_last_stats
        yield f'上次 · 镜头 {m.shot} / 帧 {m.frame}'
        yield f'{m.seconds:.3f} 秒 · {m.samples} 采样 · '+('复用' if m.warm else '新建')
        yield '求交 · '+REASONS.get(m.reason,m.reason)
        if m.budget_bytes:yield f'显存 {m.local_bytes/1048576:.0f} / {m.budget_bytes/1048576:.0f} MiB'
        if m.gpu_clock:
            yield f'主光线 {m.gpu_primary*1000:.1f} ms · 反射等 {m.gpu_reflect*1000:.1f} ms'
            yield f'后期 {m.gpu_post*1000:.1f} ms · 等待 {m.fence_wait*1000:.1f} ms'
        if m.total:yield f'植被 {m.total:,} · 裁剪 {m.removed:,}'
    else:yield '还没有渲染统计'

def draw_desk(l,s):
    p,r=s.ame,s.render
    l.use_property_split=False
    l.use_property_decorate=False
    if r.engine!=AGEngine.bl_idname:
        button(l,'启用 Ame Garden DXR','engine')
        return
    i=int(current(s).shot)
    w,h=size(s)
    head=l.box()
    row=head.row(align=True)
    button(row,'‹','shot',(i-1)%24)
    row.label(text=f'{i:02d}   {NAMES[i]}   ·   {local_frame(s)} / {span(current(s))}')
    button(row,'›','shot',(i+1)%24)
    head.label(text=f'{w} × {h}   /   {render_options(current(s))[1]} 采样   /   '+('活动相机' if p.custom else '原运镜'))
    for j in (0,3):
        row=l.row(align=True)
        row.scale_y=1.25
        for key,*_ in PAGES[j:j+3]:row.prop_enum(p,'desk',key)
    l.separator()
    if p.desk=='SHOT':
        if s.get('ag_studio'):viewport_box(l,s)
        grid=l.grid_flow(columns=3,even_columns=True,align=True)
        grid.scale_y=1.18
        for j,name in enumerate(NAMES):button(grid,f'{j:02d} {name}','shot',j,i==j)
        b=l.box()
        b.prop(s,'frame_current',text='全片帧' if p.film_view else '镜头帧')
        row=b.row(align=True)
        for n,t in zip((0,25,50,75,100),('首帧','¼','中点','¾','末帧')):button(row,t,'jump',n)
        f=CUTS[i]+local_frame(s)-1
        b.label(text=f'全片帧 {f+1} / 4350    ·    {f//1440:02d}:{f//24%60:02d}:{f%24:02d} @24')
        if p.film_view:
            l.label(text='全片预览 · 点击镜头返回分镜')
        else:button(b,'同步镜头范围 · 保留分辨率','sync')
        if not p.film_view:l.prop(p,'custom')
        if p.custom:
            l.prop(s,'camera')
            if s.camera and s.camera.get('ag_take') is not None:
                l.label(text='复制原运镜后再调整相机',icon='INFO')
            elif s.camera and s.camera.type=='CAMERA':
                cam=s.camera.data
                l.prop(cam,'lens')
                l.prop(cam.dof,'use_dof')
                if cam.dof.use_dof:
                    l.prop(cam.dof,'focus_object')
                    if not cam.dof.focus_object:l.prop(cam.dof,'focus_distance')
                    l.prop(cam.dof,'aperture_fstop')
            l.label(text='自选机位会限制 GPU 优化',icon='INFO')
        l.label(text='视口为代理场景，F12 看实际画面')
    elif p.film_view:
        l.label(text='先返回当前分镜再调整参数')
        button(l,'返回当前分镜','local')
    elif p.desk=='LOOK':
        l.prop(p,'controls',toggle=True,text='启用画面覆盖')
        for title,keys in [('光线与胶片',('exp','fill','grain')),('雨与水面',('rain','vis','water','rf')),('镜头光学',('focus','iris'))]:
            b=l.box()
            b.label(text=title)
            b.enabled=p.controls
            for k in keys:
                row=b.row(align=True)
                row.prop(p,'use_'+k,text='')
                sub=row.row()
                sub.enabled=getattr(p,'use_'+k)
                sub.prop(p,k,slider=True)
        button(l,'关闭全部覆盖 · 保留数值','clear')
    elif p.desk=='ENGINE':
        for key in ('backend','assets','preset'):
            b=l.box()
            b.label(text=p.bl_rna.properties[key].name)
            b.prop(p,key,expand=True)
            if key=='assets' and p.assets=='custom':
                for k in ('lod_distance','lod_outside','lod_keep','lod_far','lod_coarse'):b.prop(p,k)
            if key=='preset' and p.preset=='custom':
                b.prop(p,'samples')
                b.prop(p,'quality')
        if p.backend!='cpu':
            l.prop(p,'adapter')
            l.prop(p,'ray_limit')
        l.prop(p,'reuse')
        l.label(text='更多开关见渲染属性 → 高级设置')
    elif p.desk=='OUTPUT':
        grid=l.grid_flow(columns=2,even_columns=True,align=True)
        for width in (960,1280,1920,3840):
            button(grid,f'{width} × {width*9//16}','size',width,w==width and h==width*9//16)
        l.prop(r,'resolution_percentage',text='输出比例')
        l.operator('ame.setup',text='重设 720p · 24 fps · Standard')
        b=l.box()
        row=b.row(align=True)
        row.prop(s,'frame_start',text='起')
        row.prop(s,'frame_end',text='止')
        b.prop(s,'frame_step',text='步长')
        count=(s.frame_end-s.frame_start)//s.frame_step+1
        b.label(text=f'{count} 帧 · {r.fps/r.fps_base:g} fps · {count*r.fps_base/r.fps:.2f} 秒')
        button(b,'按当前镜头设置 PNG 16 位路径','png')
        b.prop(r,'filepath',text='')
        b.prop(r.image_settings,'file_format',text='格式')
        b.prop(r,'use_overwrite')
        b.operator('ame.sequence',text='渲染当前范围…',icon='RENDER_ANIMATION')
    elif p.desk=='AB':
        l.label(text='保存镜头、帧、画面与引擎参数')
        l.label(text='不含相机数据、输出及关键帧')
        slots=[]
        for j,name in enumerate(('A','B')):
            data,frame=read_slot(p,('slot_a','slot_b')[j])
            slots.append(data)
            b=l.box()
            b.label(text=f'{name}   /   '+(f'{int(data["shot"]):02d} {NAMES[int(data["shot"])]} · 帧 {frame}' if data else '空'))
            row=b.row(align=True)
            button(row,'覆盖 '+name if data else '保存 '+name,'save',j)
            sub=row.row()
            sub.enabled=bool(data)
            button(sub,'应用 '+name,'load',j)
        if all(slots):
            diff=[k for k in KEYS if slots[0][k]!=slots[1][k]]
            l.label(text=f'参数差异 · {len(diff)} 项')
            for k in diff:
                prop=p.bl_rna.properties[k]
                def display(v):
                    if prop.type=='ENUM':return prop.enum_items[v].name
                    if type(v)==bool:return '开' if v else '关'
                    return f'{v:.5g}'
                b=l.box()
                b.label(text=prop.name)
                b.label(text='  →  '.join(display(d[k]) for d in slots))
        l.label(text='随 .blend 保存，应用时同步范围')
    else:
        b=l.box()
        for line in diagnostics(s):b.label(text=line)
        button(l,'复制诊断','copy')
        l.operator('ame.release')
    if p.desk!='INFO':
        for issue in issues(s):l.label(text=issue,icon='ERROR')
    l.separator()
    row=l.row(align=True)
    row.scale_y=1.35
    row.operator('render.render',text='渲染单帧  ·  F12',icon='RENDER_STILL')
    row.operator('render.view_show',text='',icon='IMAGE_DATA')

class AGSidebar(bpy.types.Panel):
    bl_idname='VIEW3D_PT_ame_desk'
    bl_space_type='VIEW_3D'
    bl_region_type='UI'
    bl_category='雨庭'
    bl_label='青時雨   /   205'
    def draw(self,c):draw_desk(self.layout,c.scene)

class AGWorkbench(bpy.types.Panel):
    bl_idname='RENDER_PT_ame_desk'
    bl_space_type='PROPERTIES'
    bl_region_type='WINDOW'
    bl_context='render'
    bl_label='青時雨   /   205'
    bl_order=0
    @classmethod
    def poll(cls,c):return c.scene.render.engine==AGEngine.bl_idname
    def draw(self,c):draw_desk(self.layout,c.scene)

class AGPanel(bpy.types.Panel):
    bl_label="高级设置与详细统计"
    bl_options={"DEFAULT_CLOSED"}
    bl_order=1
    bl_idname="RENDER_PT_ame_garden"
    bl_space_type='PROPERTIES'
    bl_region_type='WINDOW'
    bl_context='render'
    @classmethod
    def poll(cls,context): return context.scene.render.engine==AGEngine.bl_idname and not context.scene.ame.film_view
    def draw(self,context):
        s=context.scene
        p=s.ame
        l=self.layout
        l.use_property_split=True
        l.use_property_decorate=False
        l.prop(p,"backend")
        l.prop(p,"assets")
        l.prop(p,"preset")
        if p.preset=="custom":
            l.prop(p,"samples")
            l.prop(p,"quality")
        if p.assets=="custom":
            lod=l.box()
            lod.prop(p,"lod_distance")
            lod.prop(p,"lod_outside")
            lod.prop(p,"lod_keep")
            lod.prop(p,"lod_far")
            lod.prop(p,"lod_coarse")
            lod.label(text=f"极远景从 {p.lod_distance*1.5:g} m 开始")
            if p.lod_far>p.lod_keep:lod.label(text="极远景保留率将限制为远景保留率",icon='INFO')
        if p.assets!="full":l.label(text="植被裁剪可能改变阴影和倒影",icon='INFO')
        l.separator()
        if not s.get('ag_studio'):l.prop(p,'shot')
        else:l.label(text='请从镜头页选择机位')
        l.label(text=f"帧 {s.frame_current} / {span(p)}    ·    原片 {s.frame_current-1}")
        l.prop(p,'custom')
        l.label(text="视口模型仅辅助构图" if p.custom else "使用原片运镜，忽略视口相机",icon='INFO')
        if p.shot in {'2','3','5','13','14'}: l.label(text="依赖模拟缓存，见诊断页",icon='INFO')
        _,samples,quality=render_options(p)
        l.label(text=f"采样 {samples} · 品质 {quality}")
        if p.backend!="cpu":l.prop(p,"rays")
        l.prop(p,"reuse")
        if p.backend!="cpu":
            l.prop(p,"adapter")
            l.prop(p,"ray_limit")
        if p.backend=="gpu" and not gpu_options(p):
            l.label(text="当前机位或品质使用兼容渲染路径",icon='INFO')
        if gpu_options(p):
            batch=p.rays=="1" or (p.rays=="auto" and p.reuse and samples>=(2 if p.shot in OPTICAL_SHOTS|{"0"} else 4) and
                                   s.render.resolution_x*s.render.resolution_percentage//100>=960)
            if p.shot=="0" and p.rays=="auto" and not (p.gpu_refit and p.gpu_camera):
                l.label(text="自动求交回到 CPU，需风动复用和 GPU 主光线",icon='INFO')
            if p.shot in WIDE_SHOTS|{"7"} and p.rays=="auto" and not (p.gpu_refit and p.secondary_wind and p.gpu_camera):
                l.label(text="自动求交回到 CPU，需风动复用、次级简化和 GPU 主光线",icon='INFO')
            if not batch and p.shot in BATCH_SHOTS:
                l.label(text="当前设置下主光线使用 CPU",icon='INFO')
            if p.shot in BATCH_SHOTS:
                row=l.row()
                row.enabled=p.reuse and batch
                row.prop(p,"gpu_refit")
                if p.shot not in OPTICAL_SHOTS|{"0"} or p.shot in {"14","18"}:
                    row=l.row()
                    row.enabled=p.reuse and batch
                    row.prop(p,"secondary_wind")
                row=l.row()
                row.enabled=batch
                row.prop(p,"gpu_camera")
                if p.gpu_camera:
                    l.prop(p,"pipeline")
                    if p.preset=="efficient" and p.ray_limit!="131072":l.prop(p,"surface_patterns")
                if p.shot in {"0","1","2","3","5","9","10","12","13","15","16","19"}:
                    row=l.row()
                    row.enabled=p.reuse and p.gpu_refit and p.ray_limit!="131072"
                    row.prop(p,"resident_pose")
                row=l.row()
                row.enabled=p.reuse and p.gpu_refit and p.ray_limit!="131072"
                row.prop(p,"stand_geometry")
                if p.preset=="efficient" and p.gpu_camera:
                    if p.shot in ADAPTIVE_SHOTS:l.prop(p,"gpu_budget")
                    if p.shot in SINGLE_SHOTS:
                        budget=l.row()
                        budget.enabled=batch and (p.gpu_budget or p.shot not in ADAPTIVE_SHOTS)
                        budget.prop(p,"single_shade")
                    if p.shot in WATER_SHOTS:
                        water=l.row()
                        water.enabled=batch and p.gpu_ripples
                        water.prop(p,"water_budget")
                    if p.shot=="18":
                        row=l.row()
                        row.enabled=batch and p.reuse
                        row.prop(p,"gpu_petal")
                        row=l.row()
                        row.enabled=batch and p.reuse and p.gpu_petal
                        row.prop(p,"gpu_petal_window")
                    if p.shot in FOG_SHOTS:
                        l.prop(p,"gpu_camera_fog")
                        film=l.row()
                        film.enabled=batch and p.gpu_camera and p.gpu_camera_fog and p.gpu_budget
                        film.prop(p,"gpu_film")
                    if p.shot=="20":
                        row=l.row()
                        row.enabled=batch and p.gpu_camera and p.gpu_actors and p.gpu_live_mirror
                        row.prop(p,"gpu_echo")
                    if p.shot=="13":l.prop(p,"gpu_blade_echo")
                    if p.shot=="3":
                        l.prop(p,"gpu_wet_volume")
                        if p.gpu_wet_volume:l.prop(p,"wet_reduce")
                    if p.shot in BATCH_SHOTS-{"21","22"}:
                        l.prop(p,"gpu_actors")
                        if p.gpu_actors and p.shot in (WIDE_SHOTS|{"0","7","9","10","14","15","17","19"}):
                            l.prop(p,"gpu_live_mirror")
                    if p.shot in {"2","3"}:
                        if p.shot=="3":l.label(text="首层水面求交仅用于宽度 ≥ 1280")
                        row=l.row()
                        row.enabled=batch and p.gpu_actors and p.reuse
                        row.prop(p,"gpu_folded")
                        paired=l.row()
                        paired.enabled=row.enabled and p.gpu_folded
                        paired.prop(p,"gpu_pairs")
                        if p.shot=="2":
                            tide=l.row()
                            tide.enabled=paired.enabled and p.gpu_pairs
                            tide.prop(p,"gpu_tide")
                            windows=l.row()
                            windows.enabled=tide.enabled and p.gpu_tide
                            windows.prop(p,"gpu_windows")
            if p.shot in {"6","7"}:
                row=l.row()
                row.enabled=batch and p.gpu_camera and (p.rays=="1" or (p.gpu_refit and p.secondary_wind))
                row.prop(p,"gpu_ground")
                canopy=l.row()
                canopy.enabled=row.enabled and p.gpu_ground and p.preset=="efficient"
                canopy.prop(p,"gpu_terrace_canopy")
                if p.shot=="7":
                    hedge=l.row()
                    hedge.enabled=canopy.enabled and p.gpu_terrace_canopy
                    hedge.prop(p,"gpu_terrace_hedge")
                if p.shot=="6":
                    grain=l.row()
                    grain.enabled=row.enabled and p.gpu_ground
                    grain.prop(p,"gpu_tile_grain")
                detail=l.row()
                detail.enabled=row.enabled and p.gpu_ground and (p.shot=="7" or p.gpu_tile_grain)
                detail.prop(p,"stone_detail")
                if p.shot=="7":
                    terrace=l.row()
                    terrace.enabled=batch and p.gpu_echo
                    terrace.prop(p,"gpu_terrace")
                row=l.row()
                row.enabled=batch
                row.prop(p,"gpu_echo")
                row=l.row()
                row.enabled=batch and p.gpu_echo
                row.prop(p,"gpu_wood_echo")
                row=l.row()
                row.enabled=batch and p.gpu_echo and p.shot=="7"
                row.prop(p,"gpu_echo_light")
            if p.shot in RIPPLE_SHOTS-{"17"}:
                row=l.row()
                row.enabled=p.gpu_camera and batch
                row.prop(p,"gpu_ripples")
                if p.shot in {"8","9","14","15","19","20","23"} and p.preset=="efficient":
                    row=l.row()
                    row.enabled=batch and p.gpu_camera and p.gpu_ripples
                    row.prop(p,"gpu_water_detail")
                    if p.shot=="23":
                        sun=l.row()
                        sun.enabled=row.enabled and p.gpu_water_detail
                        sun.prop(p,"gpu_water_sun")
                    if p.shot in {"9","15"}:
                        row=l.row()
                        row.enabled=batch and p.gpu_camera and p.gpu_ripples and p.gpu_water_detail
                        row.prop(p,"gpu_koi_depth")
                if p.shot=="0":
                    row=l.row()
                    row.enabled=p.gpu_camera and batch and p.gpu_ripples
                    row.prop(p,"gpu_glints")
                    if p.preset=="efficient":
                        row=l.row()
                        row.enabled=batch and p.gpu_camera and p.gpu_ripples and p.reuse
                        row.prop(p,"gpu_crown")
                        row=l.row()
                        row.enabled=batch and p.gpu_camera and p.gpu_ripples and p.reuse and p.gpu_glints and p.gpu_crown
                        row.prop(p,"gpu_maple_paint")
                        shelf=l.row()
                        shelf.enabled=row.enabled and p.gpu_maple_paint
                        shelf.prop(p,"gpu_shelf")
                        cone=l.row()
                        cone.enabled=shelf.enabled and p.gpu_shelf
                        cone.prop(p,"gpu_cone")
            if p.shot in {"17","21"}:
                row=l.row()
                row.enabled=p.gpu_camera and batch
                row.prop(p,"gpu_rock" if p.shot=="17" else "winter_rock")
            if p.shot in FOLIAGE_SHOTS and (p.shot not in (FISH_SHOTS|{"20"}) or p.preset=="efficient"):
                col=l.column()
                col.enabled=p.gpu_camera and batch
                if p.shot=="17":col.prop(p,"gpu_ripples")
                col.prop(p,"gpu_foliage")
                row=col.row()
                row.enabled=p.gpu_foliage
                row.prop(p,"gpu_mirror_material")
                row=col.row()
                row.enabled=p.gpu_foliage
                if p.shot!="20":row.prop(p,"gpu_twig")
                row=col.row()
                row.enabled=p.gpu_foliage
                if p.shot=="17":row.prop(p,"gpu_mist")
            if p.shot=="22" and p.preset=="efficient":
                row=l.row()
                row.enabled=p.gpu_camera and batch
                row.prop(p,"gpu_snow")
            if p.shot=="21":
                l.prop(p,"gpu_pond")
                row=l.row()
                row.enabled=p.gpu_camera and batch
                row.prop(p,"gpu_snow")
                canopy=l.row()
                canopy.enabled=row.enabled and p.gpu_snow
                canopy.prop(p,"winter_leaves")
                row=l.row()
                row.enabled=p.gpu_snow and p.gpu_pond and p.gpu_camera and batch
                row.prop(p,"gpu_swell")
                mirror=l.row()
                mirror.enabled=row.enabled and p.gpu_swell
                mirror.prop(p,"gpu_mirror_snow")
                reflected=l.row()
                reflected.enabled=mirror.enabled and p.winter_leaves
                reflected.prop(p,"winter_mirror")
            l.prop(p,"gpu_lens")
            if batch and p.gpu_camera:l.prop(p,"parallel_hits")
            if p.shot=="14" and p.preset=="efficient":
                row=l.row()
                row.enabled=batch and p.gpu_camera and not p.custom
                row.prop(p,"gpu_spill_drop")
            if p.shot in RAIN_SHOTS: l.prop(p,"gpu_rain")
            if p.shot in RAIN_LIGHT_SHOTS and p.gpu_rain:
                if p.shot=="7":l.prop(p,"full_rain")
                l.prop(p,"gpu_rain_paths")
                if p.gpu_rain_paths:l.prop(p,"gpu_rain_light")
                if p.shot=="7" and p.preset=="efficient":
                    row=l.row()
                    row.enabled=batch and p.gpu_camera and p.gpu_rain_paths and p.gpu_rain_light and not p.custom
                    row.prop(p,"gpu_terrace_segments")
                if p.shot in DROP_SHOTS and p.preset=="efficient" and p.gpu_rain_paths and p.gpu_rain_light:
                    l.prop(p,"gpu_drop_light")
                    if p.gpu_drop_light:
                        row=l.row()
                        row.enabled=batch and p.gpu_actors and p.gpu_camera and not p.custom
                        row.prop(p,"gpu_drop_segments")
        l.prop(p,"threads")
        l.operator('ame.release')
        l.operator('ame.setup')
        l.operator('render.render',text="渲染当前帧   F12",icon='RENDER_STILL')
        if _last_stats:
            m=_last_stats
            box=l.box()
            box.label(text=f"上次 · 镜头 {m.shot} 帧 {m.frame} · 后端 {m.seconds:.2f} 秒")
            light={"dxr":"DXR","cache":"磁盘缓存","cpu":"CPU"}.get(m.light,"未知")
            box.label(text=f"光照 {light} · {m.samples} 采样" + (" · 复用场景" if m.warm else ""))
            if m.total:
                box.label(text=f"植被实例 {m.total:,} · 裁剪 {m.removed:,} · 简化 {m.simplified:,}")
            box.label(text="求交 · "+REASONS.get(m.reason,m.reason))
            if m.budget_bytes:
                box.label(text=f"本进程本地显存 {m.local_bytes/1048576:.0f} / {m.budget_bytes/1048576:.0f} MiB")
            if m.read_bytes:
                box.label(text=f"上传 {m.upload_bytes/1048576:.1f} · 回读 {m.read_bytes/1048576:.1f} MiB")
                box.label(text=f"其中主光线回读 {m.primary_bytes/1048576:.1f} MiB")
            if m.stand_vertices:
                box.label(text=f"植被常驻 {m.stand_bytes/1048576:.1f} MiB · {m.stand_vertices:,} 顶点")
                box.label(text=f"加速结构复用 {m.stand_reuse} · 更新 {m.stand_refit}")
            if m.pose_vertices:box.label(text=f"GPU 风动 {m.pose_vertices:,} 顶点"+(" · 端点复用" if m.pose_reused else " · 首次上传"))
            if m.shelf_hits:box.label(text=f"GPU 池底光照 {m.shelf_hits:,} 次，反射滤波 {m.cone_hits:,} 次")
            if m.pattern_hits:box.label(text=f"GPU 材质纹理 {m.pattern_hits:,} 次")
            if m.camera_limit:
                box.label(text=f"DXGI {m.adapter} · 显存 {m.vram_mb} MiB · 预算 {m.budget_mb} MiB")
                box.label(text=f"批次上限 {m.camera_limit:,} · 提前提交 {m.queued_rays:,} 条")
            if m.primary:
                box.label(text=f"DXR 主光线 {m.primary:,}")
                box.label(text=f"其中 GPU 生成 {m.generated:,}")
                if m.wet_cells:box.label(text=f"水量求解候选单元 {m.wet_cells:,}")
                if m.live_faces:box.label(text=f"DXR 前景 {m.live_faces:,} 个三角形")
                if m.shell_faces:box.label(text=f"DXR 水下网格 {m.shell_faces:,} 面")
                if m.fold_air:box.label(text=f"DXR 首层反射 {m.fold_air:,} · 折射 {m.fold_wet:,}")
                if m.saved:box.label(text=f"GPU 合并重复着色 {m.saved:,} 次")
                if m.evaluated:box.label(text=f"实际采样采用 DXR 世界求交 {m.used/m.evaluated:.1%}")
                if m.reflect:box.label(text=f"DXR 池面反射 {m.reflect:,}")
                box.label(text=f"其中建场 {m.setup:.2f} 秒 · 批处理 {m.batch:.2f} 秒")
            box.label(text=f"采样 {m.trace:.2f} 秒 · 光学 {m.optics:.2f} 秒")
            box.label(text=f"CPU 采样循环 {m.cpu_samples:.3f} 秒 · 泛光 {m.bloom:.3f} 秒")
            box.label(text=f"景深 {'混合' if m.lens_gpu else 'CPU'} {m.defocus:.3f} 秒")
            box.label(text=f"雨滴 {'混合' if m.rain_gpu or m.spill_probes else 'CPU'} {m.rain_image:.3f} 秒")
            if m.spill_probes:
                box.label(text=f"GPU 雨滴光路 {m.spill_drops:,} 滴 · {m.spill_probes:,} 次采样 · CPU 合成")
            if m.decode_parallel:
                box.label(text=f"CPU 并行整理命中 {m.decode_parallel} 批")
            if m.secondary_bytes:
                box.label(text=f"次级风动简化 · {m.secondary_bytes/1048576:.1f} MiB")
            elif m.cpu_wind:
                box.label(text=f"CPU 风动建场 {m.cpu_wind:.3f} 秒")
            if m.wind_faces:
                label="更新" if m.refit else "初建"
                box.label(text=f"风动加速结构 · {label} · {m.wind_faces:,} 面")
            if m.echo_lit:box.label(text=f"GPU 倒影材质查询 {m.echo_lit:,} 条")
            if m.rain_lit:box.label(text=f"GPU 雨滴着色 {m.rain_lit:,} 条")
            if m.rain_segments and m.rain_gpu:
                box.label(text=f"GPU 雨滴快门分段 {m.rain_segments:,} 段 · {m.rain_dispatches} 批")
            if m.drop_samples:box.label(text=f"GPU 雨滴表面采样 {m.drop_samples:,} 次")
            if m.rain_paths:box.label(text=f"GPU 雨滴出射 {m.rain_paths:,} 条")
            if m.shot=="0" and m.wave_normals:box.label(text=f"GPU 水面法线 {m.wave_normals:,} · 高光 {m.wave_colors:,}")
            if m.shot in WIDE_SHOTS|OPTICAL_SHOTS and m.wave_normals:box.label(text=f"GPU 水面法线 {m.wave_normals:,} 条")
            if m.flower_faces:box.label(text=f"独立花朵场景 {m.flower_faces:,} 面")
            if m.petal_hits:box.label(text=f"GPU 花瓣细节 {m.petal_hits:,} 次")
            if m.petal_cells:box.label(text=f"GPU 花瓣透光网格 {m.petal_cells:,} 格")
            if m.window_samples:box.label(text=f"GPU 倒影光源 {m.window_samples:,} 样本")
            if m.tide_samples:box.label(text=f"GPU 透射光 {m.tide_samples:,} 样本")
            if m.path_pairs:box.label(text=f"共用起点 {m.path_pairs:,} 对，减少上传 {m.path_pairs*20/1048576:.1f} MiB")
            if m.water_sun:box.label(text=f"GPU 水面阴影批次内光线 {m.water_sun:,} 条")
            if m.closing_masks:box.label(text=f"片尾水面纹理 {m.closing_masks:,} 次")
            if m.wet_read:box.label(text=f"水量回读 {m.wet_read/1048576:.2f} MiB")
            if m.water_groups:box.label(text=f"合并水面着色像素 {m.water_groups:,}")
            if m.terrace_single:box.label(text=f"单次着色像素 {m.terrace_single:,}")
            if m.tile_grain:box.label(text=f"GPU 石材纹理 {m.tile_grain:,} 次")
            if m.pool_rays:box.label(text=f"独立水洼反射请求 {m.pool_rays:,} 条")
            if m.koi_depth:box.label(text=f"GPU 鱼池折射深度 {m.koi_depth:,} 次")
            if m.koi_rings:box.label(text=f"GPU 鱼池弧纹 {m.koi_rings:,} 次")
            if m.spray_hits:box.label(text=f"GPU 雨雾命中 {m.spray_hits:,} 次")
            if m.film_pixels:box.label(text=f"GPU 合成 {m.film_pixels:,} 像素")
            if m.primary_fog:box.label(text=f"GPU 主光线雾化 {m.primary_fog:,} 次")
            if m.wood_echoes:box.label(text=f"GPU 湿木材反射 {m.wood_echoes:,} 条")
            if m.shot=="13" and m.echoes:box.label(text=f"GPU 湿叶反射 {m.echoes:,} 条")
            elif m.echoes:box.label(text=f"GPU 湿地面反射 {m.echoes:,} 条")
            if m.ground_ao:box.label(text=f"GPU 地表遮挡 {m.ground_ao:,} 次")
            if m.shot=="17":
                if m.mist_gpu:box.label(text=f"GPU 雾气积分含读回 {m.mist_batch*1000:.1f} ms")
                box.label(text=f"GPU 枝条 {m.twig_primary:,} · 倒影 {m.twig_mirror:,}")
                box.label(text=f"GPU 水面法线 {m.wave_normals:,} · 底色 {m.wave_colors:,}")
            if m.shot in FOLIAGE_SHOTS|{"6","7","21"}:
                box.label(text=f"GPU 树冠预着色 {m.leaves:,} · 倒影 {m.mirror_leaves:,}")
            if m.shot in {"21","22"}:
                box.label(text=f"GPU 积雪 {m.snow_hits:,} · 倒影 {m.mirror_snow:,}")
            if m.rock_primary or m.rock_mirror:
                box.label(text=f"GPU 岩石 {m.rock_primary:,} · 倒影 {m.rock_mirror:,}")
                box.label(text=f"岩石批次 {1000*m.rock_batch:.1f} ms · GPU {1000*m.rock_gpu:.1f} ms")
            if m.pond_rays:
                box.label(text=f"池底折射 {m.pond_rays:,} 条")
                if m.wave_normals:
                    box.label(text=f"冬景水面 {m.wave_normals:,} · 池底计入反射")
                elif m.gpu_clock: box.label(text=f"GPU 池底着色 {m.pond_seconds*1000:.2f} ms")
            if m.gpu_clock:
                if m.submits:box.label(text=f"GPU 队列 {m.queue_span*1000:.1f} ms · 等待 {m.fence_wait*1000:.1f} ms · {m.submits} 次提交")
                secondary="反射及雨滴" if m.rain_paths or m.drop_samples else "反射"
                box.label(text=f"GPU 主光线含着色 {m.gpu_primary*1000:.1f} / {secondary} {m.gpu_reflect*1000:.1f} ms")
                box.label(text=f"GPU 光学与雾气内核合计 {m.gpu_post*1000:.2f} ms")
            if m.rain: box.label(text="雨水轨迹 · 命中缓存")
        l.prop(p,'controls')
        if p.controls:
            for k,*_ in OVERRIDES:
                row=l.row(align=True)
                row.prop(p,'use_'+k,text='')
                col=row.column()
                col.enabled=getattr(p,'use_'+k)
                col.prop(p,k)

classes=(AGSettings,AGEngine,AGSetup,AGRelease,AGDesk,AGSequence,AGSidebar,AGWorkbench,AGPanel)
def register():
    for c in classes: bpy.utils.register_class(c)
    bpy.types.Scene.ame=PointerProperty(type=AGSettings)
    bpy.app.handlers.load_pre.append(before_load)
    bpy.app.handlers.frame_change_pre.append(film_switch)
def unregister():
    bpy.app.handlers.load_pre.remove(before_load)
    bpy.app.handlers.frame_change_pre.remove(film_switch)
    release()
    del bpy.types.Scene.ame
    for c in reversed(classes): bpy.utils.unregister_class(c)
