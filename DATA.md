# Survey and provenance

[中文说明](#数据与重建范围) · [Project](README.md) · [Credits](docs/credits.md)

The centre of the shelter roof is **35.684816° N, 139.708098° E** in the Japanese traditional garden at Shinjuku Gyoen, Tokyo. This study uses an airborne laser survey, a terrain grid, observations from ground photographs and procedural modelling. It represents one part of the park. Details under the trees, in the shelter and below water require interpretation.

## Source and attribution

**東京都デジタルツイン実現プロジェクト　区部点群データ**  
Tokyo Metropolitan Government, Bureau of Digital Services. Tokyo 23 wards, 2023 acquisition, 2024 release. Tile `09LD1761`. Reused and modified under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

[Metropolitan open-data catalogue](https://catalog.data.metro.tokyo.lg.jp/dataset/t000029d0000000024) · [Geospatial Information Center](https://www.geospatial.jp/ckan/dataset/tokyopc-23ku-2024) · [LAS](https://japan-pointcloud.s3.ap-northeast-1.amazonaws.com/Tokyo/2024/01/LP/Original/LAS/09/LD/17/09LD1761.zip) · [Grid](https://japan-pointcloud.s3.ap-northeast-1.amazonaws.com/Tokyo/2024/01/LP/Grid/TIFF/09/LD/17/09LD1761.zip)

Changes include cropping, translating to a local metric frame, colour quantisation, terrain interpolation, fitting a roof, grouping crown samples, mapping the shore and paths, sculpting the bed of the pond, meshing and rendering. The orthophoto was consulted for site layout. The two download links above suffice for the supplied masks and reconstruction code. The source catalogue warns that the survey may include outliers. The model has no official status.

## Three ways to check the fit

1. `python3 tools/check_assets.py` checks eight SHA-256 digests and computes the roof statistics from the supplied PLY using only the Python standard library.
2. `make survey-view` builds a local WebGL 2 viewer and a small glTF. Select the roof view in `build/Survey.html`. Pick a coloured point to read its height and signed vertical offset. Lift the roof to see the inferred framing. The viewer uses the same meshes as the film with simplified materials and a reduced terrain grid. The point layer uses enhanced colours for legibility. There are no runtime downloads.
3. Rebuild the crop and terrain from the original public tile. The script checks both archives before extraction. Keep the source cache for an offline repeat.

```sh
python3 -m pip install -r requirements-survey.txt
python3 tools/reconstruct.py --compare
python3 tools/reconstruct.py --offline --compare
```

The default output is `reconstructed/`. The script leaves `assets/` untouched. Numeric dependencies and architectures can affect the least significant bits. The reference files were reproduced byte for byte in the build environment.

## Units and axis conventions

The horizontal coordinate reference system is [JGD2011, Japan Plane Rectangular CS IX](https://epsg.io/6677). The height reference in the scene is a chosen pond level of 28.615 m. Coordinates use metres. The PLY and Blender are Z-up. C++ and glTF are Y-up.

| Space | X | Y | Z |
| --- | --- | --- | --- |
| PLY and Blender | East + 11335.31937068 | North + 34960.8701883 | Height − 28.615 |
| Renderer and glTF | East + 11335.31937068 | Height − 28.615 | −North − 34960.8701883 |

The local roof apex is roughly 3.915 m above this datum. A Cauchy loss with a 0.04 m scale fits the centre, angle, peak elevation and common pitch of four planes to a rectangular height selection. In local east–north coordinates rotate the basis by −24.597° and take the larger absolute coordinate as the horizontal run. For a point with rotated coordinates `u, v` the fitted height above water is approximately `3.9148 − 0.229851 × max(|u|, |v|)`.

Of **456** candidate observations, **411** have an absolute vertical residual below 0.10 m. The median of all 456 absolute residuals is **0.0209 m**. This measures the agreement of the idealised planes with their fitting samples. It gives no accuracy estimate for the surrounding garden. The rendered roof adds shallow curvature, edging, overlaps, fasteners and ridge caps.

## Which details come from measurements

| Layer | Basis | Treatment |
| --- | --- | --- |
| Airborne returns | 7,767,611 observations in the original tile | The PLY preserves 183,584 positions within a 59 × 59 m crop. It retains classification and stores 8-bit colour. |
| Ground | 0.25 m grid | Bilinear interpolation on a 0.125 m working grid over 144 × 144 m. Local corrections for banks, crossing clearance and the plinth. Smoothing follows. |
| Canopy | Class 1 returns over 3.6 m above ground | 10,487 occupied cells at 1.53 m resolution provide centres, counts and exposure. Stems, branches, leaf outlines, species choices and seasonal variation are procedural. |
| Architecture | Fitted roof and ground reference photographs | Post spacing, timber profiles, benches, seams and fittings are modelled estimates. The plinth uses 32 × 32 individual tiles. |
| Pond and paths | Traced control points and terrain | Interpolated boundaries, inferred bed and water level. Stones, leaves, wildlife and weather are authored scene elements. |

## File layout

The numeric files are little-endian. `assets/site.bin` begins with an unsigned 32-bit dimension and three float32 values for spacing, western origin and northern row in the renderer frame. Each row-major sample stores corrected height, signed shore distance, signed path distance and source height relative to the water. Negative distances are inside. `assets/crown.dat` lists X, Y, Z, sample count and openness. `assets/shore.dat` lists ring ID, X and Z for the outer pond and its island. [The PLY reader](tools/check_assets.py) documents the 16-byte records.

The stone meshes and texture maps have separate sources and terms. See [credits](docs/credits.md) and [the asset manifest](assets/materials.json).

## 数据与重建范围

场景位于东京新宿御苑日本庭园的一座四坡顶休憩亭附近。测绘基础来自东京都数字孪生项目的航空激光扫描和高程栅格，图幅为 `09LD1761`。发布者是东京都数字服务局，按 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) 许可使用。原始数据链接和加工说明见上文。

原始图幅包含 7,767,611 个回波。可在离线查看器内检查的 59 × 59 米区域保留了 183,584 个点。点云与模型共享以米为单位的局部坐标系。地形在原始 0.25 米高程网格上插值，并局部修整了岸线、桥下净空和亭基。插值网格的间距为 0.125 米。树冠以 1.53 米的三维网格统计，再据此构造树木。栏杆、檐下构件、长凳、池底和植物细部均经过人工推定或程序建模。

在 456 个屋面候选点中，411 个与简化拟合面的垂直距离小于 10 厘米。全体候选点的绝对高差中位数为 2.09 厘米。该数值仅描述这组点与四坡面的吻合程度，不能用于推断整座亭子或园区的建模精度。

运行 `make survey-view` 后，用支持 WebGL 2 的浏览器打开 `build/Survey.html`。按 1 到 4 切换视角，空格切换图层，R 复位。点选屋面候选点可读出高程和有符号高差。揭顶时，金属屋面和木护板会一起隐藏，露出放射状椽子和梁架。查看器采用简化材质，完整的光照、雨水和植物见渲染器与 Blender 工程。
