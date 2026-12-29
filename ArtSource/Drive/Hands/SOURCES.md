# Modern traveller’s hands and flashlight

## First Person arms

[First Person arms](https://sketchfab.com/3d-models/first-person-arms-e3c42c05b22944e5839deb8e003f0987)
by [DJMaesen](https://sketchfab.com/bumstrum) is licensed under
[Creative Commons Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).

The original `first-person-arms.zip` contains `source/fpsarms.fbx` and
four 2048 px maps. Its SHA-256 is
`b27681a14df5e3b4628029c5a4b128e669cc2159022619008a6ffc1fa7680f8e`.

Fellwater converts the rig for the modern traveller and trims the arm
geometry covered by the jacket. The project adds poses and animation for
steering, turning and releasing the ignition key, resting and walking
with free hands, holding the flashlight and receiving the cube.
The material uses a DirectX normal map and packed surface channels.
The 4K set uses Real-ESRGAN for the colour pass, blended with the original
colour map. The normal vectors are renormalised after resampling and the
surface channels are processed in linear space.

## Flashlight

[Flashlight](https://sketchfab.com/3d-models/flashlight-5fa9a65e7b0141ee877ed18f4f42d953)
by [MAR.COS.](https://sketchfab.com/mar.cos.) is licensed under
[Creative Commons Attribution 4.0 International](https://creativecommons.org/licenses/by/4.0/).

The original `flashlight.zip` contains `source/Flashlight.blend` and the
texture maps. Its SHA-256 is
`815ef56639829544eb0cdf8b5b428895a1335fb02521a133426256d2c3e9704c`.

Fellwater adapts the model and materials for the belt and hand grips.
The light and flashlight positions follow the previous fitted animation.
The source normal map already uses DirectX conventions. Two ZIP entries
share the name `T_Flashlight_V01_Metalness-T_Flashlight_V01_Roughness@channe.png`.
Read them in archive order to preserve both maps. The first entry
(741,212 bytes) becomes `Channels1.png` and the second (2,007,604 bytes)
becomes `Channels2.png`.
