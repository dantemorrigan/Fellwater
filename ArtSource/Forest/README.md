# Blackwater flock

[Hooded Crow](https://tevy.dev/models/hooded-crow) by tevy,
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
The original [v1 LOD1 glTF](https://tevy.dev/models/hooded-crow/v1/lod1.glb)
contains the rig, textures and idle, flight and peck animations.

The game uses the twelve poses in the flight cycle and samples the colour
atlas at the vertices. All the birds share the same data. The flight paths
through the clearing are in `Source/Fellwater/FellForestFlock.cpp`.

To rebuild the runtime data from the project root with Node.js 26:

```powershell
npm.cmd install --prefix Saved/ForestBake --ignore-scripts --no-package-lock three@0.180.0
node ArtSource/Forest/bake_crow.mjs
```
