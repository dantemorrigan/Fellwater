"""Enable the shader variants used by the Hearth wall, tower and upper floors."""
import unreal as u


def prepare():
    graph = u.MaterialEditingLibrary
    instanced = u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
    nanite = u.MaterialUsage.MATUSAGE_NANITE
    uses = (
        ('/Game/Moonfall/Chapel/M_Chapel', ('Dressed', 'Fellstone', 'Greenstone', 'Lime', 'Shale'), instanced),
        ('/Game/Dale/Knight/M_', ('Iron', 'Brass'), nanite),
        ('/Game/Hearth/M_', ('Wick',), nanite),
    )
    for prefix, finishes, usage in uses:
        for finish in finishes:
            path = prefix + finish
            mat = u.load_asset(path)
            if not isinstance(mat, u.Material):
                raise RuntimeError('Missing Hearth finish ' + path)
            if not graph.has_material_usage(mat, usage):
                mat.modify()
                graph.set_base_material_usage(mat, usage, True)
            # Opening Hearth in the editor can enable a flag in memory only.
            if not graph.has_material_usage(mat, usage) or not u.EditorAssetLibrary.save_loaded_asset(mat, False):
                raise RuntimeError('Could not prepare ' + path)
            u.log('Hearth finish ready ' + path)


if __name__ == '__main__':
    prepare()
