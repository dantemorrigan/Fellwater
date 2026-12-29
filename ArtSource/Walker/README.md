# Blackwater traveler

## Source and rights

[Guitarist by Grab3D](https://grab3d.com/models/characters/guitarist/) is
distributed under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
Grab3D describes its High Detail collection as starting from AI-generated
Meshy geometry with cleanup in Blender. The original rigged file credits
Meshy auto-rigging and includes the walk and run cycles.

`Guitarist.glb` is the original [rigged GLB](https://grab3d.com/dl/guitarist-rigged/guitarist-rigged.glb).
Its SHA-256 is `da08615c9870bcf786c9d1db357faa2c646e0f3a469a01a01830cefd3a15778f`.
`BaseColor.jpg`, `NormalMap.jpg` and `Surface.jpg` are the embedded 2048²
maps extracted for Unreal. The material uses the green and blue channels
of Surface for roughness and metallic, respectively.

## Editing

Open `Traveler.blend` in Blender 5.3. The edited mesh retains the head
and full skeleton. The guitar was removed, the back closed and the mesh
simplified. The torso and jacket were lengthened by 4.65 cm through the
waist and chest. The upper arms were shortened by 4% and the forearms by
7.3% along their bone axes. The feet and neck retain their original sizes.
The Idle action uses a relaxed pose derived from the walk cycle, with
planted boots, a small weight shift and breathing. Walk and Run use the
source motions on the fitted rig. The lamp on the hip is a reference
from the project's sedan model.

Open `Tools/Walker/export_walker.py` in Blender's Text Editor and run it
with the fitted file active. It writes `Content/Forest/Traveler.bin` with
20 joints, the three actions, UVs, tangent frames, weights and vertex
tints. It omits the head for first-person viewing and darkens the denim.
The first-person geometry has 28,833 triangles in three sections. The
lower sleeves and hands give way to the close-up flashlight and cube
actions. The game draws the belt lamp separately from the active sedan
asset so the lamp in the Blender reference is never exported twice.
