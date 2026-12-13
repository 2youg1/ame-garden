# Renderer

[Project](../README.md) · [Photography](photography.md) · [Simulation](physics.md) · [Survey](../DATA.md)

## Geometry and lighting

[main.cpp](../src/main.cpp) configures one take, builds the world, commits an Embree scene and bakes view-independent light transport. It then renders the requested frames in order. The [scene builder](../src/sequence.h) selects a level of geometric detail for the take. The static ground, deforming meshes and repeated plant assemblies share a metric coordinate system. Instances reuse prototype geometry. An instanced triangle count is different from the memory occupied by unique triangles.

The roof location and scale are tied to the survey. [azumaya.h](../src/azumaya.h) records the layout used by the shelter studies. [pavilion.h](../src/pavilion.h) builds the posts, joints, seat, tiles and roof. Some close-up solvers retain their original contact geometry so that cached water and its support stay in registration. Use a shot's own scene when evaluating a detail from the film.

Shelter close-ups use an evolving atmospheric field, hemispherical visibility probes and additional transport on the leaves, timber and paving. Wide shots use cheaper directional probes and prefiltered distant vegetation. These are targeted approximations to light transport. The renderer uses Embree for traversal, with separate estimators for direct light, indirect light, transmission, scattering and reflections.

## Material response

* Wood has a cutting direction. The orientation and board identity select a part of the cedar field. The seat study adds a high-frequency band derived from a separate scan. The same pore can change colour as it absorbs moisture and still leave most of the surface rough.
* The film and individual droplets have distinct coverage. Dry dielectrics still return light at the air interface. Their directional response depends on angle, index of refraction, surface slopes and masking. The water on top adds its own Fresnel term and can carry an image of the canopy.
* A paving tile turns through a rounded edge. [cutface.h](../src/cutface.h) rotates the scan footprint around the edge and resolves the broad roughness of the cut face. The groove and wear masks remain in the footprint of the actual module.
* [bankbloom.h](../src/bankbloom.h) attaches the flower to a branch and distributes the load over compliant petals. [flowerbounce.h](../src/flowerbounce.h) approximates the return of light within the flower. The shell is divided into patches, which preserves light in the throat without an emissive centre.

## Data flow

| Input | Builder | Consumer |
| --- | --- | --- |
| Terrain, canopy, shore | [Reconstruction](../tools/reconstruct.py) | [Site lookup](../src/data.h) |
| CC0 maps and manifest | [Texture packer](../tools/prepare_assets.py) | Colour, normal, roughness and occlusion lookups |
| Registered timber scans | [Sawn stock](../tools/cut_lumber.py), [relief](../tools/cut_relief.py) | [Cedar](../src/sugistock.h), [seat detail](../src/flitch.h) |
| Per-take water and petal caches | [Make targets](../Makefile) | Local geometry and interaction solvers |
| Live scene | [Blender export](../blender/export.cpp) | [Blender reader](../blender/stream.py), [survey viewer](../tools/survey_view.py) |

The lightweight survey build requires the small, tracked data files only. `assets/maps/` is a local download cache. The packer checks each file before use. Keep the map files for Blender or for an offline rebuild with `python3 tools/prepare_assets.py --offline`.

## Rendering and validation

The command-line engine writes raw pixel samples to standard output and diagnostics to standard error. Use the wrappers to choose the colour transfer function and container. For example, with the base textures and the steady renderer available:

```bash
python3 tools/render_shots.py 17 --threads 4 -w 960 -n 10 -q 0 -o renders/shots
python3 tools/assemble.py renders/shots renders/bank.mp4 --first 17 --last 17
python3 tools/check_video.py renders/bank.mp4
```

[render_shots.py](../tools/render_shots.py) includes the renderer digest, settings, timeline and relevant caches in the block key. A restart may reuse verified blocks. A change in the key requires a matching new capture. Keep different cuts in separate output directories. The 10-bit 4:4:4 intermediates preserve small features before final chroma subsampling.

[verify_delivery.py](../tools/verify_delivery.py) exercises a synthetic pair of streams and compares decoded values. [check_audio.py](../tools/check_audio.py) compares the requested audio stream with the corresponding source interval and estimates latency. Do not infer visual quality from a hash or an encoding score. Inspect full frames and motion across cuts.

The local wrappers target a Linux shell. [windows_render.py](../tools/worker/windows_render.py) is a reference for packaging an offline Windows x64 worker with a pinned binary, precomputed scene manifests and a separate encoder. It assumes the files supplied by the packager and is not a one-command installation. No account, workflow or remote renderer is required for the Linux examples.

