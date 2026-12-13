# Cameras, timing and exposure

[Project](../README.md) · [Renderer](renderer.md) · [Rain and water](physics.md)

## A camera in the garden

The camera looks along `target − position`. The world axes are east, up and south. A Blender point has coordinates `(x, −z, y)`. Distances, including the entrance pupil radius, are in metres. Horizontal field of view and roll are in degrees. A focus distance of zero puts the focal plane through the target.

Each row of a custom lens file contains ten numbers in this order.

| Eye | Aim | Horizontal angle | Focus | Pupil radius | Roll |
| --- | --- | --- | --- | --- | --- |
| x y z | x y z | degrees | metres | metres | degrees |

To inspect one area without changing the animation curves, take a normal render first. Use the same shot and local frame for the custom view.

```bash
make garden-steady assets
mkdir -p build renders
printf '%s\n' '2.3929836 1.676 -0.6939218 1.7336356 1.429 -0.6350217 46 0.7065536 0.0022 0' > build/joint.cam
python3 tools/frame.py 7 78 --camera build/joint.cam --threads 4 -w 960 -n 12 -q 0 -o renders/joint.png
```

The custom camera overrides the lens after the shot is evaluated. It keeps the shot's lighting, surface history and surrounding vegetation. The inspection path disables parts of the normal exposure sampling. Evaluate motion with the production camera as well. The lens parser is in [viewfinder.h](../src/viewfinder.h). For a camera grid, supply one row per view and use `--grid COLS ROWS`. Each entry advances the frame index according to `--stride`.

## Reading a transparent surface

The signed blur radius in pixels before limiting is `f r (1 / F − 1 / z)`, with focal length `f` in pixels, pupil radius `r`, focus distance `F` and camera depth `z`. Two droplets of the same physical size can produce very different sensor footprints. A bright point, a soft halo and the dark image of the canopy can all belong to the same drop.

For exposure comparisons, use the same aperture and frame, turn off grain and keep linear values in EXR. The PNG path makes a display image. A negative component of the rain difference is meaningful because the rain can obscure a brighter background.

```bash
python3 tools/frame.py 11 108 --plate still --no-grain -w 960 -n 12 -o renders/still.exr
python3 tools/frame.py 11 108 --plate rain  --no-grain -w 960 -n 12 -o renders/rain.exr
GARDEN_RAIN_METER=1 python3 tools/frame.py 11 108 --no-grain -w 960 -n 12 -o renders/weather.png
```

The meter compares the light immediately before and after airborne rain in the same exposure. It reports the share of pixels exceeding three thresholds in a square-root response and how often rain darkens a pixel. It is a diagnostic for the renderer. It does not measure precipitation in millimetres.

## Cutting on movement

The [cut table](../src/cuts.h) uses half-open intervals. Shot 05 contains internal changes of lens. When generating a viewing copy, [assemble.py](../tools/assemble.py) rebuilds timestamps from the frame indices and forces keyframes at these changes as well as the main cuts. Frame 0 starts at zero. A local frame numbered `j` begins at `(cuts[shot] + j) / 24` seconds.

The [wind response](../src/windcurve.h) propagates pressure across the scene. A stiff tip returns more rapidly than a loaded branch. The two Embree deformation samples are recomputed for a shutter interval by [plantmotion.h](../src/plantmotion.h). A useful motion check is to watch a run of consecutive frames at full speed, then compare the positions of a branch fork, the outermost leaf and its reflection through the reversal of a gust.

[cutboard.py](../tools/cutboard.py) builds an overview from encoded shots. [check_video.py](../tools/check_video.py) measures cadence and successive-frame differences. Its list of large changes includes intentional cuts. Compare the frame indices to the cut table before diagnosing a discontinuity.

