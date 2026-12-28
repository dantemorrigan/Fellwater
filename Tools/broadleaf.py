"""Import Poly Haven's CC0 Tree Small 02 with editable Nanite foliage materials.

Source: https://polyhaven.com/a/tree_small_02
"""

from pathlib import Path

import unreal as ue


SOURCE = Path(__file__).resolve().parents[1] / "ArtSource" / "TreeSmall02"
DEST = "/Game/Dale/Broadleaf"
assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary


def _import(file, kind, options=None):
    # Interchange can ignore destination_name. Resolve the task's actual result.
    task = ue.AssetImportTask()
    task.filename = str(SOURCE / file)
    task.destination_path = DEST
    task.automated = True
    task.save = False
    if options:
        task.factory = ue.FbxFactory()
        task.options = options
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    for obj in task.get_objects():
        if isinstance(obj, kind):
            return obj
    raise RuntimeError(f"Could not import {file}")


def _texture(suffix):
    name = f"tree_small_02_{suffix}_1k"
    if assets.does_asset_exist(f"{DEST}/{name}"):
        return assets.load_asset(f"{DEST}/{name}")
    mask = suffix == "leaves_alpha"
    tex = _import(name + (".png" if mask else ".jpg"), ue.Texture2D)
    if mask:
        tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("do_scale_mips_for_alpha_coverage", True)
        tex.set_editor_property("alpha_coverage_thresholds", ue.Vector4(0.4, 0, 0, 0))
    elif suffix.endswith("nor_dx"):
        tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    if not assets.save_loaded_asset(tex, False):
        raise RuntimeError(f"Could not save {name}")
    return tex


def _material(part):
    name = "M_Tree_" + part
    if assets.does_asset_exist(f"{DEST}/{name}"):
        return assets.load_asset(f"{DEST}/{name}")
    prefix = {"Branches": "branch_", "Leaves": "leaves_", "Trunk": ""}[part]
    color = _texture(prefix + "diff")
    normal = _texture(prefix + "nor_dx")
    leaves = part == "Leaves"
    if leaves:
        mask = _texture("leaves_alpha")
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(
        name, DEST, ue.Material, ue.MaterialFactoryNew()
    )
    for usage in (ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, ue.MaterialUsage.MATUSAGE_NANITE):
        graph.set_base_material_usage(material, usage, True)
    if leaves:
        material.set_editor_property("two_sided", True)
        material.set_editor_property("blend_mode", ue.BlendMode.BLEND_MASKED)
        material.set_editor_property("opacity_mask_clip_value", 0.4)
        material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)

    def node(kind, x, y, **params):
        expr = graph.create_material_expression(material, kind, x, y)
        for key, value in params.items():
            expr.set_editor_property(key, value)
        return expr

    prop = ue.MaterialProperty
    samplers = ue.MaterialSamplerType
    diffuse = node(ue.MaterialExpressionTextureSample, -570, -350, texture=color)
    details = node(ue.MaterialExpressionTextureSample, -570, 340, texture=normal,
                   sampler_type=samplers.SAMPLERTYPE_NORMAL)
    roughness = node(ue.MaterialExpressionConstant, -280, -40, r=0.61 if leaves else 0.82)
    graph.connect_material_property(diffuse, "", prop.MP_BASE_COLOR)
    graph.connect_material_property(details, "", prop.MP_NORMAL)
    graph.connect_material_property(roughness, "", prop.MP_ROUGHNESS)
    if leaves:
        cutout = node(ue.MaterialExpressionTextureSample, -570, 0, texture=mask,
                      sampler_type=samplers.SAMPLERTYPE_MASKS)
        graph.connect_material_property(cutout, "R", prop.MP_OPACITY_MASK)
        graph.connect_material_property(diffuse, "", prop.MP_SUBSURFACE_COLOR)
    elif part == "Branches":
        # The source uses a second UV set for bark, with a separate texture transform.
        uv = node(ue.MaterialExpressionTextureCoordinate, -1150, 0, coordinate_index=1,
                  u_tiling=3.0, v_tiling=0.6)
        offset = node(ue.MaterialExpressionConstant2Vector, -1150, 175, r=0.0, g=0.4)
        add = node(ue.MaterialExpressionAdd, -875, 0)
        graph.connect_material_expressions(uv, "", add, "A")
        graph.connect_material_expressions(offset, "", add, "B")
        for sample in (diffuse, details):
            graph.connect_material_expressions(add, "", sample, "Coordinates")
    graph.recompile_material(material)
    if not assets.save_loaded_asset(material, False):
        raise RuntimeError(f"Could not save {name}")
    return material


def build():
    """Return the saved tree if available, leaving subsequent hand edits intact."""
    for name in ("tree_small_02_1k", "tree_small_02_LOD0", "tree_small_02"):
        if assets.does_asset_exist(f"{DEST}/{name}"):
            return assets.load_asset(f"{DEST}/{name}")

    parts = ("Branches", "Leaves", "Trunk")
    materials = {part: _material(part) for part in parts}
    options = ue.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = ue.FBXImportType.FBXIT_STATIC_MESH
    options.import_as_skeletal = False
    options.import_mesh = True
    options.import_materials = False
    options.import_textures = False
    options.override_full_name = True
    data = options.static_mesh_import_data
    data.combine_meshes = True
    data.generate_lightmap_u_vs = False
    data.auto_generate_collision = False
    data.normal_import_method = ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    data.build_nanite = True
    tree = _import("tree_small_02_1k.fbx", ue.StaticMesh, options)
    slots = tree.get_editor_property("static_materials")
    if len(slots) != len(parts):
        raise RuntimeError(f"Expected three tree materials, found {len(slots)}")
    for i, slot in enumerate(slots):
        label = str(slot.material_slot_name).lower()
        key = next((p for p in parts if p.lower() in label), parts[i])
        tree.set_material(i, materials[key])
    if not assets.save_loaded_asset(tree, False):
        raise RuntimeError("Could not save the broadleaf mesh")
    ue.log(f"Imported {tree.get_path_name()} with {len(slots)} materials")
    return tree
