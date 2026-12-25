"""Run from a prepared checkout. Never starts Blender."""
from pathlib import Path
import os
import subprocess
import sys

root = Path(__file__).resolve().parents[2]
os.chdir(root)
bin_dir = Path(os.environ["GARDEN_TOOLS"]).resolve() / "ucrt64/bin"
os.environ["PATH"] = str(bin_dir) + os.pathsep + os.environ["PATH"]
Path("build").mkdir(exist_ok=True)

def run(*cmd):
    subprocess.run(cmd, check=True)

for source, target in (("export", "scene-export"), ("viewport_tracks", "tracks")):
    run(bin_dir / "g++.exe", "-std=c++20", "-O1", "-fopenmp", "-ffp-contract=off",
        "-Wa,-mbig-obj", "-Wl,--stack,33554432", f"blender/{source}.cpp",
        "-lembree4", "-lbcrypt", "-o", f"build/{target}.exe")
run("build/scene-export.exe", "build/structure.scene", "17", "96", "--structure")
run(sys.executable, "tools/survey_view.py", "build/structure.scene",
    "--glb", "build/Pavilion.glb", "--html", "build/Survey.html")
run("build/scene-export.exe", "build/viewport.scene", "17", "89", "--ensemble")
for i in range(24):
    run("build/tracks.exe", f"build/vp{i}.scene", str(i))
