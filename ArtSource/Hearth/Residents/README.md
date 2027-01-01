# Hearth Vale residents

Open `HearthFolk.blend` in Blender 5.3. From left to right the fitted
characters are Bram, Brother Abel and Ellis. The pew and crate in the scene
are fitting references. They stay separate from the exported skeletons.

## Sources and adaptations

These characters use the [Rowan rig, clothes and motion](../../Rowan/README.md).
The source meshes below come from Grab3D's AI-assisted collection, published
under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).

- Bram wears the fitted head and beard from
  [Barbarian](https://grab3d.com/models/characters/barbarian/).
  [Rigged GLB](https://grab3d.com/dl/barbarian-rigged/barbarian-rigged.glb),
  SHA-256 `ffd23ef2912ffab6a24e8430a84d4dd4ff8ed0102c676d6fa18bcf57ecc00c20`.
- Ellis combines the [traveler's head](../../Walker/README.md) with the
  straw hat from [Farmer](https://grab3d.com/models/characters/farmer/).
  [Rigged GLB](https://grab3d.com/dl/farmer-rigged/farmer-rigged.glb),
  SHA-256 `a60c5563acfa385500ac59b4f696414c1ee0c29a13372e7c2b796abbfdcd711b`.
  The EllisFace maps cover the hat. TravelerFace uses the existing traveler
  atlas in Unreal. The hand spacing and grip use the [wooden crate](../Supplies/SOURCES.md)
  at 67% scale.
- Abel uses an adaptation of Rowan's face with the same eye pivots and
  facial keys. The hood, gathered cassock, cord and cross were fitted in
  Blender. The seated action matches the 45 cm pew in Vespers Chapel.
- Both sentries use the project's existing knight harness and helmet.
  Their watch positions follow the tower transform. The oak gallery,
  rails and lamp are built in `HearthWatch.cpp`.

## Rebuilding

1. Save the source at 24 fps. Keep the 28 bone names and the bind axes.
   Edit Vigil on Abel, Cradle and Portage on Ellis. The latter two use
   the same two-handed grip. The game advances Portage once per 1.31 m.
   The crate is positioned from both hand bones at runtime.
2. From the project root, run
   `blender -b ArtSource/Hearth/Residents/HearthFolk.blend --python-exit-code 1 --python Tools/export_residents.py`.
   Use a disposable batch session because the exporter temporarily reduces
   the meshes. It writes two FBXs per resident and `Content/Forest/HearthFolk.bin`.
   Preserve both LODs and the matching motion file together.
3. After importing Rowan, run the UE editor with the project and
   `-ExecutePythonScript=<project>/Tools/import_residents.py -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False`.
   Use `-RefitResidents` to replace existing meshes after a fitting change.
   The importer checks names against Rowan.bin and creates the additional
   material graphs under `/Game/Dale/Residents`. Reimport edited source
   textures in the Content Browser.
4. Open Hearth Vale in Free Exploration. For the Development camera and
   traversal check, use `/Game/Hearth/Hearth -game -HearthResidentsReview -ExitAfterReview -windowed -ResX=1600 -ResY=900`.
   The comparison toggles the actors at a fixed crossroads camera in one
   session. It includes the guards, gallery and local lights. Captures go
   to `Saved/Screenshots/HearthResidents`. Search the log for
   `ResidentsReview` to find frame times, sole samples and aisle traversal.
