# 青時雨 · Aoshigure

东京新宿御苑一角的三维重建。镜头沿着一滴雨，从青枫叶尖落到水里，经过池岸、石桥和凉亭，最后回到同一片林子。

**24 个镜头组 · 4,350 帧 · 24 fps · 181.25 秒**

[测绘与重建范围](DATA.md) · [水与植物的模拟](docs/physics.md) · [数据与材质署名](docs/credits.md) · [GPL 3.0](LICENSE)

渲染器用 C++20 和 Intel Embree 4 做 CPU 光线追踪。Blender 工具负责场景交换、几何检查、材质和相机编辑。最终镜头还用到自研的光照、雨滴折射、快门积分与调色程序，直接在 Blender 里渲染会得到不同的画面。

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

## 从代码追一滴雨

| 想看什么 | 实现入口 |
| --- | --- |
| 阵风如何带动枝条，再传到叶尖 | [风力响应](src/windcurve.h) · [快门内运动](src/plantmotion.h) |
| 叶冠如何截雨，水怎样沿屋檐汇聚 | [降雨路径](src/throughfall.h) · [材料表面积水](src/rainbed.h) |
| 怎样保留透明水滴的暗部和高光 | [界面光学](src/airlens.h) · [成像](src/showerlens.h) · [快门积分](src/rainslice.h) |
| 干燥、潮湿、珠状水和水膜如何共存 | [吸附](src/sorption.h) · [湿木](src/woodgloss.h) · [石材](src/stoneoptics.h) |
| 花瓣怎样受力并把光反射给邻瓣 | [花簇](src/bankbloom.h) · [瓣间回光](src/flowerbounce.h) |

运行 `make test` 检查数值积分、花瓣、水膜、积雪与编码通路。[物理说明](docs/physics.md) 列出更多按专题拆分的实验和近似条件。

## 范围与授权

地形、屋面拟合及植被分布使用东京都公开点云。榫接、隐藏结构、单片叶形和天气按现场尺度推演。屋面测点残差只描述拟合的屋面。不同景别采用不同精度的几何和模拟，无法将本项目作为全园的测绘底图使用。

项目代码按 [GNU GPL 3.0](LICENSE) 发布。独立工具保留文件头已有的许可证。东京都点云及衍生数据遵循 CC BY 4.0，Poly Haven 素材采用 CC0。来源、作者和修改说明见 [数据说明](DATA.md) 和 [署名](docs/credits.md)。

仓库提供程序、数据与构建步骤。没有附带电影画面、参考照片、配乐、渲染账户、私有工作流或成片。部分镜头在创作过程中按不同版本定稿，当前代码统一了共享算法，重渲时的采样和个别细节可能与成片有差异。

