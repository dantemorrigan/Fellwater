# Stillreach art sources

Open [Stillreach.blend](Stillreach.blend) in Blender 5.3. The Strand camera
matches the centre of a 64° vertical field at knight eye height. Positions
in [the survey](../../Tools/stillreach_survey.py) are metres. The scene
uses centimetres, with Unreal +Y mirrored to Blender −Y. Edit the five
meshes in place, retaining their world origins. The Watcher is skinned
to the Armature object. Edit **Watcher | Convergence** at 24 fps, frames
1–577. The first and last poses share a seam. The lifted palms cradle
the disc during seconds 10–16. Chest drift and orbiting stones run in
[StillreachWatcher.cpp](../../Source/Fellwater/StillreachWatcher.cpp).
Run
[the exporter](../../Tools/stillreach_blender.py) from this blend to write
FBX files to `Saved/StillreachImport` for reimport. Keep vertex colours in
linear space. Import SK_Watcher as a skeletal mesh and A_Convergence
as an animation on its skeleton. The skeletal component uses a 180°
yaw correction for the FBX basis. Keep Force Root Lock enabled on
A_Convergence with Root Motion Root Lock set to Ref Pose. The actor
provides the flight path. The red channel of Drift controls
the moving filaments.
The camera, weather, fog banks, shoreline and collision settings live in
[the Unreal level](../../Content/Stillreach/Stillreach.umap).

The first sculpt uses cross sections measured on two supplied images.
[Veins.png](Veins.png) supplies the Watcher's surface study.
[Basalt.png](Basalt.png) supplies the ledge colours on the two spires.
The UVs stay on the rock faces. The sphere is outside those faces.
These are supplied illustrations, with their original marks retained in
the source files. Confirm rights for both illustrations before distribution.
The local [Quixel Medieval Village Megascans Sample](https://www.fab.com/listings/2e11a225-a6ea-4781-a3e1-fe975b461894)
supplies Icelandic Boulder, Hovs Beach Rock, Mossy Stones Pack and the
ground scans. The 1,080 ledge and scree instances retain their own UVs,
normal maps and packed roughness. Four groups of 1,126 stones in total
follow the ford. The two main spire profiles and the valley floor remain
editable in Blender. The materials combine the scan detail with the
project's Poly Haven rock_01 normals and roughness. See [the material graphs](../../Tools/stillreach_materials.py)
and [the ledge survey](../../Tools/stillreach_talus.py).

The 37 crests in `SPURS` are baked into the vertices of SM_Outwash in
Stillreach.blend. They affect the collision surface. The central passage,
ford and survey origins remain clear. [The outcrops](../../Tools/stillreach_outcrops.py)
follow the broken beds on both banks. The separate `HEADLAND` group
extends over the east crest. The editor traces against the exported
ground when seating the 4,292 solid blocks and 4,757 smaller
fragments. Keep the large clusters solid and reserve
`ShoreScree` for the smaller loose fragments.

In `M_Outwash`, the near gravel blends into 17 m and 53 m projections
of StoneyGround and rock_01. The distant ridge uses 174 m and 386 m
projections of the same scans. A 208 m projection across the exposed
faces follows elevation at grazing angles. Distance is measured from the camera
to the surface. Edit the shared coordinates in `silt()` to keep colour
and world-space normals aligned. Local contrast comes from comparing
each scan with a coarser mip of the same patch.

The level uses Sky Atmosphere and a Volumetric Cloud actor. Edit the
Storm shelf actor and M_Squall in Unreal. WindSpeed drives two currents
at different altitudes and StormDensity controls extinction. Five scales
of the engine's signed 3D Perlin noise shape the clouds. The low fog banks
are separate from the continuous layer of exponential height fog.
[Squall.png](Squall.png) is an archived colour study from the previous
sky, generated with built-in ImageGen from Basalt.png. Its prompt follows.

> Create a wide 2.5:1 panoramic sky texture for a 3D game, a clean background plate derived from the attached painted landscape. The task is to restore just the vast expanse of clouds behind everything. EXACT style, value structure, stormy dark slate blue-grey colour, soft fine painted texture and atmospheric perspective of this reference. Fill the entire canvas with clouds. Inpaint away both spires and sphere, all terrain and objects. Extend the sky out on both sides. Frame the input sky (from its top down to the far distant mist at the base of the rocks) in the middle 40 percent of this very wide panorama. Dark storm cloud ceiling in top third, heavy low steel gray billowing storm clouds through middle, a feathery smooth dark left, the only dim light is a narrow horizontal rip in the storm at 74% height from top and 65% from left revealing soft pale ivory and silver light behind a distant low bank of clouds. Fade out to subdued uniform blue grey haze at the bottom edge. No sky blue, no warm tones, no lightning, no sun disc, no stars, no people, no rocks, no towers, no moon, no ground or water, no borders, no lettering. Keep it quiet and oppressive, with the original subtle detail and contrast.
