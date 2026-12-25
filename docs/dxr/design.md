# DXR 205 · Design and scope

Modified 2026-12-25 for source distribution. Based on [Aoshigure](https://github.com/2youg1/ame-garden) by 2youg1. Local modifications include C++ scheduling, HLSL kernels, Windows build support and Blender integration, developed with Codex assistance. See [GPL v3](../../LICENSE), [data provenance](../../DATA.md) and [individual credits](../credits.md). Existing notices and separate licenses apply. No external runtime DLLs or newly generated geometry are distributed here.

## Review map

1. [Session entry](../../src/main.cpp) and [DXR implementation](../../src/dxr.cpp) manage frame requests and GPU work. Embree and CPU shading remain in the pipeline. Coverage varies by shot and feature.
2. [Shader compilation](../../tools/windows/dxcompile.py) assembles HLSL variants. [Sampling profile](../../tools/efficiency.json) controls shot-specific budgets. GPU-first mode uses approximations.
3. [Studio](../../blender/viewport_addon.py) exposes independent backend, asset precision and sampling settings. The external process renders the garden scene. Blender mesh edits and node materials do not transfer to DXR.
4. [Camera export](../../blender/viewport_tracks.cpp) and [viewport builder](../../blender/build_viewport.py) produce 24 local tracks plus a 4,350-frame camera. Static foliage instances use a separate viewport stride. Wind, snow and moving water are not reproduced frame by frame.

## How to read the measurements

The [720p comparison](comparison.md) samples three distinct frames per shot. The CPU reference is build 131 original mode at 10 samples. GPU-first uses different budgets. The data does not isolate hardware speedup. [1080p lean](sequence.md) measured six consecutive frames and a return jump per shot. The duration-weighted median of warm frames was 1,242.5 ms on the test setup. This is not an end-to-end movie timing. GPU queue time and CPU time may overlap. Other GPUs, drivers and full-length playback remain unverified.

## 中文摘要

205 采用 CPU 与 GPU 混合计算。视口几何用于构图，F12 由独立渲染器完成。抽测数据来自本机历史记录，不代表跨设备表现。建议先审查场景和相机同步，再分别讨论着色、采样及 GPU 路径。
