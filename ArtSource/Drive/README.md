# Autumn 6

Open `Saloon.blend` in Blender 5.3. The scene uses centimetres with +X
forward and +Z up. The driver's camera looks through the windscreen at
frame 0. Select the **Saloon presentation** or **Back view** camera for an
exterior inspection. Glass is wireframe in the modelling viewport to keep
the seats and body pillars visible. Unreal shades the glass and renders
the three mirror faces separately. The rear assembly includes a stepped
bumper with overriders, separate reverse, turn and stop lenses, the
illuminated plate, deck handle, lock and exhaust outlet.

Use the **Upholstery detail** camera for the front passenger seat.
Both front seats have separate contoured wraps, sprung backs, paired
headrest supports, fluted inserts, tucked seams and belt receivers.
The steering rim has crossed stitching. The centre console includes
the gear pattern, a leather gaiter, an ashtray and a lined tray.
The model uses local material nodes for inspection. The final lacquer,
weathering and perforation pattern are shaded in Unreal.

## Sources

The front and rear seat shells and four tyre carcasses were refitted from
[Classic Saloon by 3DAssets.dev](https://3dassets.dev/assets/car-park-and-road-vehicle-fleet-classic-saloon-b5f8c353),
an AI-assisted model dedicated to the public domain under
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
The [source GLB](https://cdn.3dassets.dev/assets/32499/v1/model.glb)
has SHA-256 `1FC53F2BA300DCC17A3B6E1514AFAAAB2AA0FB3B695FEA0D780864B9FBF52FBB`.
The editable scene includes the adapted parts. See the [driver and
flashlight credits](Hands/SOURCES.md) for the two CC BY 4.0 models.
The earlier front shell stays hidden and unparented as a fitting
reference. Its replacement uses the rear bench's editable ring layout.

The [interior photograph by Pietro De Grandi](https://commons.wikimedia.org/wiki/File:Leather_car_interior_(Unsplash).jpg)
was published under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)
before the Unsplash licence change. `Finish/SeatDetail.png` is a 460 × 360
crop at (4070, 1570) in the 5204 × 3469 original. The aligned relief
strip comes from the rows of punch marks on the seat. The original JPEG
has SHA-256 `95AC5E5C56B82DDB2F017A8CCD3ED85BB0CC01CCED08A1D6B93C2677E75E22AA`.

The following 2K maps in `Finish/` use [Poly Haven's CC0 licence](https://polyhaven.com/license).

- [Brown Leather](https://polyhaven.com/a/brown_leather) by Rob Tuytel
  supplies the hide colour, roughness and DirectX normal map.
- [American Walnut Veneer](https://polyhaven.com/a/american_walnut_veneer)
  by Jenelle van Heerden supplies the fascia and console grain.
- [Rusty Metal 02](https://polyhaven.com/a/rusty_metal_02) by Rob Tuytel
  supplies the roughness variation under the enamel.

The body panels, lighting housings, wheels around the retained tyres,
cabin controls and original blocking poses were modelled and keyed for
this sequence with the Blender Python API. The cream and orange bodywork
follows the supplied reference. The embossed plates use Blender's built-in
typeface. No manufacturer branding is required.

## Verge props

`Litter/Litter.blend` contains the crushed drink can and the folded copy
of *The Valley Post*. Both are original meshes with an sRGB colour layer
named `Color`. The accompanying `Can.fbx` and `Newspaper.fbx` have bottom
pivots and centimetre units. Replace vertex colours on import, keep scale
at 1 and use a two-sided material for the paper. When re-exporting, return
the selected prop to the origin first. The Blender scene spaces the two
props apart for inspection.

The [stag source notes](Deer/SOURCES.md) document the CC0 rigged model
from Grab3D, its creation process, texture maps and source hash.
`Deer/Deer.blend` retains the 48-bone rig and the packed maps. The
recumbent pose, torn shoulder shape key and wound colours were authored
in Blender for this shot. Show the armature in the Outliner to adjust the
pose. `Deer/Deer.fbx` is the static, evaluated mesh with the coat and
wounds baked into the `Color` layer. Import at scale 1 with vertex colour
replacement and use a material that reads the vertex colour directly.

`Deer/Coat.fbx` adds 22,166 curved locks on the neck, back, flanks and
underside. Give it the exact same transform as the stag and use a two-sided
material. The Blender mesh follows the original armature. UV0 U encodes
strand length in centimetres divided by 9, with a small width for tangent
generation. V runs from 0 at the root to 1 at the tip in Blender. Unreal
flips V on FBX import. Weight the wind displacement by the square of
`1 - V` in Unreal so the roots remain attached. Keep the custom normals
and replace vertex colours on import.

## Animation and export

The 30 fps take lasts 7.8 seconds. Play it to inspect the ignition,
latch, door swing, exit and final pull. The named empties have editable
actions. Keep shoulder and elbow targets with the animated palms. During
the drive, Unreal rotates the wheel and hands together around the steering
column, moves each tyre on its own axle and drives the speedometer.

The `Flashlight` and `Reach` tracks are relative to the player's eyes.
Their geometry and `BeltLight` are hidden for work on the car. Show their
mesh children separately in the Outliner when fitting the on-foot actions.
The light draws over frames 0–42, recoils at frame 49 and settles by
frame 66. The receiving hand meets the centre of the cube at frame 21.

In the driver view, the steering axis passes through (24, −36, 86) cm
in Unreal space and points along (0.91, 0, −0.41). The key turns at 1.2 s.
The current game fades after the key release and cuts to the final
standing pose. The following door action is kept in the scene for later
polish. The left hand follows the lever from frames 69 to 103. The lock clicks
at 2.5 s, the hinge moves from frame 79 and the door reaches its stop at
3.9 s. After stepping out, the driver takes hold of the rear window
channel with the right hand. The door closes at 7.03 s. The exit camera
finishes at (−30, −174, 165) cm relative to the car at yaw −174°, looking
past the boot toward the trail.

For cabin edits, save the scene, then run `Tools/drive_art_export.py` in
the Blender Text Editor. It writes the **base** `Content/Drive/Sedan.bin`.
Always finish with the driver export below. Each tagged empty owns its
directly parented geometry and a rigid transform track. The export
converts Blender +Y to Unreal −Y. UV0 carries roughness and metallic except
on mirrors, where it carries reflection coordinates, and on the eight
seat inserts. On those inserts the `Seat emboss` layer travels in the
same two floats with alpha 254. The loader moves the strip to UV3 with
negative V and restores the vinyl finish in UV0. The optional point
colour layer `Patina` overrides material swatches for wear and skin tone.

### Driver export

Open `Hands/Driver.blend` in Blender 5.3. The left and right FBX rigs
drive the gloves at the wheel. The key bow, ring and blade share the
ignition axis. Frames 29–39 hold the pinch in key space. The two
wrist-relative poses for the walking rig are at 245 and 255, beyond the
shot range. The flashlight fingers use frames 0–8. The left hand uses
`L_Cube • transfer` at frames 0–21. Edit the wrist on `Reach`. The
10 cm guide stays in place until contact at frame 21, then its Copy
Transforms constraint follows the grip. The guide is excluded from export.
The hand lifts clear at frame 26, turns at 35 and balances the cube at 44.
The last keys through 73 face the star towards the camera. Unreal aligns
frame 21 with the Hollow's actual palm and plays the approach and lift
at different speeds. Keep that contact frame in sync with
`FFellForestHollow::ContactTime`.

Run `Tools/export_driver_hands.py` from the Text Editor. It replaces only
the driver, key, associated sight line and hand prop tracks in the base
shot and writes `Content/Drive/Hands/Fingers.bin`. Keep both files together.
The meshes and animation samples share the evaluated UV seam order.
The 30 fps export includes one subdivision level and grip constraints.
The packaged game uses the maps in `Content/Drive/Hands` directly.

## Surface finish

For the current trim, run `node ArtSource/Drive/Finish/prepare.cjs` with
sharp installed. The script rotates and levels the photographic strip,
upscales it to 256 × 512, then packs the 2K hide luminance, hide roughness
and metal roughness into the RGB channels of the 4096 × 4096
`T_CoachFinish` mask. The MKS 2021 filter uses a wrapped border.
Run `Tools/playtest_sedan.py` in the Unreal editor to import missing assets
into `/Game/Dale/Coachwork` and rebuild `M_Saloon`. Existing textures are
preserved. Use the editor's **Reimport** after changing the source maps.
The prepared PNGs in `Saved/Work` can be regenerated at any time.
Only lamps and instruments receive emissive light. Reflections on the
trim follow the scene.

Run `node ArtSource/Drive/finish.cjs` with sharp installed to upscale
the existing project masks. The script extends the wrap at the tile
edges before resizing and sharpening. The 4096 x 4096 linear mask
`T_SaloonWear` packs the scratch map in red, steel variation in green
and leather grain in blue. The original 2048, 2048 and 1024 px sources
under `ArtSource/Knight/Surfaces` stay unchanged. Upscaling improves
sampling and preserves the original pattern. It does not recover unseen
detail. Unreal streams the packed texture and uses a separate scanned
leather normal map. UV1 follows the car's rest pose. UV2 varies road spray with
height above the sill and distance from the wheel openings.

To rebuild the road, run `Tools/forest_road.py` from Python, then open
GreenForest and use the Unreal editor script `Tools/green_forest.py`
with `-JoinApproach`. The script imports missing survey meshes and
the mask from `Saved/Work`. It reuses existing assets on later runs.
Back up edited packages before replacing them.

## Verge animation

The coat samples the direction, speed and strength of the existing global
breeze. It culls at 41 m. Keep the base mesh still.

The three roadside panels use original drawings in `Signs/`. The
[placement script](../../Tools/road_signs.py) positions them relative to
the approach tangent. Use the [map script](../../Tools/green_forest.py)
for the remaining verge details.
