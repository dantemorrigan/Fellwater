# Hearth Vale supplies

Both models and their textures are by James Ray Cock, distributed by
[Poly Haven under CC0](https://polyhaven.com/license).

| Asset | Original source | Objects used |
| --- | --- | --- |
| [Wooden Barrels 01](https://polyhaven.com/a/wooden_barrels_01) | [1K FBX](https://dl.polyhaven.org/file/ph-assets/Models/fbx/1k/wooden_barrels_01/wooden_barrels_01_1k.fbx) | barrel01, barrel02 and piece01 |
| [Wooden Crate 01](https://polyhaven.com/a/wooden_crate_01) | [1K FBX](https://dl.polyhaven.org/file/ph-assets/Models/fbx/1k/wooden_crate_01/wooden_crate_01_1k.fbx) | Crate, lid and latch |

Use the original file names for the 1K JPEGs. The [barrel files](https://api.polyhaven.com/files/wooden_barrels_01)
and [crate files](https://api.polyhaven.com/files/wooden_crate_01) list the diffuse,
DirectX normal and packed ambient occlusion, roughness and metallic maps.
The original UV sets and scale are retained. Blender flips the normal's
green channel for preview. Unreal reads the DirectX maps unchanged.

## Editing and export

Open `Supplies.blend` in Blender 5.3 and edit the four named collections.
Keep the ground pivot at each collection offset. Run `supplies.py` in the
open file to export one FBX per collection. The exporter moves each group
to the shared origin during export and restores the viewport arrangement.
The original downloaded FBX files are needed only to recreate the initial
scene. To recreate it in a separate directory, place them together with
the script and the JPEGs, then run the script in an empty Blender document.

With Hearth open, use `hearth_supplies.fit()` from
[the Unreal import script](../../../Tools/hearth_supplies.py) and save the level.
The importer preserves existing mesh assets. Reimport any edited FBX in
its Static Mesh editor. The placement pass replaces only the tagged
actors under **Crofts / Supplies**.
