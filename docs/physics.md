# The life of a raindrop

[Project](../README.md) · [Cameras](photography.md) · [Renderer](renderer.md) · [Credits](credits.md)

In this garden one lens sees metres of water, another sees just a few millimetres of it. The renderer keeps positions in metres, times in seconds and camera motion at 24 fps. Local solvers can work in mm and μL. One cubic millimetre of water is one microlitre. Only the animation clocks and camera exposure determine how those events unfold on screen.

## Which equations are doing which work

| Region | Representation | Main source |
| --- | --- | --- |
| Open pond | Gravity and capillary waves, first-order slope superposition | [capillary.h](../src/capillary.h) · [raindisk.h](../src/raindisk.h) |
| Drifting leaf | Screened Laplace solve at the teeth of a bent leaf | [meniscus.h](../src/meniscus.h) |
| Fall from a leaf | Two-phase geometric volume of fluid, detached particles, meridional contours swept to 3D | [annulus.h](../src/annulus.h) · [saltation.h](../src/saltation.h) · [poolskin.h](../src/poolskin.h) |
| Fast rain impact | Displaced mesh of the crater, rolled lip and outgoing wave train, with secondary spray | [skin.h](../src/skin.h) · [impact.h](../src/impact.h) |
| Copper courses | Surface parcels with merging, hysteresis, overflow and wet trails | [sheetflow.h](../src/sheetflow.h) · [residual.h](../src/residual.h) |
| Drip edge | Catchment, pinned Young–Laplace family, one-dimensional capillary column, droplets in flight | [reservoir.h](../src/reservoir.h) · [laplace.h](../src/laplace.h) · [slender.h](../src/slender.h) |
| Shallow puddle | Tilted 3D impact on gravel, thin water sheets, exchange with spray | [filmpool.h](../src/filmpool.h) · [apronskin.h](../src/apronskin.h) |
| Leaf impact | A local APIC solve with a free surface, wall contact and a residual film | [pic.h](../src/pic.h) · [rivulet.h](../src/rivulet.h) · [leafbeam.h](../src/leafbeam.h) |
| Japanese iris | Local APIC, moving contact, bend, torsion and the transfer of momentum to the petal | [petalfall.cpp](../tools/petalfall.cpp) · [iriswater.h](../src/iriswater.h) · [irisbeam.h](../src/irisbeam.h) |
| Optical interfaces | Fresnel and Snell transport with total internal reflection and attenuation | [interface.h](../src/interface.h) · [lensdrop.h](../src/lensdrop.h) · [curveoptics.h](../src/curveoptics.h) |
| Shutter | Time-integrated visibility and spatial filtering by the projected disc, lens and shutter | [exposedrain.h](../src/exposedrain.h) |

### Droplets at the eaves

[Stomakhin, Moffat and Boyle, SIGGRAPH Talks 2019](https://www.wetafx.co.nz/assets/Uploads/PDFs/siggraph2019_drips-v2.pdf) describe how Wētā Digital simulated a local film with a particle-in-cell solver. They impose surface tension through a curvature boundary condition, extend the interface into the solid at a contact angle, and adjust viscosity in the layer next to rough solids. [Pahi, DigiPro 2023](https://alexey.stomakhin.com/research/digipro2023_pahi.pdf), sections 4.4 and 4.5, describes the handoff between bulk water, sub-millimetre details, wet trails and residual beads. [Loki, SIGGRAPH 2022](https://www.wetafx.co.nz/assets/Uploads/PDFs/2022-Loki-A-Unified-Multiphysics-Simulation-Framework-for-Production.pdf) puts this work into a wider multiphysics context.

The garden uses original, shot-specific models and an explicit transfer of volume between scales. The sources linked above describe production systems with a far broader scope. This project is independent of Wētā and includes no studio software, assets or caches.

The copper sheet carries a finite inventory of moving droplets. The scans of roughness and oxide texture influence contact and flow in the same coordinates that are used to shade the roof. Merging accounts for parcel volume and momentum. Wetness makes an old track a more likely path for another parcel. Drops can pool at a seam, spill or leave the edge, and some ejecta return. The roof patch supplies the centre drip through a catchment model with finite storage and a travel delay. This is a one-way coupling. The timing of the take is set by aligning a release to an editorial cue.

The close-up starts with a pinned hydrostatic meniscus. As it becomes unstable, a time-varying one-dimensional approximation of an axisymmetric jet takes over. Following the physical ideas in [Eggers and Dupont, JFM 1994](https://people.maths.bris.ac.uk/~majge/ED94.pdf), inertia, capillary stress, viscosity and gravity act on the falling column. The implementation uses a discrete surface energy and moving sections. It hands off mass and velocity to the falling bead at finite neck width. Breakup below that width is an approximation. A small satellite takes part of the mass. The main bead oscillates at a rate derived from the quadrupole mode of a free drop.

#### Light on the underside

A ray that crosses a hanging drop can leave its far side and hit the board. It can also hit a wood fibre while still inside water. [lensdrop.h](../src/lensdrop.h) and [arris.h](../src/arris.h) distinguish the two. The second route reaches saturated wood without another bright interface between water and air. Use the immersed diffuse approximation described in the section on the iris.

[cedarflux.h](../src/cedarflux.h) sends light in the reverse direction. Once per shutter slice, it builds a distribution of incident radiance over the lower hemisphere of the drip edge. Extra samples cover the narrow opening beneath the branches. All three strata divide by the sum of their sample densities, in steradians. Where a ray reaches the pond, the local ripple normal redirects it toward the garden. Trees, posts and wet surfaces restrict the portion of sky visible from the timber. Several finite studio lights in [waterlights.h](../src/waterlights.h) are art directed. This includes the broken return from the terrace. They are evaluated along light paths from the same positions in the scene.

For each sampled direction, start an orthographic beam on a plane perpendicular to it. The plane supplies the cosine factor. Refract the beam through the actual pendant, split strong reflections and follow total internal reflection. Accumulate arriving energy in the displaced cedar patch. Its axes are fixed to the board, with independent bins reduced in a fixed order. A smooth spatial weight replaces a fraction of the broad probe illumination with this directional estimate. The launch plane has finite extent, small reflection branches are pruned and the diffuse mix is empirical. It is a local approximation to the light transport, useful for reading wood through a moving bead. Set `WATER_DIAGNOSTICS=1` to print the pond path count and receiver statistics. `GARDEN_NO_BEAM=1` skips the focussed-light passes.

### Where the rain lands

For radial wavenumber k and depth h the wave angular frequency is given by

    ω² = (g k + σ k³ / ρ) tanh(k h).

The momentum impulse has a finite Gaussian footprint. A discrete Hankel integral using the derivative of J₀ gives the signed radial slope. Three diameter bands, interpolation in radius and time, viscous damping and a shallow-water correction give a fast response at render time. The [ring-wave measurements](https://pure.tue.nl/ws/files/1414355/Metis133016.pdf) motivate the scales. The comparison in the test suite checks integration and interpolation against a higher-resolution numerical reference.

The faster raindrop by the floating leaf (shot 10) uses a separate geometric approximation in the nonlinear region. It draws on [Wang et al., JFM 2023](https://www.cambridge.org/core/journals/journal-of-fluid-mechanics/article/analysis-of-highspeed-drop-impact-onto-deep-liquid-pool/EA1176C1DB539BBAB00F3EDA2FF151B9) for the ordering of rim motion and crater growth, and equations 3.1 and 3.2 of [Lherm and Deguen, JFM 2023](https://pmc.ncbi.nlm.nih.gov/articles/PMC7614647/) for the opening time and length scales. A closed loop of angular modes drives the rim, the position of ligaments, the launch of small drops and their landing locations. Surface shape and breakup remain partly directed. The model omits aerodynamic entrainment, gas pressure in trapped bubbles and several other phenomena present in the experiments.

The signed projected volume is integrated over all oriented triangles of the local patch. A shallow annulus takes up the residual. This lets the model account for an overhang without counting both faces of a folded lip as upward-facing triangles. Surface flux at the boundary of the patch is approximate. Fine detail returns to the pond's wave representation.

### The green maple and its reflection

In take 00 a 33° lens looks down on a low branch from slightly under seven metres away. Camera motion is small enough to leave the rain and the bending of the tree as the principal movement. The viewpoint advances along the bank by 112 mm over 182 frames. The weather runs at 0.46 times real speed. One exposure subtends 93° on that clock.

#### Wind in the crown

[maplecrown.h](../src/maplecrown.h) grows two opposing branch systems. Tangents along a bent leader guide successive pairs of leaves. A lower limb sags and turns towards the light again at its fine end. Child branches start on the actual polyline used for their parent’s bark. This keeps the attachment points fixed even where a knot displaces the wood from its nominal spline.

[acer.h](../src/acer.h) constructs seven lobes around a shared petiole. Members of a shoot share part of their colour and breadth variation. The terminal pair tends to be narrower. The bending term is strongest towards the end of each midrib. Adjacent lobes meet at a common sinus, and each side terminates in a single triangle at its tip. Differentiating the blade in dimensionless local coordinates keeps the leaf normal stable even when its tips span only a few micrometres between samples.

[crownlight.h](../src/crownlight.h) uses separate roughnesses for the waxy cuticle and a wet film. Both depend on the half vector between the eye and a finite sky opening. The light reaching each leaf depends on how far the ray can travel through neighbouring shoots. Other terms model diffuse fill and the shadow of the main leader. Film coverage is a stationary material field on the blade. Resolved drops have separate geometry and motion.

[leafwind.h](../src/leafwind.h) propagates a rotation from each parent to its children. A gust travels across the crown. Shorter shoots have faster, smaller oscillations. Raindrops add a damped oscillation at contact. The tip of a leaf carries the motion of the whole chain above it. Embree gets the positions at shutter open and close. [skyfan.h](../src/skyfan.h) then traces towards a finite opening in the sky from seven lobes on each leaf. A ray loses different fractions of red, green and blue on crossing another leaf. This light is shared by the tree seen directly and the one in the pond. The mechanical and optical properties of the leaves are artist estimates.

[crownrain.h](../src/crownrain.h) iterates the time at which a falling drop first reaches a moving triangle. It processes arrivals in order, since one strike moves a leaf before the next. The event cuts the airborne path short and suppresses the impact it would have made in the pond. A half ellipsoid spreads on the struck face, with a correction for the volume of its polygonal approximation. Its principal axes turn with the leaf. The wide take keeps this small volume pinned. It does not attempt a drainage simulation across the entire crown.

#### Reconstructing the water image

[swell.h](../src/swell.h) evolves three overlapping bands on 256 × 256 grids. They cover 8.761 m, 2.326 m and 0.7381 m squares. For an angular wavenumber $k$ the model uses

$$
\omega^2 = (9.81 k + 0.0000728 k^3)\tanh(0.84 k).
$$

A directional Phillips spectrum sets the initial amplitudes. The two horizontal components of slope share one complex inverse transform. A sinc factor integrates the oscillation over the physical exposure. The finest slopes fade where the pixel sees a long strip of water. The local circular wave packets from the rain use their own ages and dispersion. See [Jerry Tessendorf, Simulating Ocean Water](https://jtessen.people.clemson.edu/reports/papers_files/coursenotes2004.pdf) for the spectral construction. The finite depth, high-frequency capillary term, crosswind distortion and sheltering are choices for this pond.

A reflected ray can pass between two leaves and reach the other side of the pond. Its neighbours might hit bark less than a metre away. Averaging both depths gives the sky a bright fringe along that branch. [mirrorcone.h](../src/mirrorcone.h) therefore keeps two signals in a freshly traced auxiliary view. One is radiance, sampled at the projection of the reflected hit. The other is the fraction of the cone occupied by nearby branches. It is evaluated close to the bough even when the central ray missed. Five levels filter the two quantities. [rainmirror.h](../src/rainmirror.h) combines the result with an angular model of the opposite trees and gaps in the sky, then evaluates the bright rim of the local ripple. The chosen angular light sources are art direction. The reflecting tree itself is live geometry.

Light crossing into the water follows another path. [shelflight.h](../src/shelflight.h) refracts parallel sun rays through the surface slopes, multiplies the incident energy by projected area and Fresnel transmission, and splats the flux onto four horizontal planes at 127 mm spacing. [pooldepth.h](../src/pooldepth.h) interpolates between those planes at the actual depth of a stone or leaf. [aquatic.h](../src/aquatic.h) places sixteen rooted groups of pondweed on the bed. Their mesh has a separate visibility mask. Beer attenuation varies with the path length inside water. For an optical path $d$ in metres and a positive extinction vector $k$, the transmittance of the directed beam is $T(d)=\exp(-kd)$. The clarity control interpolates between two spectral extinction estimates and changes the angular variance of the scattered lobe. The optical properties of the water are estimates. A finite angular lobe softens the underwater component while leaving reflections and rain rings legible. This last term approximates forward scatter. Multiple scattering in the pond is outside the model.

#### A second view of the tip

In take 16 the backlit branch uses a separate breakup event in [maplefall.h](../src/maplefall.h). Both detached bodies inherit leaf velocity. A 0.493× clock carries the main droplet past a nearer leaf and below the frame. Camera and droplet share a gate which gradually closes from 128° to 49° and returns after release. This keeps the faster body legible without freezing the rest of the move.

Build the maple renderer and run its five checks from the project root. The renderer and the canopy checks use the same floating-point policy so that operation reordering does not change the leaf selected by a grazing drop.

```sh
make garden-steady test-lamina test-canopy test-swell test-shelf test-leafdrop
```

The checks cover leaf boundaries and normal lengths, attachment inside the moving parent bark, bending over the shot, interception and retained volume, spectral evolution, planar mirror projection, symmetry of an occluding edge, optical energy over the four receiving planes, plant depth and clearance between the flying drops and the moving foliage. The flux check compares light landing **inside** the finite receivers before and after filtering. Light leaving the domain is excluded from both totals.

### A maple drip entering the pond

At the end of the leaf the width of the lobe and the bend of its vein constrain the wet footprint. [Leafpin](../src/leafpin.h) approximates the elongated contact by a second angular mode. Its amplitude decreases with arc length along the column. Each elliptical section preserves the area in the underlying solution. The excess coating that wets the leaf is a separate meniscus. [Wang et al., PNAS](https://www.pnas.org/doi/10.1073/pnas.1909924117) explore how apex shape and bending affect drainage. [Finite pupil](../src/finitepupil.h) resolves the tip and its suspended lens by sampling the actual camera aperture. More distant geometry uses a depth-based approximation.

For shot 02 the tip of one of the leaf lobes is about 59 mm above the pond. The column releases a main drop of radius 2.47 mm, with its centre already below the leaf. It reaches roughly 1.02 m/s at the water. Its Weber number based on diameter is about 71. Watch the first few dozen milliseconds in this sequence. The surface first swallows the bead, then opens a cavity. A narrow axial jet can shoot up as the cavity closes. [Liu et al., Physical Review Fluids 2018](https://par.nsf.gov/servlets/purl/10197335) show high-speed views and the influence of wind on this regime.

1. [millrace.h](../src/millrace.h) shares the mass, shape and velocity at release with the renderer and integrator. The first section of flight uses a gravity trajectory and a damped shape oscillation. The two-phase solver takes over 5 ms before the extrapolated centre crossing. The bottom actually touches the pool earlier than that centre crossing.
2. [volumefraction.h](../src/volumefraction.h) reconstructs a line in each mixed cell of a meridional section. Each ring is split in squared radius and height. This makes the volume of a radial flux strip linear in its width. The compression term follows the split-advection idea in [Weymouth and Yue, JCP 2010](https://www.sciencedirect.com/science/article/abs/pii/S0021999109006974). The fluxes carrying liquid across each face also drive the staggered momentum transport. See [Arrufat et al.](https://arxiv.org/abs/1811.12327) and [momentum transport at large density contrast](https://arxiv.org/html/2101.04142v1).
3. The liquid and air share a divergence constraint. [annularpressure.h](../src/annularpressure.h) solves the variable-density pressure equation with a modified incomplete Cholesky preconditioner. [annulus.h](../src/annulus.h) estimates interfacial curvature with local heights where possible, including the curvature in the azimuthal direction. Capillary pressure acts through the same face coefficients as pressure. For the balanced-force principle and height functions see [Popinet, JCP 2009](https://hal.science/hal-01445445/file/tension.pdf).
4. [saltation.h](../src/saltation.h) removes disconnected axial fragments from the field and carries their mass on trajectories with aerodynamic drag. A descending drop returns its volume and momentum to the grid near a supported liquid column. [jetcache.h](../src/jetcache.h) stores the volume fractions and the birth, return and trajectory data. A check on the combined inventory includes the secondary drop that left the stem with the original bead.
5. [liquidcontour.h](../src/liquidcontour.h) traces the exterior and internal cavities, preserving orientation. [poolskin.h](../src/poolskin.h) sweeps these contours to 3D, adds small directed asymmetries and returns the residual volume from filtering and discretisation to a broad annulus. The camera sees the actual intersections, including the backs of thin sheets and the walls of entrained bubbles.

[coalescence.h](../src/coalescence.h) looks for contact between free droplets within each simulation step. At a meeting the two trajectories end and a single particle receives their summed volume, first moment and axial momentum. The relative translational energy lost in the perfectly inelastic merge is dissipated. This is an approximation for a limited range of impacts. It omits the air film and the regimes of bouncing and separation found in [binary collision experiments](https://www.cambridge.org/core/services/aop-cambridge-core/content/view/0F8AA7DEA377EE30B835329CDD30753E/S0022112021007977a.pdf/transitions-of-bouncing-and-coalescence-in-binary-droplet-collisions.pdf). The display-only lateral perturbations vanish at the ends of a track. Run `./verify-pool assets/maple.bin --tracks --timeline` to check the axial separation, time ordering and rendered geometry.

This is an axisymmetric simulation with an open top, a finite pool, damping near the side wall and incompressible air. Angular structure, off-axis spray motion and the transition to open water are approximations. Individual fine droplets and the timing of jet breakup are sensitive to spatial resolution. Integral checks measure numerical consistency. They cannot validate a particular splash against the garden.

Use `make pool-cache` for the normal bake or a coarser calculation to explore the shot.

```sh
make pool verify-pool
./pool build-draft.bin --draft
./verify-pool build-draft.bin --timeline
GARDEN_POOL_CACHE=build-draft.bin python3 tools/frame.py 2 99 --plate plate --exposure 1 -o renders/jet.png
```

### Below the stone crossing

Shot 14 has its own water cache. [drains.h](../src/drains.h) fixes the outlet locations on the chipped underside. [stream.h](../src/stream.h) evaluates the filling meniscus at each point. The column solver supplies a main drop, a thin-thread satellite and a retracting remnant. [channel.h](../src/channel.h) integrates the vertical flight analytically with gravity and quadratic drag. Transfer to the pressure simulation matches the height, speed and lateral position at the first stored moment. In the nominal case the release surface is 424 mm above the channel. The main drop travels for about 275 ms.

The landing reuses the meridional pressure solver, with its own air space, approach speed and mesh spacing. The main drop is the only new input to this water volume. The smaller detached drop flies independently until it generates a small ring wave. [silverspire.h](../src/silverspire.h) maps copies of the solved profile to other drops, with spatial and temporal scale adjusted for radius and impact speed. These approximations preserve continuity at entry. They cannot capture all Reynolds and Weber number changes across the size distribution. The distant ring waves and off-axis motion are approximate.

[waterbounce.h](../src/waterbounce.h) sends light up from the moving water normals to the bridge soffit. The two sources approximate directional sunlight and a wider opening in the canopy. Each bundle contributes a Fresnel-weighted amount to a map in bridge coordinates, with visibility tests along its path. A narrow spatial filter limits sampling noise. The additional fill and overall intensity are artist controls.

```sh
make spill-cache test-spill
python3 tools/frame.py 14 40 --plate plate --exposure 1 -o renders/channel.png
```

[pondair.h](../src/pondair.h) evaluates a layer of drifting spray and the shadow of the trees on the mist. Sunlight entering from above loses energy as it traverses the mist. The camera and the reflected rays integrate single scattering along their own paths. Sampling planes are fixed to the bridge, so the volume stays in place during the dolly. The vertical transport step assumes a directional sun. Multiple scattering and advection by the splashes are omitted. Use `GARDEN_CLEAR_CHANNEL=1` to remove the local volume.

### Beneath the handrail

One incoming drop and its immediate neighbourhood use a local three-dimensional water solve. Shot 03 starts in air, then follows the oblique impact on a layer roughly 2 mm deep. The physical clock in [apron.h](../src/apron.h) advances more slowly near the instant of contact. The camera travels much farther in the garden than the water does.

* [filmpool.h](../src/filmpool.h) seeds the layer and a tilted, slightly oblate drop. It uses the same staggered-grid solver as the leaf, with eight equal-volume markers per full cell. Quadratic transfer includes each particle's affine velocity field. An incompressible projection includes curvature pressure at the free surface. A band near the outer radius damps the low waves. Before contact, [rainmodes.h](../src/rainmodes.h) reconstructs the same finite-depth phases used to initialise the particle displacements and velocities. Four test exposures check the approach to the cache at negative times.
* Close to the resolution limit, a sheet may occupy less than half a cell. A simple density threshold can turn that mass into a necklace of spheres. [sheettensor.h](../src/sheettensor.h) estimates a plane from the weighted covariance of nearby particles. Tangential spread and a small normal eigenvalue identify a sheet. Its projected density extends the pressure support while leaving the particle inventory alone. [Ando, Thürey and Tsuruno](https://ryichando.graphics/sheetflip/download/tvcg.pdf) discuss anisotropy and adaptive sampling.
* [microjet.h](../src/microjet.h) uses a compact neighbour search at a sparse rim. It applies equal and opposite impulses. The short-range terms use two density kernels inspired by [Clavet, Beaudoin and Poulin](https://diglib.eg.org/server/api/core/bitstreams/fbe12062-dca1-427c-ba8a-ec78222cec40/content). The membrane term estimates the area from local surface number density. Its blend with the grid is an artistic control.
* [breakaway.h](../src/breakaway.h) exchanges isolated parcels with a ballistic spray. Merged parcels carry their parents' combined mass and linear momentum. A parcel still in flight feels gravity and Reynolds-dependent drag. Particles landing within the usable grid return to the pressure solve. Water leaving this control volume is reported separately. The camera sees detached, oscillating droplets as refracting surfaces.
* For reconstruction, [crownfit.h](../src/crownfit.h) takes the weighted second moment of particle positions in a small ball. If a covariance matrix has eigenvalues λᵢ, the corresponding ellipsoid radii are proportional to √λᵢ, since each λᵢ is a squared length. A symmetric Jacobi iteration gives the axes. Each local kernel has the signed distance of a unit sphere in those stretched coordinates, scaled to approximate physical distance. Taking the minimum gives a union. The nearest edge and the grid-scale thickness limit affect this approximation. The treatment follows [Pahi, §4.3](https://alexey.stomakhin.com/research/digipro2023_pahi.pdf). Use the producer option `--stencil` to isolate the grid surface or `--compare control.bin` to record both surface representations from the same particle data in one run. After the boundary sponge attenuates the face velocities it also rewrites the floor extensions used for particle interpolation. The normal component changes sign and the tangent components retain their sign.
* [lifted.h](../src/lifted.h) adds an inventory check above an offset horizontal plane. Marker masses on either side of the plane give a local target. A bounded, feathered shift of the reconstructed field recovers liquid in the raised crown before the whole pool is balanced. This second check matters because losing water from the rim can raise a much wider pool by only a few micrometres.
* [shallowcache.h](../src/shallowcache.h) stores bands of fixed-point signed distances, subframe trajectories and volume accounts. [wetmesh.h](../src/wetmesh.h) extracts a shared-vertex triangle mesh and brings the volume back to target while fixing the outer contour at the undisturbed level. [apronoptic.h](../src/apronoptic.h) traces paths among the two sides of the sheet, detached beads, the surrounding puddle and the wet aggregate.

[rainmodes.h](../src/rainmodes.h) models residual capillary waves, using ω² = (gk + σk³/ρ) tanh(kd) at water depth d. Each mode contributes a displacement and velocity to the initial particles. [travelwave.h](../src/travelwave.h) estimates sine and cosine coefficients on an annulus before the outgoing disturbance reaches it. Outside the numerical sponge, the waves acquire curved fronts, decay and fade into the far field. The displaced surface is mean-free. Primary rays and secondary refractions use the same height and derivative lookup. The extension is a visual model for the incident waves. It does not recover the full outgoing flow from the pressure solve.

#### Inspect the physical markers

Use a short bake and two fresh directories to compare particles with the surface they support. The analysis uses NumPy and SciPy. Its optional packages are covered by `requirements-survey.txt`.

```sh
make puddle water-surface
./puddle splash.bin --draft --until 3 --markers markers
./water-surface splash.bin surface --height 0.42
python tools/water_support.py surface markers > support.csv
```

Each pair of binary PLY files lives in the same right-handed frame, with positions in mm and +Y pointing upwards. Local Y = 0 passes through the undisturbed free surface. The number in the filename indexes simulation samples. Times in the headers are in ms, and the sampling interval changes during the impact.

* `raised-0000.ply` contains the liquid markers at least half a grid cell above the still surface. The triplet vx, vy, vz is the velocity in m/s. The ballistic spray has its own entries and identifiers in the playback cache and is excluded from both PLY exports.
* `surface-0000.ply` contains indexed faces and the shading normals of the local film geometry. `--height` omits faces entirely below its argument in mm. Omit the option for the full open boundary. Append a list of indices to choose particular samples.
* [water_support.py](../tools/water_support.py) measures faces with all three corners at least three grid cells above still water, adjustable with `--minimum`. A ball enclosing a triangle’s corners also covers its interior. Centre one such ball on the closest marker to each face centre. The largest ball radius is an upper bound on the greatest distance anywhere on those faces to a nearest marker. Distances at the tested points give a lower bound. Subdivide just the candidates that can enlarge this bracket. The CSV records the interval, its upper end in mm and an area-weighted centroid quantile. A narrow bracket limits uncertainty in that distance. An independent test of the flow would still require measured data. Two threads can be distinct even when their nearest markers are less than one cell apart.

#### Sampling the sheet at camera time

The optional marker pass uses both neighbouring simulation states at each shutter sample. For marker position **x**, speed **v** and sample time t, [advected.h](../src/advected.h) evaluates **x** + (t − tᵢ) **v**. The units work directly because 1 m/s equals 1 mm/ms. Keeping the local covariance from each end of the interval preserves the two different estimates of the sheet orientation. Each set of ellipsoids is evaluated separately, then the two fields are interpolated. This avoids requiring stable point indices through merges and spray transfers. The idea is related to [velocity-based retiming](https://www.sidefx.com/docs/houdini/nodes/sop/retime.html). The local transport is first order, so the interval still needs to be short where the rim accelerates.

A small domain above eight simulation cells uses half-cell spacing. Submerged markers provide support for the lowest part of that domain. The target amount above the cut comes from the marker volumes, with a linear ramp across the cut. The fitted offset fades out near the sides and where the two domains meet. A second volume measurement uses the complete local pool. Vertical staggering keeps the flat surface between grid planes. The shared edge table only retains two adjacent planes. [verify_advection.cpp](../tools/verify_advection.cpp) compares translation of two linked beads with a direct evaluation at the intermediate time. This checks transport of a known solution, with no assumption that the garden shot is ground truth.

#### Optical normals

Four smooth curves on screen can come from the same triangle positions. A different direction at the interface changes which side of a tree or a bright sky opening the camera sees. The close surface uses the following procedure.

1. Compute the oriented sum of incident triangle area vectors. Compare it with the distance-field gradient. On a sufficiently thin shell, the opposite side can contaminate that gradient.
2. Use a local tangent basis at each mesh vertex. Gather neighbouring vertices inside a ball of radius 4.68 reconstruction spacings, capped at 0.56 mm. Weight by triangle area and a compact cubic kernel in squared distance. Reduce support across opposing normals and across offsets inconsistent with a smooth bend. The weights are related to [bilateral mesh filtering](https://dl.acm.org/doi/10.1145/1925059.1925086).
3. Fit an affine function of the two tangent coordinates to the incident normals. Use its intercept, renormalised, for shading. The linear terms account for rotation on a curved patch with uneven sampling. Keep a fallback for sparse or inconsistent support.

[interfacefit.h](../src/interfacefit.h) changes normals only. It preserves the original contact, signed volume, positions, holes and connectivity. A coarse secondary impact uses an adjacent-face filter. For comparison, set `GARDEN_MESH_ADJACENCY=1` for the previous filter on the foreground, or `GARDEN_KEEP_NORMALS=1` for the initial interpolated gradient. `make test-lobes` compares all three algorithms on spheres and concentric thin walls. At each face centroid it measures the angle of the interpolated normal with the exact radial direction, then takes the area-weighted RMS. Displacing the centre across the grid exercises different tessellations. The test covers both unperturbed fields and a deterministic perturbation of up to 0.07 grid spacings.

#### Portable rain crown study

[The viewer](../viewer/crown.js) uses the same indexed surface and liquid markers. It presents a sequence of stored samples at their own simulation times. Drag to orbit, scroll to zoom or select a cut plane to expose the nearby particles. The ruler applies at the orbit centre. The browser needs WebGL 2 and native gzip decompression. The generated HTML embeds all data, shaders, labels and styles and can run with the network disconnected.

For a short study at the larger simulation resolution, use a fresh directory for the markers and another for the meshes. The example stops at 10.06 ms. For the complete foreground simulation omit the time limit. Point both the mesh exporter and the renderer at the original marker directory to enable velocity transport.

```sh
make puddle water-surface test-advection test-lobes
mkdir -p build
./puddle build/drop.bin --grid 218 160 12 .193416667 --until 10.06 --markers build/tracers
export GARDEN_CROWN_MARKERS=build/tracers
set -- 0 8 13 18 25 32 39 43 47 51 57 60 64 67 70 72 75 78 81 85 90
./water-surface build/drop.bin build/surface --height .39 "$@"
python3 tools/crown_view.py build/surface build/tracers build/Water.html "$@" --selected 67
```

The raw PLY uses 32-bit floats. In the viewer, positions are stored at micron increments, speeds at 0.025 m/s increments, and normals as two signed octahedral coordinates. The sectional band extends 0.42 mm either side of the plane. The real-time shader samples two depths along the line of sight and estimates the refracted exit point. The lighting includes studio cards. Deep folds, multiple exits and rays leaving the frame are approximate. Film rendering traces the actual scene in world space.

For the optional light probe, make the garden textures and local caches first. `make crown-light` builds the probe generator. Running `./crown-light build/garden.rgbe` writes a raw 1024 × 512 RGBE environment. Add `--sky build/garden.rgbe` to the packing command. Sampling the environment and embedding it in the HTML increases file size.

On the adjacent post, [raintrack.h](../src/raintrack.h) walks downhill over the actual timber triangles. A route follows hollows in the grain, bends toward earlier routes and can join one. Each exposure evaluates a rounded head, a thinning wake and the beads that remain pinned. Intersecting sections share a single optical surface. A fixed time step of 0.5 ms integrates the leading bead along each path. Gravity, the local texture, contact-line retention and drag influence its speed. When the contact sticks the stream can add to the head, increasing its weight until it slides again. The supply and damping are artistic parameters. Lengths, the initial traces and how guides join are prescribed. This surface model follows the guide-curve idea in [Pahi, §4.5](https://alexey.stomakhin.com/research/digipro2023_pahi.pdf). Set `GARDEN_NO_RIVULETS=1` to compare with separate pinned beads.

A small pinned bead begins as a spherical cap. [pinfilm.h](../src/pinfilm.h) applies the linear response to gravity for a drop on a vertical plane, following [De Coninck et al., Eq. 29](https://arxiv.org/pdf/2001.11233). At fixed coordinates on the wood the normal increment must be divided by the cosine of the local cap angle. A polynomial correction at the rim restores the integrated upward force for finite contact slopes, while preserving the volume of the cap. This boundary approximation leaves higher-order terms of the interior pressure equation unresolved. The initial angle varies with the grain and is an artistic choice. It has not been measured on location.

A bead supplies volume to the earliest stream to reach its footprint. Its radius shrinks with the cube root of remaining volume. Each contribution enters one head and spreads along that guide. There is no global volume solve for this open system. The moving contact line changes the light on its own substrate. [grainlight.h](../src/grainlight.h) refracts beamlets through the film toward the displaced timber, correcting the landing position once for surface relief. At the base of the post, [waterlip.h](../src/waterlip.h) integrates the first integral of the static Young–Laplace equation along each outward normal. The model uses a locally planar wall with corrections at the corners.

The pressure solve is local to the main event. Smaller crowns are time-offset, scaled instances. The low drops from the rail use [silverspire.h](../src/silverspire.h) and sections of the separate pool simulation. Their timings, inclinations and source heights are art directed. The outer waves use an impulse response. Only the central patch and its spray are included in the volume audit.

The approach takes inspiration from the separation of bulk water and spray in [Wētā FX's Pahi paper, sections 4.1 and 4.6](https://alexey.stomakhin.com/research/digipro2023_pahi.pdf). This independent implementation models one liquid, with a locally planar substrate. It omits resolved air flow, mist transport, compressibility and detailed interaction with the grains. Contact placement, fragment thresholds and those parts of the surface beyond the patch are approximations. For the physics of wavelength selection in real crown rims see [Deegan, Brunet and Eggers](https://ar5iv.labs.arxiv.org/html/0806.3050).

Use `make puddle-cache pool-cache` for all the water in this shot. For a shorter experiment, use only the central impact. The timeline audit includes four times before the cache and 185 times from its beginning to its end.

```sh
make puddle verify-puddle
mkdir -p build
./puddle build/impact.bin --draft
./verify-puddle build/impact.bin --timeline
GARDEN_SINGLE_IMPACT=1 GARDEN_PUDDLE_CACHE=build/impact.bin python3 tools/frame.py 3 70 --plate plate --exposure 1 -o renders/crown.png
```

### A fresh drop on a leaf

The roof insert (shot 13) uses a separate three-dimensional solve on the leaf. See [pic.h](../src/pic.h), [wetting.cpp](../tools/wetting.cpp) and [wetmesh.h](../src/wetmesh.h). This region is a few centimetres across. It can afford a different resolution from the pond. The windfall and raindrop event are artistic additions to the reconstructed pavilion.

* A staggered velocity grid receives mass and momentum from particles with quadratic weights. Each particle carries an affine velocity field. A small FLIP correction retains part of the change in grid velocity. The affine update fades towards PIC in extremely sparse sheets.
* The solver reconstructs a signed distance from deposited mass, propagates distance with a narrow upwind Eikonal stencil and filters the result. At the solid, the tangential gradient and the cotangent of the prescribed contact angle set a normal derivative in four ghost layers. This implementation uses a local slope extension with a clamp. It varies with substrate position and the direction of motion. Near-wall viscosity is ten times the bulk value in a single cell. These are modelling choices for a wet leaf.
* Curvature sets an inhomogeneous pressure jump in a ghost fluid projection. A Jacobi-preconditioned conjugate gradient solve enforces incompressibility in the resolved region. The time limit combines advection, an explicit viscosity bound and a capillary time scale. The normal velocity vanishes at the wall.
* The emitter produces a local field cache. Sparse water at the wall is debited from the reconstructed bulk volume and stored as a surface trace. This amount controls the optical response of a wet patch. The renderer interpolates fields, refines the grid, then extracts a triangulated surface with compatible tetrahedral diagonals. Integrating the positive height over its oriented triangles gives volume above the solid, including overhanging regions. A scalar correction of the isovalue limits changes in volume during reconstruction. Open ends continue into the leaf.
* Simulation takes place above a fixed inclined tangent patch. For rendering, the extracted interface is sheared onto the curved leaf. The leaf does not bend in response to impact. An arriving bead is ballistic outside the small simulation domain. The subcell trace affects shading. Thin spray, contact chemistry and air entrainment remain approximations.
* In [leafbeam.h](../src/leafbeam.h) a second pass follows incident rays into water and onto the receiving tissue. The moving geometry, veins and twigs participate in the ray queries. A finite source and a filtered footprint reduce high-frequency noise. The camera then sees that illumination through the water.

The reference bake uses 0.144 mm cells and eight particles per occupied cell at seeding. The initial spheres are clipped at the wall. The cache covers 151 ms of physical time in 433 samples, with the highest frequency at impact. Particle positions can differ slightly across compilers. Regenerate the cache with `make wet-cache` and run `make test-wetting` for both the numerical checks and the surface checks.

For an inexpensive experiment use the following commands.

```sh
make wetting verify-wetting
./wetting build-draft.bin 0.216
./verify-wetting build-draft.bin
GARDEN_WET_CACHE=build-draft.bin python3 tools/frame.py 13 52 --plate plate --exposure 1 -o renders/touch.png
```

The last command also needs the renderer and material maps. `GARDEN_ANALYTIC_LEAF=1` leaves only the small preset beads, which is useful for inspecting the leaf on its own.

### Rain on two iris petals

In shot 05 a bead lands on the left fall, then a heavier bead lands on the front one. A third drop hangs from the flower's lowest fold. The material coordinates of all three contacts stay fixed as the flower sways. Two ideas inform this shot. [Experiments with two high-speed cameras](https://doi.org/10.1088/1748-3190/ab68a8) separate bending and twisting under raindrop impact. [A model of contact angle hysteresis](https://pmc.ncbi.nlm.nih.gov/articles/PMC8717560/) explains why the contact line can stick between its advancing and receding angles.

[petalfall.cpp](../tools/petalfall.cpp) runs two small three-dimensional simulations. Their frames have millimetres, milliseconds and milligrams as units. The wall in each solve is the local tangent to the flower at a selected landing position. The initial cap settles before a second group of particles enters the domain. A contact-line state lives on the solid. Accumulated tangential displacement changes the admissible angle during slow movement. A velocity-dependent term takes over as the film advances more rapidly. The law is a regularised approximation whose parameters can be adjusted in the baker.

1. The particle solver measures vertical momentum and its first angular moment on both sides of a substep. Subtract the impulses from gravity, the accelerating frame and the static load of the original cap to recover the incremental support load.
2. Apply its opposite to two damped oscillators. The first displaces the midrib, the second twists the surface about it. Advance each with the analytic response to a constant force over that short interval. The acceleration of the support feeds back into the next water step.
3. [petaltime.h](../src/petaltime.h) interpolates the displacement and velocity at each shutter sample. After the last simulated instant, the remaining water stays attached in the material frame and the petal rings down under its added weight.
4. [iriswater.h](../src/iriswater.h) rasterises the posed triangles into the tangent frame. A normal shear seats the fluid on the creases. Its Jacobian determinant is one. The surface normals use the inverse transpose. The advancing free drop has a separate shear until its support overlaps the original cap.
5. [irisbeam.h](../src/irisbeam.h) follows paired light paths. One continues directly to the moving petal, the other passes through the drop. Smooth their irradiance fields in surface coordinates. The ratio gives local gain and attenuation. The independent paths from the camera see the same geometry.

At the camera, [epidermis.h](../src/epidermis.h) approximates the return of diffuse light from a wet substrate. As discussed by [Jensen, Legakis and Dorsey](https://cseweb.ucsd.edu/~henrik/papers/rendering_wet_materials/rendering_wet_materials_egwr99.pdf), much of the light leaving a diffuse surface into water is redirected towards the surface by total internal reflection. For an isotropic field let R be the cosine-weighted Fresnel reflectance from inside the water, and let ρ be the local diffuse albedo. The escaping fraction, summed over repeated diffuse bounces, is (1−R)/(1−ρR). Apply it per channel to the return from the submerged petal. Reflection at the visible interface is handled separately by the curved lens. At n = 1.3338 the internal R is about 0.47534. This is an approximation for a thin local film. It neglects lateral diffusion and light carried between different layers of tissue.

The smaller retained beads are anchored to the triangles used for rendering. [petalbeads.h](../src/petalbeads.h) splits a rim at crossings with triangle edges and stores its attachment in barycentric coordinates. The individual shapes follow bending and twist. The supporting film on the lowest fold follows the curved hem. [iriswater.h](../src/iriswater.h) applies a stretch and its reciprocal in perpendicular directions, then a transverse shear. This retains horizontal area below the collar. The thin joining film above that reference plane is excluded from the reported volume of the suspended drop. Sampling at the final pole spreads the last few meridional knots over the same profile so that distinct samples remain distinct at world scale.

[irisgrain.h](../src/irisgrain.h) measures distances across and along the undeformed fall and filters the relief at the lens footprint. The appearance draws on [the pigments of Japanese garden iris](https://link.springer.com/article/10.1023/A:1003152813333) and [angular measurements of petal gloss](https://pollinationecology.org/index.php/jpe/article/download/606/209/2433). The papilla spacing, gloss, tissue transmission and pigment distribution are artistic estimates. [irisfan.h](../src/irisfan.h) places curved leaves near the flower. Their shadow is sampled on the moving petals through a finite angular opening.

The petal chart is in millimetres. Translating a liquid triangle into metre-scale coordinates can round two points onto each other at single precision. [wetmesh.h](../src/wetmesh.h) can bound the magnitude of the signed distance at each lattice node before interpolation. In this shot the floor is 0.032 cell widths. Every tetrahedron meeting a shared edge uses the same value. The volume solve measures the resulting mesh. The test also checks each final triangle in the ray tracer's coordinate system.

Camera changes within take 05 are at local frames 66 and 106, counted from zero. [cuts.h](../src/cuts.h) is the common reference for the animated camera, the encoder and the Blender import. The shot clock stays continuous. Camera transforms change between exposures, so no shutter ray should sample a blend of these lenses.

During the close contact insert, [petaltime.h](../src/petaltime.h) limits the physical opening to 38 µs near the second impact, with smooth transitions to the ordinary shutter outside that interval. At 2.21 m/s a drop travels about 84 µm in that time. The camera, precipitation and water use the same gate. `GARDEN_IRIS_US` changes the opening in microseconds for comparison at a fixed display exposure. Each short interval reconstructs a fresh topology. [wetvelocity.h](../src/wetvelocity.h) estimates the normal component of velocity from two nearby level sets, follows the moving surface to re-evaluate the gradient, and projects the change of a unit normal onto its tangent plane. Embree interpolates the vertex motion inside the interval. Hit normals follow the same ray time. The first-order estimate cannot describe a change of topology within an interval. Set `GARDEN_RIGID_FILM=1` to disable this interpolation on the flower.

The profile pinned below the front fall uses a 0.875 mm footprint. The calculation follows the same equations as the reed below, with its own flux, critical branch and breakup scale. At release, the linear velocity includes the velocity of the moving support. The visual collar above the pin and the other retained microdroplets sit outside that mass budget.

The inertial feedback represents local translation. It omits rotational frame terms. Small changes in the fall's orientation and the individual creases affect the rendered shape. The APIC wall keeps its original slope. The two effective masses, stiffnesses and friction parameters are artistic estimates. Drop motion near the end of each simulation remains sensitive to wall resolution. No measurements of the mechanical properties of these particular flowers are available.

After building the scene assets, the following commands select the moment when the second bead spreads and the final neck just before it separates.

```sh
make petal-cache verify-flower
./verify-flower --dense
python3 tools/frame.py 5 94 --plate plate --exposure 1 -o renders/iris.png
GARDEN_NO_BEAM=1 python3 tools/frame.py 5 94 --plate plate --exposure 1 -o renders/iris-direct.png
python3 tools/frame.py 5 120 --plate plate --exposure 1 -o renders/iris-tip.png
```

To substitute a new bake, set `GARDEN_PETAL_CACHE` to a prefix such as `build/example`. The program appends `0.bin`, `1.bin` and the matching `.modes` suffixes. The film and response files must come from the same run.

### A bead leaves the reed

In shot 19 the tip of a blade bends as the damselfly lifts off. The local surface coordinates determine the size of the footprint and the launch velocity. [reedwater.h](../src/reedwater.h) follows four stages.

1. Solve the meridian of a static pendant by integrating up from an axisymmetric pole to a circular footprint of radius 0.115 mm. Tabulate the stable branch and invert by volume. The feed rate is 3.15 microlitres per second. These values represent the modelled leaf.
2. Near the limit of this branch, a 78-cell column evolves with capillary forces, gravity, mass input, viscosity and conservative remeshing. Once the narrowest section reaches the breakup threshold, the top part retracts towards a spherical cap. Only liquid from cells below the cut is free to move.
3. Integrate the axial momentum and centroid of the released cells. Project the last two outlines onto Legendre modes 2 through 14. For a sphere of radius R in still air the inviscid Rayleigh frequency satisfies ω² = ℓ(ℓ−1)(ℓ+2)σ/(ρR³). The model includes linear viscous damping and a brief residual for the unresolved tip. Integrate each ring frustum to correct the volume and centre of mass.
4. Add the support velocity, then advance with gravity and Schiller–Naumann sphere drag. A continuous time ramp gives several frames to the final neck. It also drives the leaf and the exposure of the moving bead.

The liquid equations here have axial symmetry. Attachment is deformed locally to follow the leaf, which only bends with the authored motion. The small caps on top are static relative to the blade. The last microscopic filament is unresolved. The volume and centroid tests use solver outlines, before polygonisation, deformation at the contact and conversion to world coordinates.

### Fish beneath the free surface

In shot 15, the cross sections of three moving bodies supply the source for a linear gravity–capillary wave problem. The prescribed fish paths are unaffected by the waves. [This note on submerged bodies](https://carmamaths.org/meetings/iwwwfb/accepted/abstract-0070.pdf) provides context for linear free-surface modelling. The implementation here uses an unsteady approximation for an animated distribution of occupied volume.

For each horizontal Fourier vector of magnitude `k`, define `B` as the horizontal Fourier coefficient of the displaced volume weighted by `cosh(k(y+H))/cosh(kH)`. Here `y` increases upward from still water and `H` is 0.56 m. Integrating the linear potential equation against this weight gives

```
dη/dt = k tanh(kH) φ + dB/dt
dφ/dt = −(g + σ k²/ρ) η
```

The first variable is the surface height and the second is the velocity potential there. [koi.h](../src/koi.h) samples nineteen oriented elliptical sections per fish. [wakefield.h](../src/wakefield.h) integrates over each ellipse with a truncated series and advances the forced oscillator with light frequency-dependent damping. A short warm-up limits visible startup transients. The grid spans 4.86 m, has 128 samples per side and fades outside the composition. The model excludes viscous wakes, lift from individual fins and reflections from the banks.

Two inverse transforms recover height, both slopes and the mixed derivative. The resulting bicubic patches give a consistent surface to the camera ray, the floating leaf and the incident bundles illuminating the bed. Higher-frequency rain and wind details modify the shading normal separately. `GARDEN_NO_WAKE=1` restores the simple fin rings for comparison.

### Lighting through water

In the puddle, [puddlebeam.h](../src/puddlebeam.h) starts ray bundles above the splash and traces them through the actual surfaces. A hit on sand, rock or twig contributes to a local map of light density on the bed. Total internal reflection is retained. Weak reflected branches are culled. A single height-integrated receiver map cannot distinguish two rocks stacked at the same plan coordinate. Beyond the patch, the projected lighting reverts to the garden illumination model.

[virtualimage.h](../src/virtualimage.h) splits a second depth of field integral from a pixel. The image of the railing and canopy in still water is in focus at the virtual image distance. The floor visible through that same pixel is much nearer. Fresnel-weighted radiance enters an extra aperture integral that accounts for this difference. Curved areas estimate optical power from changes in the normal. `GARDEN_FLAT_REFLECTIONS=1` disables the extra integral. `GARDEN_NO_BEAM=1` turns off the separate near-field caustic maps for the gravel and leaf.

A ray at an interface splits using the mean of the two polarisation reflectances. The ray on the transmitted path changes medium. At sufficiently oblique incidence inside the liquid, the reflected ray carries all the flux. Geometry provides the other side of a lens and the scene visible through it. Three refractive indices approximate colour separation for large, resolved droplets. Nearby luminous openings are art-directed in scene space and integrated over the angular footprint of a ray. Tree and leaf intersections can block them.

A sun-directed pass refracts small bundles of rays through the pond. [caustics.h](../src/caustics.h) accumulates their flux and first directional moments at eight depths. The fish and their shadows use the same time and deformed body geometry. The body receives the incident field while the bed receives a field attenuated by intersection with the fish. [koioptics.h](../src/koioptics.h) samples that shadowed field at three Gauss points along the viewing ray to estimate single scattering. A separate homogeneous term is integrated analytically. The extinction coefficients of 2.71, 1.56 and 1.489 per metre are chosen for the scene. The two light paths through the water influence both the pigment and the reflection from the scales.

On this angle, a camera-side polariser uses Fresnel power computed separately along two axes. `GARDEN_POLARISER` sets its strength from 0 through 1. The default is 0.72. This exposure-compensated approximation treats the incident light as unpolarised and accounts for the first surface crossing only. Atmospheric effects and the camera process the image after transport. This is a hybrid ray tracer with bounded recursion, probe lighting and approximate scattering.

Indirect light from the static garden is sampled by spatially varying probes with six directional lobes. Depth moments reduce leaking between separated surfaces. The approach draws on [Majercik et al., 2019](https://research.nvidia.com/index.php/publication/2019-05_dynamic-diffuse-global-illumination-ray-traced-irradiance-fields).

### Rain in a moving image

For the large drop in shot 10, [freefall.h](../src/freefall.h) uses a flattened lower surface, a changing axis ratio and an oscillating tilt. The equilibrium shape is informed by [laboratory axis ratios](https://journals.ametsoc.org/view/journals/atsc/56/15/1520-0469_1999_056_2673_lmoarf_2.0.co_2.xml) and [wind-tunnel observations](https://journals.ametsoc.org/view/journals/atsc/66/3/2008jas2777.1.xml). A dynamic pressure ratio scales the deformation at slower speeds. A geometric correction to the discretised meridians and azimuths preserves volume.

[K. Garg and S. K. Nayar, TOG 2006](https://cave.cs.columbia.edu/Statics/publications/pdfs/Garg_TOG06.pdf) describe the optical effects of drop shape, motion and focus. Further reading includes [Halder et al., ICCV 2019](https://openaccess.thecvf.com/content_ICCV_2019/papers/Halder_Physics-Based_Rendering_for_Improving_Robustness_to_Rain_ICCV_2019_paper.pdf) and [Dai et al., CVPR 2025](https://openaccess.thecvf.com/content/CVPR2025/papers/Dai_RainyGS_Efficient_Rain_Synthesis_with_Physically-Based_Gaussian_Splatting_CVPR_2025_paper.pdf). The garden renders short trajectories over the open shutter, uses the projected area to distribute energy and depth-tests samples individually. Very close drops can be traced as actual glass-like meshes filled with water. Fast events use several full scene evaluations over the shutter. For selected airborne beads, [shutterpath.h](../src/shutterpath.h) also sweeps the mesh over each exposure interval. Surface, internal and returning reflected paths share a continuous ray time. Extra time samples are concentrated over the projected motion bounds.

For visual direction, the [2013 interview on the depiction of rain](https://www.animatetimes.com/news/details.php?id=1369999495) and the [2019 account of animation rain effects](https://cgworld.jp/interview/201910-tenkinoko02.html) are useful descriptions of how apparent speed, contrast and the receiving material affect a viewer's sense of rain.

The optional `GARDEN_LENS_ADAPTIVE=1` probes an opposing pair of samples first in eligible out-of-focus regions. The full initial sequence remains a permutation of the original samples. If either sample touches a bead, a separately resolved close foreground or a rain streak, sampling continues. In the close maple view all remaining initial rays are checked for near occluders before accepting a pair. Background details can still be missed between the probes. `FULL=1` disables both early exits.

## Diagnostics

Run `make test`. Each diagnostic operates on a defined quantity. Passing these tests does not establish agreement with a laboratory experiment.

* `make test-flower` traces the reconstructed contact lines back to the original petal triangles with Embree. It checks the moving support, signed volume of the released and retained components, triangle winding, time resolution and the exposure clock.
* `verify-reed` checks the terminal neck at two solver steps, retained and released liquid, velocity, shape translation, the derivative of the shutter clock and the subsequent trajectory.
* `puddle --test` checks the ghost cells around the bed, a tilted sheet, ellipsoid axes on rotated point sets, conservative fragment merges, air drag and particle-volume drift in a small impact. `make test-puddle` checks the reconstructed boundary, normals and inventory including detached liquid.
* `pool --test` checks 144 cases of flight and impact transfer, flux partitioning, the pressure inside a stationary sphere over four cell sizes, volume drift and a falling drop. `make test-pool` also checks the complete simulation and oriented meshes.
* `wetting --test` compares sessile cap shapes, a free fall and the pressure of a spherical drop against the Young–Laplace relation. The separate `make test-wetting` target also verifies edge incidence and enclosed volume across physical time and the shot timeline.
* `verify-wake` checks Fourier phase and slope, free oscillation, the integral over tilted sections, static equilibrium, volume, ray intersection error and deterministic seeking across the 177 frames of the close-up.
* `verify-optics` checks reciprocity, critical-angle behaviour, Brewster incidence, orthogonal analyser settings and the radial integral.
* `verify-water` tests conservative parcel merges, the drainage budget, deterministic seeking, the contact radius and the release of three distinct falling columns.
* `verify-impact` checks the topology of the disk, signed volume, triangle winding and the normal field at a range of physical times.
* `verify-motion` checks the posed koi, consistency across a cut and the volume of a background drip and the changing shapes of a fast airborne bead. It also checks the projected area of a distorted contact and the permutations used to extend shutter sampling at high-contrast edges. The timber checks include the cap volume, the net vertical force along the circular contact, water transferred to guide paths, mesh winding and wall slope.

To separate lighting from finishing, render a neutral PNG with `--plate plate --exposure 1`. It has a simple display roll-off and an sRGB transfer function. Use a scene-linear EXR to compare numerical radiance. Diagnostic images of the slope, reflection, transmission, sun or streak contribution are useful for finding problems. These views are selective diagnostics and are not a full set of additive compositing layers.
