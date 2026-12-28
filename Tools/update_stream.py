"""Add the wading response to an existing stream without rebuilding the graph."""

import unreal as ue
import water


def apply():
    material = ue.EditorAssetLibrary.load_asset(water.MATERIAL)
    if not material:
        raise RuntimeError(f"Missing stream material {water.MATERIAL}")
    if not water.add_footfalls(material):
        ue.log("Stream ripples already installed")
        return
    ue.MaterialEditingLibrary.recompile_material(material)
    if not ue.EditorAssetLibrary.save_loaded_asset(material, False):
        raise RuntimeError(f"Could not save {water.MATERIAL}")
    ue.log("Stream ripples installed on M_Stream")


if __name__ == "__main__":
    apply()
