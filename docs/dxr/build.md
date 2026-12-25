# Build 205 on Windows x64 / 构建与安装

This developer preview requires a local build. Use a fresh clone of the dxr-205 branch. Run commands from the repository root. No CMD launcher, auto-start or bundled binaries.

1. Prepare upstream assets and simulation caches in a compatible upstream build environment. Follow the [original instructions](../../README.md) and [Makefile](../../Makefile). The following targets may fetch material maps. If built separately, copy generated assets back under assets/ including both petal .modes files.

```sh
make assets assets/maple.bin assets/puddle.bin assets/rivulet.bin assets/spill.bin assets/petal0.bin assets/petal1.bin
```

2. On Windows use Python 3.11+ with upstream requirements, MinGW UCRT64 GCC with OpenMP, Embree 4, TBB and D3D12 headers, Microsoft DXC with dxcompiler.dll and dxil.dll, and a DXR 1.1 / SM 6.5 GPU for accelerated paths. Adapt these example PowerShell variables. GARDEN_TOOLS must contain ucrt64/bin. The build script expects the DLL names listed in tools/windows/build_dxr.py.

```powershell
$env:GARDEN_TOOLS = "D:\msys64"
$env:GARDEN_DXC_DLL = "D:\DXC\bin\x64\dxcompiler.dll"
$env:AME_GARDEN_ROOT = (Get-Location).Path
python tools/windows/build_dxr.py --portable
```

The x86-64-v2 executable and dependencies go to build/runtime. Keep the generated .dxil files in build/. Do not copy a machine-specific native executable to another PC.

3. Optional viewport generation. Allow several GB of scratch space. With Blender 5.3.1 on PATH, run each command separately and check its exit code. Close interactive Blender first. The exporter runs the 24 shots sequentially. The builder refuses to overwrite an existing viewport file.

```powershell
python tools/windows/export_viewport.py
blender -b --factory-startup --offline-mode --disable-autoexec --python-exit-code 1 --python blender/build_viewport.py
blender -b --factory-startup --offline-mode --disable-autoexec --python-exit-code 1 --python blender/check_viewport.py
```

4. Set AME_GARDEN_ROOT to this checkout in your Windows user environment for future sessions. Start Blender with that variable set. Install blender/viewport_addon.py from disk and enable Ame Garden DXR. Disable any earlier copy first. Open build/Ame-Garden-Viewport-205.blend. In the 3D View sidebar select 雨庭 → 镜头. Use 全片 for continuous preview or click a shot for local playback. F12 renders one still. Start with 流畅 for foliage. Full density can be expensive.

中文提示：先按原版步骤准备纹理和模拟缓存，再按上述顺序构建。路径均为示例。环境变量 AME_GARDEN_ROOT 指向仓库根目录，重启 Blender 后生效。插件界面为中文。相机与植被预览工程需要自行生成。请先进入分镜模式再输出动画。此预览未在全新电脑上完成端到端验证。
