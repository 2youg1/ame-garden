"""Create a portable Cycles adaptation from a scene-export stream. Targets the Blender 4.3 interface."""
from pathlib import Path
import argparse
import sys
import time

sys.path.insert(0,str(Path(__file__).resolve().parent))
import bpy
import _cycles
from stream import Scene, ROOT
from geometry import build_geometry, group
import flower_motion
import sky_volume
from materials import SurfaceLibrary
from weather import precipitation
from cinematography import channel, animate, TAKES, cameras, wind_action, sun, sky, pond, atmosphere, return_light

INFO="""青時雨   /   SHINJUKU GYOEN
Upper Pond • 35.684816° N, 139.708098° E

This Cycles edition is an editable interpretation of a procedural 3D film set.
The active camera is animated. Frame 1 is the start of its take. The
timeline marker identifies the exposure used to build transient geometry.
Lens, focus, breeze, airborne particles, water and the key light are animated.
Splashes, fauna, snow cover, shed flowers and dew are held at the chosen
exposure. The standalone C++ renderer generates the motion of those elements.

The film master uses its own ray tracer, water model, atmospheric integrator
and grading. The included Cycles graphs are a relightable approximation.
When other camera tracks are present their timing is local to each shot.
Apertures in the foliage and some macro props are specific to their takes.
Use the matching shot number with scene-export to rebuild that version.

NAVIGATION
Numpad 0 enters the active camera. Press Home to frame the visible set.
Use the outliner to isolate layer 02 for the joinery or layer 09 for the maple.
The modifier on each set of scatter points thins the plants in the viewport.
Set its viewport stride to 1 for all specimens. F12 uses the full population.
The nursery contains the individual editable branches.
Layer 91 holds the laser returns. Enable its monitor icon for comparison.
It is excluded from the render. Set Solid shading to Attribute for point colour.

SURVEY
Local units are metres, east X, north Y, up Z. The origin in EPSG 6677 is
E -11335.31937068, N -34960.8701883, H 28.615 m.
Tokyo Metropolitan Government • Tokyo Digital Twin Project
Tokyo 23 wards point cloud, tile 09LD1761. CC BY 4.0.
https://www.geospatial.jp/ckan/dataset/tokyopc-23ku-2024
https://catalog.data.metro.tokyo.lg.jp/dataset/t000029d0000000024
https://creativecommons.org/licenses/by/4.0/
Cropped and translated, colour quantised for the reference cloud.
Ground interpolation, canopy sampling, shoreline tracing and roof fitting
were followed by reconstruction and hand-directed seasonal changes.
Joinery, vegetation, fish and fine details are artistic reconstructions.
No survey accuracy is implied for these models.

TEXTURE AND GEOMETRY SOURCES
Poly Haven, CC0. Individual authors and links follow.
"""

def handbook(scene, source, library):
    note=bpy.data.texts.new('START HERE   •   garden and survey')
    if 'Iris segments' in scene:
        begin=INFO.index('Splashes, fauna')
        end=INFO.index('The film master',begin)
        note.write(INFO[:begin]+'''The moving iris falls, impacts, beads and hanging column carry the full
take as editable meshes. See IRIS in the text editor for intervals.
Other transient geometry is held at the chosen exposure.

'''+INFO[end:])
    else: note.write(INFO)
    note.write('\n')
    for key,r in library.assets.values():
        note.write(f"{key}    ·    {', '.join(r['authors'])}\n{r['url']}\n")
    sheet=bpy.data.texts.new('CAMERAS   •   local times')
    sheet.write('Frame rate    24 fps\nSensor    36 × 20.25 mm\n\n')
    for number,track in source.tracks.items():
        sheet.write(f'{number:02d}   {TAKES[number]:24}    1 – {len(track):3d}\n')
    scene['Site']='Shinjuku Gyoen National Garden • upper pond, Tokyo'
    scene['Reference']='Tokyo Metropolitan Government / Digital Twin Project, 09LD1761 · CC BY 4.0'
    scene['Data terms']='See START HERE in the text editor'
    scene['Take']=source.shot
    scene['Key exposure']=source.frame+1
    scene['Airborne particles']=sum(int(o.get('Particles',0)) for o in scene.objects)
    scene['Image maps']=len(library.images)
    scene['Base triangles']=sum(len(o.data.polygons) for o in scene.objects if o.type=='MESH')
    scene['Plant instances']=sum(int(o.get('Plants',0)) for o in scene.objects)

def defaults(scene,samples):
    scene.render.engine='CYCLES'
    scene.cycles.device='CPU'
    scene.cycles.samples=samples
    scene.cycles.preview_samples=16
    scene.cycles.use_adaptive_sampling=True
    scene.cycles.adaptive_threshold=.014
    scene.cycles.use_denoising=bool(_cycles.with_openimagedenoise)
    scene.cycles.max_bounces=8
    scene.cycles.diffuse_bounces=3
    scene.cycles.glossy_bounces=3
    scene.cycles.transmission_bounces=7
    scene.cycles.transparent_max_bounces=12
    scene.cycles.volume_bounces=1
    scene.cycles.blur_glossy=.65
    scene.cycles.sample_clamp_indirect=4.8
    scene.cycles.caustics_reflective=False
    scene.cycles.caustics_refractive=False
    scene.render.resolution_x=1920
    scene.render.resolution_y=1080
    scene.render.resolution_percentage=100
    scene.render.fps=24
    scene.render.fps_base=1
    scene.render.image_settings.file_format='PNG'
    scene.render.image_settings.color_mode='RGB'
    scene.render.image_settings.color_depth='16'
    scene.render.filepath='//renders/garden_'
    scene.view_settings.view_transform='AgX'
    scene.view_settings.look='AgX - Medium High Contrast'
    scene.view_settings.exposure=.187
    scene.unit_settings.system='METRIC'
    scene.unit_settings.length_unit='METERS'
    scene.unit_settings.scale_length=1.

def prepare_view(scene):
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            space=area.spaces.active
            space.shading.type='SOLID'
            space.shading.light='STUDIO'
            space.shading.color_type='OBJECT'
            space.shading.show_cavity=True
            space.shading.cavity_type='WORLD'
            space.shading.show_specular_highlight=False
            space.clip_start=.002
            space.clip_end=399.
            space.overlay.show_overlays=False
            space.region_3d.view_perspective='CAMERA'
            space.region_3d.view_camera_zoom=12.
        if area.type=='OUTLINER':
            space=area.spaces.active
            space.show_restrict_column_viewport=True
            space.show_restrict_column_render=True
            space.show_restrict_column_hide=True
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='TEXT_EDITOR':
                area.spaces.active.text=bpy.data.texts.get('START HERE   •   garden and survey')
    bpy.context.view_layer.objects.active=scene.camera
    scene.camera.select_set(True)

def make(args):
    start=time.monotonic()
    bpy.ops.wm.read_factory_settings(use_empty=True)
    source=Scene(args.input)
    track=source.tracks[source.shot]
    f=source.frame
    winter=source.shot in (21,22)
    scene=bpy.context.scene
    scene.name='Gyoen   /   '+TAKES[source.shot]
    defaults(scene,args.samples)
    if args.hip:
        from hip_device import enable
        enable(scene)
    cameras(scene,source)
    wind=wind_action(track)
    if args.clouds:
        sky_volume.install(scene,args.clouds,f+1,args.out)
    else:
        sun(scene,track,winter)
        sky(scene,track,f,winter)
    return_light(scene,source.shot)
    pond(scene,track,source.shot,f)
    scene['Macro optics']=source.shot==5
    atmosphere(scene,track,f,winter)
    precipitation(track,source.shot,channel,animate)
    surfaces=SurfaceLibrary(args.maps,pack=not args.link)
    if args.flower_motion and (source.shot!=5 or args.detail=='joinery'):
        raise ValueError('--flower-motion requires a shot 05 export with the garden bank')
    build_geometry(source,surfaces,wind,args.detail,not args.geometric_normals,skip_flower=bool(args.flower_motion))
    if args.flower_motion:
        flower_motion.install(scene,source,surfaces,args.flower_motion)
    scene.frame_set(f+1)
    handbook(scene,source,surfaces)
    prepare_view(scene)
    print(f"Imported in {time.monotonic()-start:.2f} s. {scene['Base triangles']:,} faces and {scene['Plant instances']:,} instances.",flush=True)
    args.out.parent.mkdir(exist_ok=True,parents=True)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(args.out.resolve()),compress=True,relative_remap=args.link)
    if args.render:
        if args.clouds:
            bpy.ops.wm.open_mainfile(filepath=str(args.out.resolve()))
            scene=bpy.context.scene
        if args.threads:
            scene.render.threads_mode='FIXED'
            scene.render.threads=args.threads
        scene.cycles.samples=args.test_samples
        scene.render.resolution_x=args.width
        scene.render.resolution_y=args.width*9//16
        scene.render.filepath=str(args.render.resolve())
        bpy.ops.render.render(write_still=True)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input',type=Path)
    parser.add_argument('out',type=Path)
    parser.add_argument('--clouds',type=Path,help='Directory containing weather.json and both VDB volumes')
    parser.add_argument('--flower-motion',type=Path,help='Editable shape keys from petal-motion, shot 05 only')
    parser.add_argument('--maps',type=Path,default=ROOT/'assets'/'maps')
    parser.add_argument('--threads',type=int,default=0)
    parser.add_argument('--samples',type=int,default=128)
    parser.add_argument('--hip',action='store_true',help='Use only HIP GPUs for Cycles in this process')
    parser.add_argument('--detail',choices=('joinery','bank','field','full'),default='full')
    parser.add_argument('--geometric-normals',action='store_true')
    parser.add_argument('--link',action='store_true',help='Leave image textures external')
    parser.add_argument('--render',type=Path)
    parser.add_argument('--width',type=int,default=640)
    parser.add_argument('--test-samples',type=int,default=6)
    make(parser.parse_args(sys.argv[sys.argv.index('--')+1:]))

if __name__=='__main__':
    main()
