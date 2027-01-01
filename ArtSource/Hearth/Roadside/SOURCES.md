# Lost convoy and woodland remains

The skeleton meshes come from **Skeleton – Realistic** by Paul Kotelevets,
in Blender Studio's [Human Base Meshes v1.4.1](https://download.blender.org/demo/asset-bundles/human-base-meshes/human-base-meshes-bundle-v1.4.1.zip).
The bundle's embedded text dedicates all included assets to the public
domain under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
The separate **Skull – Realistic** scan credits Paul Kotelevets and
Tonatiuh de San Julián. Its base topology is also used in the skeleton.

The four source meshes appended from the skeleton are
`GEO-skeletion.skull`, `GEO-skeletion.ripcage`,
`GEO-skeletion.leg_femur` and `GEO-skeletion.arm_humerus`.
The original library uses those spellings. The Fellwater meshes use
centimetres, individual pivots, new UVs, cavity shading and soil staining.
One side of the rib cage remains exposed. The Unreal placements orient
each piece independently on the hillside.

The carts, broken wheel, strapped chest and staved cask are original
Fellwater props assembled with the project's Blender timber and masonry
tools. They reuse the oak, iron, edge and soot finishes from Moonfall.
The bone fragments use the weathered ash finish.

## Editing

Open `Roadside.blend` in Blender 5.3. The nine collections share their
export origins. Show one at a time in the Outliner. Run
`roadside_blender.py` in this file to export all collections. The
editable meshes are local to the file. The source archive is only
needed to rebuild the initial layout from an empty Blender scene.
For that operation extract `human_base_meshes_bundle.blend` as
`Human.blend` next to the script in a separate working copy.

The original ZIP has SHA-256
`811f43accbb31a88266d932f8f5563b2d13586fca0ba2693aad1f5fe582b3515`.

With Hearth open, `Tools/hearth_roadside.py` provides `fit()` to import
missing meshes and place the three wrecks and six woodland finds. Reimport
edited FBX files in Unreal before calling it again. Inspect the result
under **High road / Lost convoy** and save the level separately.
