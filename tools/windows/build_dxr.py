"""Build the DXR kernels and the optimised renderer from the project root."""
from pathlib import Path
import os, subprocess, sys, shutil

root=Path(__file__).resolve().parents[2]
os.chdir(root)
bin_dir=Path(os.environ["GARDEN_TOOLS"]).resolve()/"ucrt64/bin"
os.environ["PATH"]=str(bin_dir)+os.pathsep+os.environ["PATH"]
compiler=bin_dir/"g++.exe"
dll=Path(os.environ["GARDEN_DXC_DLL"]).resolve(strict=True)
Path("build").mkdir(exist_ok=True)
subprocess.run([sys.executable,"tools/windows/dxcompile.py",dll,"PatternCameraClosest","PatternFoliageClosest","PatternSnowClosest","ResidentPose","Sun","Ambient","SkyField","Canopy","Closest","CameraClosest","SampleBudget","FilmBudget","RippleBudget","CrownLight","Folded","MixedFold","PondFold","PondRadiance","MapleCone","SnowClosest","FoliageClosest","FoliageMirror","RippleMirror","MapleWater","ClosingWater","ClosingSun","MapleGlints","FishWater","FishFoliage","RippleFoliage","WinterWater","GroundClosest","TerraceLight","PetalClosest","PetalWindow","MistGrid","RockDetail","Aperture","RainImage","SurfaceLight133","DropLight","DropSegments","TerraceSegments","SpillDrop","WetMeasure","WetSum","PondBed"],check=True)
version=205
native=Path(f"build/garden-blender-v{version}.exe")
portable="--portable" in sys.argv
if portable and ("--meter" in sys.argv or "--publish" in sys.argv):
    raise SystemExit("--portable writes a separate runtime and cannot replace a native build")
runtime=Path("build/runtime")
if "--meter" not in sys.argv:
    runtime.mkdir(exist_ok=True)
    for dep in ("libembree4","libgcc_s_seh-1","libgomp-1","libstdc++-6","libwinpthread-1","libtbb12"):
        shutil.copyfile(bin_dir/(dep+".dll"),runtime/(dep+".dll"))
common=[compiler,"-std=c++20","-O2"]
subprocess.run(common+["-c","src/dxr.cpp","-o","build/dxr.o"],check=True)
subprocess.run(common+["-fopenmp","-march=x86-64-v2" if portable else "-march=native","-ffp-contract=off","-fno-math-errno",
    *(["-DGARDEN_MATERIAL_METER"] if "--meter" in sys.argv else []),
    "-Wa,-mbig-obj","-Wl,--stack,33554432","-DGARDEN_DXR","src/main.cpp","build/dxr.o",
    "-lembree4","-ld3d12","-ldxgi","-lbcrypt","-o",runtime/native.name if portable else f"build/garden-meter{version}.exe" if "--meter" in sys.argv else native],check=True)

if not portable and "--meter" not in sys.argv:
    native.with_suffix(".cpu").write_text(os.environ.get("PROCESSOR_IDENTIFIER",""),encoding="utf8")
    if "--publish" in sys.argv:shutil.copyfile(native,"build/garden-dxr.exe")
