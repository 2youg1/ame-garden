# Ame Garden DXR · Build 205

**非官方源码预览** · 基于 [2youg1/ame-garden](https://github.com/2youg1/ame-garden) 的 Windows DXR 混合渲染与 Blender 2.5.0 插件。保留原作者的场景和运镜，新增按镜头选择的 GPU 路径、独立植被预览和可编辑相机副本。下面的原版介绍和图像来自上游。

[构建与安装 / Build guide](docs/dxr/build.md) · [技术路线与限制 / Design](docs/dxr/design.md) · [720p 抽测](docs/dxr/comparison.md) · [1080p 连续帧](docs/dxr/sequence.md)

Unofficial source preview for Windows. Build 205 pairs the original C++ renderer with optional DXR paths and a Blender 5.3 add-on. Tested locally on a Radeon RX 6800 XT. NVIDIA hardware is untested. No binaries, generated Blender scene or finished film are included. The upstream README follows.

---

# 青時雨 · Aoshigure

**跟着一滴水，走过新宿御苑的梅雨和初雪。**

[看现场](#从测点到屋檐) · [看模拟](#一滴雨怎样穿过这座庭园) · [运行项目](#先看三维现场) · [验证结果](#怎样检查一场雨) · [技术索引](#从代码追一滴雨) · [English](#english)

![雨后的池岸。阳光穿过林冠，照亮凉亭前的杜鹃与花菖蒲，倒影被细小的水波打散。](docs/gallery/bank.jpg)

*池岸，镜头 17 第 96 帧。由本仓库的 C++ 渲染器输出。下文的高清单帧命令使用同一机位。*

> **30小时，GPT6.3Astra 用 Blender 和自研渲染器重现《言叶之庭》里的东京新宿御苑**

镜头从青枫的叶尖出发，沿着水面经过游鱼和石桥，来到池边的一座凉亭。入冬后，相机回到屋顶上方。枝叶间露出更多天空，积雪让来时的路重新显了出来。

| 成片 | 三维现场 | 渲染与编辑 |
| --- | --- | --- |
| 24 组镜头，4,350 帧 | 东京都航空激光点云与地形栅格 | C++20 · Intel Embree 4 · OpenMP |
| 1920 × 1080，24 fps，181.25 秒 | 米制坐标，程序化建筑、林冠与池岸 | CPU 光线追踪 · Blender · glTF · WebGL 2 |

| ![叶尖悬滴中倒立的林冠](docs/gallery/pendant.jpg) | ![池面一片枫叶旁的水冠](docs/gallery/leaf.jpg) |
| --- | --- |
| **01 · 雨将落**　焦点在水滴里。沿滴面看过去，背景已经倒转。 | **10 · 落枫**　水面托住一片叶，紧挨着它的水冠正在张开。 |
| ![豆娘停在细长的草叶上](docs/gallery/damselfly.jpg) | ![冬季从林冠上方俯看休憩亭](docs/gallery/winter.jpg) |
| **19 · 雨歇**　草叶弯成一条弧，透明的翅脉接住天光。 | **21 · 初雪**　从高处再看四坡顶，白雪勾出了屋面的边界。 |

四张画面取自项目的三维渲染序列。所有示例均来自项目自身，未嵌入电影截图或实景照片。素材来源见[署名页](docs/credits.md)。

## 从测点到屋檐

这座亭子在哪里，抬头看有多高，屋面向哪一边倾斜？这些问题可以先向点云求证。

1. **确定位置。** 从东京都数字孪生项目的 `09LD1761` 图幅裁出庭园局部。以池面为相对高程零点，把测量坐标转换到局部米制空间。仓库里的 [PLY](assets/Gyoen_LiDAR.ply) 保留 183,584 个点。地形网格间距为 12.5 厘米。
2. **拟合屋面。** 对屋顶附近选出的 456 个候选点，用柯西损失联合估计四坡顶的中心、朝向、顶高和坡度。离群点的权重较低，计算误差时仍保留全部候选点。
3. **在同一坐标里检查。** 将柱、梁、椽、金属包边、石质柱础和曲尺形长凳按部件建模。在本地查看器里叠加点云与结构，旋转视角、点选测点，再看模型从侧面和檐下是否仍然成立。

![屋面拟合样本。左图为平面位置，右图为沿坡面的水平距离和相对池面高度。绿色表示垂直残差小于十厘米，橙色表示其余测点。](docs/gallery/roof.svg)

**411 / 456** 个点与拟合屋面的垂直距离小于 10 厘米，所有候选点的绝对垂直残差中位数为 **2.09 厘米**。右图的橙点保留了模型解释不了的部分。这里衡量的是理想屋面和拟合样本的一致程度，不能外推到整座建筑或全园，也不能当作独立测量精度。

| 场景 | 能从现场约束的部分 | 创作与近似 |
| --- | --- | --- |
| 凉亭 | 屋顶的位置、方向、高度与坡度 | 参考地面照片推算柱距、木构节点、长凳断面及五金 |
| 池岸 | 地形起伏、岸线与路径控制点 | 水位、池底、单块石头的位置及水下景物 |
| 林木 | 树冠高度、群落分布和空隙 | 分枝曲线、每片叶子的朝向、季节、风与降雨 |

在仓库根目录运行下面两条命令，就可以从随附数据复查数字并重画上图。只需要 Python 标准库。

```bash
python3 tools/check_assets.py
python3 tools/roof_plot.py build/roof.svg
```

[原始图幅和坐标变换](DATA.md) · [重建脚本](tools/reconstruct.py) · [凉亭几何](src/pavilion.h) · [点云与模型查看器](tools/survey_view.py)

## 一滴雨怎样穿过这座庭园

### 风停之后，叶尖还在动

枝端先被一阵风推开，风停了，叶子还会继续走一小段。[风场曲线](src/windcurve.h)记录随空间传播的受力，按每秒 120 次采样计算阻尼振子的响应。[植物运动](src/plantmotion.h)把这段响应带进快门打开的时间里。这样可以在任意一帧重新取样，分段渲染仍能延续之前的速度和相位。

花的变形还取决于水落在哪里。花菖蒲的特写把液体运动产生的反作用力分到中脉弯曲与花瓣扭转两个方向。池岸成片的杜鹃采用更轻的模型，按花瓣的柔顺性分配载荷，再用[花瓣间的光照传递](src/flowerbounce.h)计算花心的回光。

### 同一阵雨，有三种时间尺度

| 看什么 | 怎样算 | 画面里能看到什么 |
| --- | --- | --- |
| 雨滴穿过快门 | [雨线积分](src/rainslice.h)在同一时刻累计投影面积与预乘辐亮度，遮挡同时作用在两者上 | 雨滴经过暗叶与亮天时亮度不同，被叶缘挡住时，轨迹会断开 |
| 水滴撞上表面 | 特写用粒子和速度网格交换质量与动量，从液体分布重建自由表面。大范围池面用波形和局部扰动 | 水冠升起、回落，细小的次级水滴与远处的波环使用不同尺度 |
| 材料慢慢湿透 | [截雨](src/throughfall.h)、[吸水](src/sorption.h)和[沿边排水](src/edgewater.h)分别处理来水、滞留和离开表面的水 | 檐口会积水再滴落。雨势减弱后，木纤维与凹缝仍保留湿痕 |

微距和远景按可见尺度分别求解。部分近景使用固定的局部接触面，保持液体缓存与支撑物对齐。[模拟笔记](docs/physics.md)说明每种近似在哪些镜头生效。

### 让湿木仍然看得出是木头

干木也会反光。把整块木板的粗糙度一律调低，最先失去的是纤维朝向、端面和木孔的差别。[木材着色](src/woodgloss.h)按入射方向和微表面斜率计算干木的反射。吸水后的颜色变化、水膜覆盖与独立水珠另算。砖石的扫描纹理沿[圆角切面](src/cutface.h)转过去，正面和侧面的粗糙度可以不同。

还有一个很直观的检查方法。顺着雨滴看背景，检查水珠内能否接住一幅倒置的小景。再把视线移到水珠外，木板本身应该依然保留粗糙的起伏。两处高光的形状和移动速度都不相同。

### 画外的天空，也会出现在水里

[大气](src/skyair.h)和[体积云](src/skyradiance.h)为天光、雾气及反射方向提供环境。Embree 加速光线与三维场景的相交查询。近景用半球可见度探针、间接光和透射补足檐下的层次，远景使用方向探针及预滤波植被。取景、入瞳、焦点变化和曝光时序见[摄影说明](docs/photography.md)。

Blender 工具用于编辑相机、几何与材质，最终画面由自研渲染器输出。直接在 Cycles 中渲染同一个模型，光照、雨滴折射、快门积分与调色会有差别。[渲染器架构](docs/renderer.md)解释两条工作流程共有和各自负责的部分。

## 先看三维现场

在 Linux x86-64 上准备 GCC、GNU Make 4.3 或更新版、OpenMP、Embree 4 的头文件及运行库、Python 3.11 和 FFmpeg。FFmpeg 需要包含 ffprobe 和支持 10 位 4:4:4 的 libx264。下面以 Debian 13 为例。安装前可用 `apt-cache policy libembree-dev` 确认版本是 4.x。

```bash
sudo apt install build-essential libembree-dev python3-venv ffmpeg
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements.txt
make check-data
make survey-view
```

用支持 WebGL 2 的浏览器打开 `build/Survey.html`，可以旋转现场、对齐点云和屋面、点选测点。也可以将 `build/Pavilion.glb` 导入 Blender。这个入口无需下载材质。若 Embree 安装在自定义目录，可给 make 传入 `CPPFLAGS=-I/path/to/include` 和 `LDLIBS="-L/path/to/lib -lembree4"`。

## 出一张池岸画面

```bash
make example
```

第一次运行会按 [清单](assets/materials.json) 下载并校验 Poly Haven 的 CC0 贴图。结果写入 `renders/pond.png`。渲染器会先构建几何、光照和反射缓存，首帧需要额外时间。先从一个进程开始，尤其是包含完整林冠的镜头。

```bash
# 同一机位提高采样，输出一张 16 位 PNG
python3 tools/frame.py 17 96 --engine ./garden-steady -w 1920 -n 20 -q 2 --threads 8 -o renders/bank.png

# 补齐杉木切片和座板纤维数据，检查檐下的雨
make assets
python3 tools/frame.py 7 78 --engine ./garden-steady -w 960 -n 10 -q 0 --threads 4 -o renders/shelter.png
```

镜头编号和镜头内帧号都从 0 开始。[剪辑表](src/cuts.h) 是渲染、混音和封装的共同时间基准。`-n` 控制采样数，`-q` 控制渲染质量。一次渲染多个相邻帧可共用场景预计算。`garden-steady` 禁用浮点快速重排。

## 在 Blender 中编辑

使用 Blender 4.3 或兼容版本。先执行 `make assets`，再导出池岸镜头。场景文件用米为单位，保留物体分组和实例。

```bash
mkdir -p build
make scene-export
./scene-export build/bank.scene 17 96
blender -b --factory-startup --python blender/build.py -- build/bank.scene build/bank.blend --detail bank
```

需要检查完整场景时，将导出命令改为 `./scene-export build/garden.scene 17 96 --ensemble`，再用 `--detail full` 导入这个文件。完整导出和贴图打包会占用较多内存与磁盘。花瓣形变、云层体数据等可选参数见 [导入脚本](blender/build.py)。

## 模拟与剪辑

| 镜头 | 内容 | 额外准备 |
| --- | --- | --- |
| 00–01 | 青枫和叶尖的水滴 | 基础贴图 |
| 02–03 | 坠滴、涟漪、浅水冲击 | `make pool-cache puddle-cache` |
| 04–08 | 石桥、花菖蒲、砖面、凉亭和对岸 | `make petal-cache lumber-cache` |
| 09–12 | 锦鲤、落叶、急雨和檐滴 | 基础贴图 |
| 13–14 | 叶面水膜和桥下水流 | `make wet-cache spill-cache` |
| 15–19 | 水下、枝梢、花岸、木凳与豆娘 | `make lumber-cache microstock` |
| 20–23 | 夏冬俯瞰、雪地和池面 | `make lumber-cache` |

下面的命令可生成完整时间线。模拟缓存需要较长时间，建议先完成上面的单帧检查。分段渲染会记录场景签名并复用通过检查的分块。也可将 `--all` 改成单个镜头编号，按需准备缓存。

```bash
make garden-steady assets
make pool-cache puddle-cache wet-cache spill-cache petal-cache
python3 tools/render_shots.py --engine ./garden-steady --all -w 1920 -n 20 -q 2 --threads 8 -o renders/shots

make rain-events
OMP_NUM_THREADS=4 ./rain-events --stream > renders/contacts.rain
python3 tools/rain_sound.py --events renders/contacts.rain --stem renders/weather.wav
python3 tools/assemble.py renders/shots renders/garden.mp4 --audio renders/weather.wav
python3 tools/check_video.py renders/garden.mp4
```

凉亭的空间声使用雨滴与不同材质实际相交的时间、位置和能量。其余镜头按景别与天气合成环境声。混入自己的音乐时，给 `rain_sound.py` 增加 `--music music.wav --mix renders/mix.wav`，再将封装命令的音频改为 `renders/mix.wav`。配乐长度需与剪辑表相符。

## 怎样检查一场雨

一张静帧很难暴露运动里的破绽。把同一滴雨放在不同快门长度下，观察亮度是否无端消失。把一次降雨中到达石沿的水量，与流走、落下和暂存的水量相加比较。最后把同一小段动画切开编码再拼回，逐样本检查接缝。

```bash
make test
```

下表是干净构建的一次运行记录。数值测试用于发现实现错误。它们不代表对真实降雨、材料参数或整片视觉效果的独立标定。

| 可以复查的实验 | 本次结果 | 入口 |
| --- | --- | --- |
| 遍历 156 组快门与投影条件，比较累积值与输入 | 最大相对损失约 0.020% | [快门积分](tools/test_rainslice.cpp) |
| 跟踪石沿的来水、滞留、滴落与排水 | 约 0.4121 mL 来水，0.2898 mL 滴落，0.1223 mL 暂存，普通工况最大收支残差低于 10⁻⁷ mL | [薄膜与排水](tools/test_edgewater.cpp) |
| 计算 1,500 朵花的瓣间光传递，检查互易性 | 最大互易误差约 4.04 × 10⁻⁸ | [花瓣回光](tools/test_flowerbounce.cpp) |
| 连续编码与分段编码各 8 帧，逐样本比较 | BT.709 和 BT.2020 PQ 两组 10 位 4:4:4 测试均完全一致 | [交付测试](tools/verify_delivery.py) |

**检查动态。** 用 [cutboard.py](tools/cutboard.py) 按镜头抽帧，先排查跳色和构图变化。再看 [check_video.py](tools/check_video.py) 生成的帧数、时间戳偏差、相邻帧差与重复帧报告。片尾淡黑可以出现连续相同帧，镜头内意外停住的枝条、雨滴和倒影要回到原段检查。

**检查音画。** `python3 tools/check_audio.py renders/weather.wav renders/garden.mp4 --track 0` 从封装后的音轨解码，核对起点、长度与局部延迟。如果使用混音，请把参考文件换成混音源。

## 从代码追一滴雨

| 想看什么 | 实现入口 |
| --- | --- |
| 阵风如何带动枝条，再传到叶尖 | [风力响应](src/windcurve.h) · [快门内运动](src/plantmotion.h) |
| 叶冠如何截雨，水怎样沿屋檐汇聚 | [降雨路径](src/throughfall.h) · [材料表面积水](src/rainbed.h) |
| 怎样保留透明水滴的暗部和高光 | [界面光学](src/airlens.h) · [成像](src/showerlens.h) · [快门积分](src/rainslice.h) |
| 干燥、潮湿、珠状水和水膜如何共存 | [吸附](src/sorption.h) · [湿木](src/woodgloss.h) · [石材](src/stoneoptics.h) |
| 花瓣怎样受力并把光反射给邻瓣 | [花簇](src/bankbloom.h) · [瓣间回光](src/flowerbounce.h) |

[物理说明](docs/physics.md) 列出更多按专题拆分的实验和近似条件。

## 范围与授权

地形、屋面拟合及植被分布使用东京都公开点云。榫接、隐藏结构、单片叶形和天气按现场尺度推演。屋面测点残差只描述拟合的屋面。不同景别采用不同精度的几何和模拟，无法将本项目作为全园的测绘底图使用。

示例画面由本项目生成，涉及的测绘数据和贴图归属见[署名](docs/credits.md)。项目代码按 [GNU GPL 3.0](LICENSE) 发布。独立工具保留文件头已有的许可证。东京都点云及衍生数据遵循 CC BY 4.0，Poly Haven 素材采用 CC0。来源、作者和修改说明见 [数据说明](DATA.md) 和 [署名](docs/credits.md)。

仓库提供程序、数据与构建步骤。没有附带电影画面、参考照片、配乐、渲染账户、私有工作流或成片。部分镜头在创作过程中按不同版本定稿，当前代码统一了共享算法，重渲时的采样和个别细节可能与成片有差异。

## English

**Aoshigure** is a short, rain-led journey through a reconstructed corner of Shinjuku Gyoen in Tokyo. The camera follows water from a maple tip into a pond and back to a timber pavilion, revisiting its roof in snow.

The project combines a city survey with procedural geometry, wind-driven plant motion, local fluid solvers and a C++20 CPU renderer built on Intel Embree 4. Blender tools expose geometry, cameras and editable materials. The final lighting, water optics and exposure come from the custom renderer.

- **Inspect the evidence.** Run `python3 tools/check_assets.py` with standard Python. The median absolute vertical residual is 2.09 cm for the 456 points used to fit the ideal roof. This figure measures the fit at the roof only. See the [survey notes](DATA.md) for the original data and limitations.
- **Explore the site.** With the build dependencies installed, run `make survey-view` and open `build/Survey.html` in a WebGL 2 browser. Rotate the shelter against the point cloud or import `build/Pavilion.glb` in Blender.
- **Render a shot.** Run `make example` to fetch the CC0 material maps and render `renders/pond.png`. Run `make test` for numerical and encoding checks.
- **Read the methods.** [Renderer](docs/renderer.md) · [Water, wind and optics](docs/physics.md) · [Photography](docs/photography.md) · [Credits and asset licences](docs/credits.md)

Code is published under [GNU GPL 3.0](LICENSE), subject to the notices in individual files. The source distribution excludes the soundtrack, film material, reference photography and finished movie.
