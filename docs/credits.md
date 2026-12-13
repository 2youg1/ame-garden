# Credits

[Project](../README.md) · [Data transformations](../DATA.md) · [Material manifest](../assets/materials.json)

## Survey

**東京都デジタルツイン実現プロジェクト　区部点群データ**  
Tokyo Metropolitan Government, Bureau of Digital Services. Tokyo 23 wards, tile 09LD1761, 2023 survey, 2024 release. [Source catalogue](https://catalog.data.metro.tokyo.lg.jp/dataset/t000029d0000000024) · [Download catalogue](https://www.geospatial.jp/ckan/dataset/tokyopc-23ku-2024) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)

The distributed derivatives are cropped, translated, resampled and colour-quantised where relevant. The roof fit, inferred garden details, canopy grouping, water, seasonal reconstruction and lighting are project-specific changes. Please retain attribution and identify further changes when redistributing the survey or its derivatives.

## Texture and stone scans

These [Poly Haven](https://polyhaven.com/) assets are [CC0](https://creativecommons.org/publicdomain/zero/1.0/). The small stone library contains geometry from the two rock sets. The build script fetches texture files directly from Poly Haven and verifies their digests.

| Source | Artist credits | Used in the project |
| --- | --- | --- |
| [japanese zelkova bark](https://polyhaven.com/a/japanese_zelkova_bark) | Charlotte Baglioni | Maps |
| [trident maple bark](https://polyhaven.com/a/trident_maple_bark) | Charlotte Baglioni | Maps |
| [hinoki planks](https://polyhaven.com/a/hinoki_planks) | Charlotte Baglioni | Maps |
| [japanese cedar planks](https://polyhaven.com/a/japanese_cedar_planks) | Charlotte Baglioni, Rico Cilliers | Maps |
| [Rough Wood](https://polyhaven.com/a/rough_wood) | Rob Tuytel | Local contrast and reconstructed small-scale relief on the seat |
| [weathered brown planks](https://polyhaven.com/a/weathered_brown_planks) | Dimitrios Savva, Rico Cilliers | Maps |
| [leaf scattered gravel](https://polyhaven.com/a/leaf_scattered_gravel) | Dimitrios Savva | Maps |
| [forest ground 04](https://polyhaven.com/a/forest_ground_04) | Rob Tuytel, Rico Cilliers | Maps |
| [mossy rock](https://polyhaven.com/a/mossy_rock) | Rob Tuytel | Maps |
| [concrete moss](https://polyhaven.com/a/concrete_moss) | Rob Tuytel | Maps |
| [granite tile](https://polyhaven.com/a/granite_tile) | Charlotte Baglioni | Maps |
| [gravel ground 01](https://polyhaven.com/a/gravel_ground_01) | Rob Tuytel | Maps |
| [grass path 2](https://polyhaven.com/a/grass_path_2) | Rob Tuytel | Maps |
| [fine grained wood](https://polyhaven.com/a/fine_grained_wood) | Rob Tuytel | Maps |
| [rock moss set 01](https://polyhaven.com/a/rock_moss_set_01) | Kless Gyzen | Maps and meshes |
| [rock moss set 02](https://polyhaven.com/a/rock_moss_set_02) | Kless Gyzen | Maps and meshes |
| [green metal rust](https://polyhaven.com/a/green_metal_rust) | Rob Tuytel | Maps |
| [snow 02](https://polyhaven.com/a/snow_02) | Rob Tuytel | Maps |
| [metal plate 02](https://polyhaven.com/a/metal_plate_02) | Rob Tuytel | Maps |
| [Shrub 03](https://polyhaven.com/a/shrub_03) | Rico Cilliers | Section of the 4K leaf atlas, including normal and roughness, fitted to the windfall on the roof |

## Visual and natural history references

- [Garden photographs](https://alan-d-haller.info/travel_jp/thegardenofwords) were consulted for the low bridge, roof construction, seat and paving.
- [Shinjuku Gyoen nature records](https://fng.or.jp/shinjuku/wp-content/uploads/2024/09/20240903k07.pdf) and a [species profile](https://www.satomori.jp/archives/seibutsuzukan/692) informed the size and markings of the damselfly.

The photographs, third-party footage and soundtrack are excluded from the source distribution. Image plates in the gallery come from the garden renderer.

## Software

The renderer uses [Intel Embree](https://www.embree.org/) for ray queries. [Blender](https://www.blender.org/) and Cycles provide an editable lighting workflow. [FFmpeg](https://ffmpeg.org/) handles encoding and media checks. These dependencies keep their own terms. The data licences listed here apply to the corresponding third-party assets.
