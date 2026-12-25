"""Compile the garden compute kernels with a local Microsoft DXC installation."""
import ctypes as c
from pathlib import Path
import sys
import uuid

ptr = c.c_void_p
size = c.c_size_t
dll = c.WinDLL(str(Path(sys.argv[1]).resolve(strict=True)))
def guid(s):
    return (c.c_ubyte*16).from_buffer_copy(uuid.UUID(s).bytes_le)
def method(obj,index,ret,*args):
    addr = c.cast(obj,c.POINTER(c.POINTER(ptr))).contents[index]
    return c.WINFUNCTYPE(ret,ptr,*args)(addr)
def check(hr):
    if hr < 0:
        raise RuntimeError(hex(hr & 0xffffffff))

class Buffer(c.Structure):
    _fields_=[('data',c.c_char_p),('size',size),('encoding',c.c_uint)]

compiler=ptr()
check(dll.DxcCreateInstance(guid('73e22d93-e6ce-47f3-b5bf-f0664f39c1b0'),
                            guid('228b4687-5a6a-4730-900c-9702b2203f54'),c.byref(compiler)))
for output in sys.argv[2:]:
    entry=output.removeprefix("Pattern")
    patterns=entry!=output
    parts={
        "ResidentPose":["resident_pose"],
        "MistGrid":["leaf_noise","mist_grid"],
        "PondBed":["pond"],"RockDetail":["rock","rock_surface","rock_skin","rock_main"],
        "WinterWater":["bindings","snow","winter_canopy","pond","ripple","wave_band","winter_water","closest"],
        "FishFoliage":["bindings","leaf_noise","sun_lookup","foliage","twig","ripple","fish_water","closest"],
        "FishWater":["bindings","ripple","fish_water","closest"],
        "MapleGlints":["bindings","ripple","wave_band","maple_water","maple_glints","closest"],
        "ClosingSun":["bindings","leaf_noise","sun_lookup","ripple","wave_band","maple_water","fish_water","closest"],
        "ClosingWater":["bindings","ripple","wave_band","maple_water","fish_water","closest"],
        "MapleWater":["bindings","ripple","wave_band","maple_water","closest"],
        "RippleMirror":["bindings","ripple","closest"],
        "RippleFoliage":["bindings","leaf_noise","sun_lookup","foliage","twig","ripple","closest"],
        "Aperture":["optics"],"RainImage":["optics"],
        "MapleCone":["maple_material"],
        "CrownLight":["crown_light"],
        "FilmBudget":["bindings","film_resolve","sample_budget","pack_film"],
        "SampleBudget":["bindings","film_resolve","sample_budget"],
        "RippleBudget":["bindings","ripple_budget"],
        "CameraClosest":["bindings","camera"],
        "Folded":["bindings","closest"],
        "PondRadiance":["bindings","leaf_noise","sun_lookup","pond_fold","windows_light","closest"],
        "PondFold":["bindings","leaf_noise","sun_lookup","pond_fold","closest"],
        "MixedFold":["bindings","closest"],
        "Closest":["bindings","closest"],
        "FoliageClosest":["bindings","leaf_noise","sun_lookup","foliage","twig","spray","camera"],
        "FoliageMirror":["bindings","leaf_noise","sun_lookup","foliage","twig","closest"],
        "WetMeasure":["wet_measure"],
        "WetSum":["wet_measure"],
        "SpillDrop":["bindings","rain_light","drop_light","spill_drop"],
        "TerraceSegments":["bindings","rain_light","drop_light","drop_segments"],
        "DropSegments":["bindings","rain_light","drop_light","drop_segments"],
        "DropLight":["bindings","rain_light","drop_light"],
        "SurfaceLight133":["bindings","rain_light"],
        "PetalWindow":["bindings","petal_window"],
        "PetalClosest":["bindings","petal","camera"],
        "TerraceLight":["bindings","leaf_noise","sun_lookup","foliage","twig","terrace_leaf","ground","camera"],
        "GroundClosest":["bindings","ground","camera"],
        "SnowClosest":["bindings","snow","path_snow","winter_canopy","camera"],
    }.get(entry,["bindings","garden"])
    source=b"\n".join(Path("src",part+".hlsl").read_bytes() for part in parts)
    if patterns:
        assert entry in ("CameraClosest","FoliageClosest","SnowClosest")
        shared=Path("src/leaf_noise.hlsl").read_bytes().replace(b"register(t2)",b"register(t3)")
        shading=Path("src/surface_patterns.hlsl").read_bytes()
        source=b"#define INLINE_PATTERNS 1\nnamespace Grain {\n"+shared+b"\n"+shading+b"\n}\n"+source
    if entry=="FishFoliage":source=b"#define FOLIAGE_CLOSEST 1\n#define FISH_WATER 1\n#define RIPPLE_MIRROR 1\n#define Closest FishFoliage\n"+source
    if entry=="FishWater":source=b"#define FISH_WATER 1\n#define RIPPLE_MIRROR 1\n#define Closest FishWater\n"+source
    if entry=="FilmBudget":source=b"#define FILM_PACKETS 1\n"+source
    if entry=="PondRadiance":
        source=b"#define FOLDED 1\n#define FOLD_PAIR 1\n#define POND_LIGHT 1\n#define POND_WINDOWS 1\n#define Closest PondRadiance\n"+source
    if entry=="PondFold":
        source=b"#define FOLDED 1\n#define FOLD_PAIR 1\n#define POND_LIGHT 1\n#define Closest PondFold\n"+source
    if entry=="MixedFold":
        source=b"#define FOLDED 1\n#define FOLD_PAIR 1\n#define Closest MixedFold\n"+source
    if entry=="Folded":source=b"#define FOLDED 1\n#define Closest Folded\n"+source
    if entry=="MapleCone":
        for part in ("maple_material","maple_glints","submerged_light","cone_filter"):
            source=source.replace(f'#include "{part}.inl"'.encode(),Path(f"src/{part}.inl").read_bytes())
    if entry=="MapleGlints":
        source=source.replace(b'#include "maple_glints.inl"',Path("src/maple_glints.inl").read_bytes())
        source=b"#define MAPLE_GLINTS 1\n#define MAPLE_WATER 1\n#define RIPPLE_MIRROR 1\n#define Closest MapleGlints\n"+source
    if entry=="ClosingSun":source=b"#define CLOSING_SUN 1\n#define CLOSING_WATER 1\n#define MAPLE_WATER 1\n#define RIPPLE_MIRROR 1\n#define Closest ClosingSun\n"+source
    if entry=="ClosingWater":source=b"#define CLOSING_WATER 1\n#define MAPLE_WATER 1\n#define RIPPLE_MIRROR 1\n#define Closest ClosingWater\n"+source
    if entry=="MapleWater":source=b"#define MAPLE_WATER 1\n#define RIPPLE_MIRROR 1\n#define Closest MapleWater\n"+source
    if entry=="WinterWater":
        source=b"#define SNOW_CLOSEST 1\n#define RIPPLE_MIRROR 1\n#define WINTER_WATER 1\n#define Closest WinterWater\n"+source
    if entry in ("RippleMirror","RippleFoliage"):
        source=f"#define RIPPLE_MIRROR 1\n#define Closest {entry}\n".encode()+source
        if entry=="RippleFoliage":source=b"#define FOLIAGE_CLOSEST 1\n"+source
    if entry in ("SurfaceLight133","DropLight","DropSegments","TerraceSegments","SpillDrop"):
        if entry=="SpillDrop":source=b"#define SPILL_DROP 1\n"+source
        if entry=="TerraceSegments":source=b"#define TERRACE_RAIN 1\n#define DropSegments TerraceSegments\n"+source
        source=source.replace(b'#include "wide_rain.hlsl"',Path("src/wide_rain.hlsl").read_bytes())
        source=b"#define GROUND_CLOSEST 1\n#define RainLight SurfaceLight133\n"+source
    if entry=="PetalWindow":
        source=b"#define PETAL_CLOSEST 1\n"+source
    if entry=="PetalClosest":
        source=b"#define PETAL_CLOSEST 1\n#define CameraClosest PetalClosest\n"+source
    if entry=="TerraceLight":
        source=b"#define TERRACE_LIGHT 1\n#define GROUND_CLOSEST 1\n#define FOLIAGE_CLOSEST 1\n#define CameraClosest TerraceLight\n"+source
    if entry=="GroundClosest":
        source=b"#define GROUND_CLOSEST 1\n#define CameraClosest GroundClosest\n"+source
    if entry=="SnowClosest":
        source=b"#define SNOW_CLOSEST 1\n#define CameraClosest SnowClosest\n"+source
    if entry in ("FoliageClosest","FoliageMirror"):
        symbol="CameraClosest" if entry=="FoliageClosest" else "Closest"
        source=f"#define FOLIAGE_CLOSEST 1\n#define {symbol} {entry}\n".encode()+source
    buf=Buffer(source,len(source),65001)
    args=(c.c_wchar_p*6)('-T','cs_6_5','-E',entry,'-O3','-Ges')
    result=ptr()
    check(method(compiler,3,c.c_long,ptr,ptr,c.c_uint,ptr,ptr,ptr)(
        compiler,c.byref(buf),args,len(args),None,guid('58346cda-dde7-4497-9461-6f87af5e0659'),c.byref(result)))
    def blob(slot):
        p=ptr()
        check(method(result,slot,c.c_long,ptr)(result,c.byref(p)))
        if not p: return b''
        return c.string_at(method(p,3,ptr)(p),method(p,4,size)(p))
    errors=blob(5).rstrip(b'\0')
    if errors: print(errors.decode(),file=sys.stderr)
    status=c.c_long()
    check(method(result,3,c.c_long,ptr)(result,c.byref(status)))
    check(status.value)
    destination=Path('build',output+'.dxil')
    code=blob(4)
    if not destination.exists() or destination.read_bytes()!=code:
        destination.write_bytes(code)
