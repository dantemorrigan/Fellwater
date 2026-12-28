"""Meadow and tree wind. Run after placing the foliage, before saving Fellwater."""

import json
import math
from pathlib import Path

import unreal as ue


assets = ue.EditorAssetLibrary
graph = ue.MaterialEditingLibrary
FROST = "/Game/Frostscape"
PINES = "/Game/ThirdParty/PN_interactiveSpruceForest/Materials"
WIND = FROST + "/WorldSettings/MPC_GlobalWind"
PINE_WIND = PINES + "/PN_WindParameters"
MEADOW = FROST + "/Materials/MI_"
MW = "/Game/MWLandscapeAutoMaterial/Materials/Plants/MTL_MWAM_PlantsGrass"
TREE = "/Game/Dale/Broadleaf/M_Tree_"
HEADING = math.atan2(0.36, 1.0)
TREE_NODE = "Fellwater | Canopy bend"

# Poly Haven Tree Small 02 is 453 cm high before instance scaling. The trunk,
# branches and leaf cards share one continuous bend field in world space.
CANOPY = """
float height = saturate((ModelPoint.z - 8.0) / 445.0);
float2 wind = float2(cos(Turns * 6.2831853), sin(Turns * 6.2831853));
float2 across = float2(-wind.y, wind.x);
float along = dot(PointWS.xy, wind);
float phase = Seconds * Rate * 5.0;
float gust = sin(along * 0.0036 - phase + height * 0.45);
float eddy = sin(along * 0.0061 + dot(PointWS.xy, across) * 0.0017 - phase * 1.74);
float2 offset = wind * (0.42 + 0.36 * gust + 0.18 * eddy) + across * (0.09 * eddy);
"""
LEAF_FLUTTER = """
float flutter = sin(along * 0.024 + PointWS.z * 0.012 - phase * 5.2);
offset += (across + wind * 0.5) * (0.067 * flutter);
"""
TREE_FADE = """
float3 delta = PointWS - EyeWS;
float fade = 1.0 - smoothstep(7800.0 * 7800.0, 12000.0 * 12000.0, dot(delta, delta));
float bend = height * height * fade * Force * Flex;
return float3(offset, -0.065 * dot(offset, offset)) * bend;
"""


def _load(path):
    obj = assets.load_asset(path)
    if not obj:
        raise RuntimeError("Could not load " + path)
    return obj


def inspect_wind():
    """Read both global wind collections and effective inherited switches on each family."""
    for path in (WIND, PINE_WIND):
        collection = _load(path)
        for kind in ("scalar_parameters", "vector_parameters"):
            for p in collection.get_editor_property(kind):
                ue.log(f"WIND {collection.get_name()} {p.get_editor_property('parameter_name')} "
                       f"{p.get_editor_property('default_value')}")
    pine = PINES + "/MaterialInstances/full/high/spruce_full_01_"
    fir = PINES + "/MaterialInstances/half/high/spruce_half_01_"
    for path in (MEADOW + "Grass_A", MEADOW + "Grass_B", MEADOW + "Bushes_A_Leaves",
                 MEADOW + "Bushes_A_Bark", MW, pine + "leaf", pine + "trunk", pine + "branch",
                 fir + "leaf", fir + "branch", fir + "trunk"):
        mat = _load(path)
        values = {}
        for kind in ("static_switch", "scalar", "vector"):
            names = getattr(graph, f"get_{kind}_parameter_names")(mat)
            owner = "material_instance" if isinstance(mat, ue.MaterialInstance) else "material_default"
            getter = getattr(graph, f"get_{owner}_{kind}_parameter_value")
            for name in names:
                if any(s in str(name).lower() for s in ("wind", "gust", "animat", "sway", "wpo")):
                    values[str(name)] = str(getter(mat, name))
        ue.log(f"WIND {mat.get_name()} {values}")
    ue.log(f"WIND {ue.MaterialProperty.MP_WORLD_POSITION_OFFSET} "
           f"{ue.MaterialExpressionPreSkinnedPosition} {ue.CustomInput} "
           f"{ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS} "
           f"{ue.CustomMaterialOutputType.CMOT_FLOAT3}")


def _save(obj):
    if not assets.save_loaded_asset(obj, False):
        raise RuntimeError("Could not save " + obj.get_path_name())
    ue.log("WIND Updated " + obj.get_name())


def _collection(path, settings):
    # Keep collection parameter IDs intact so materials retain their bindings.
    collection = _load(path)
    params = [p.copy() for p in collection.get_editor_property("scalar_parameters")]
    by_name = {str(p.get_editor_property("parameter_name")): p for p in params}
    missing = settings.keys() - by_name.keys()
    if missing:
        raise RuntimeError(f"Missing wind parameters in {path}: {missing}")
    changed = False
    for name, value in settings.items():
        p = by_name[name]
        if abs(p.get_editor_property("default_value") - value) > 1e-5:
            p.set_editor_property("default_value", value)
            changed = True
    if changed:
        collection.set_editor_property("scalar_parameters", params)
        _save(collection)


def _tune(path, settings):
    """Override only parameters exposed by this instance's existing master."""
    mat = _load(path)
    changed = False
    for name, value in settings.items():
        kind = "static_switch" if isinstance(value, bool) else "scalar"
        names = getattr(graph, f"get_{kind}_parameter_names")(mat)
        if name not in map(str, names):
            raise RuntimeError(f"Missing {kind} {name} in {path}")
        read = getattr(graph, f"get_material_instance_{kind}_parameter_value")
        if abs(read(mat, name) - value) <= 1e-5:
            continue
        write = getattr(graph, f"set_material_instance_{kind}_parameter_value")
        if not write(mat, name, value):
            raise RuntimeError(f"Could not adjust {name} in {path}")
        changed = True
    if changed:
        _save(mat)


def _broadleaf(part):
    material = _load(TREE + part)
    wpo = ue.MaterialProperty.MP_WORLD_POSITION_OFFSET
    code = CANOPY + (LEAF_FLUTTER if part == "Leaves" else "") + TREE_FADE
    existing = graph.get_material_property_input_node(material, wpo)
    if existing and existing.get_editor_property("desc") == "Fellwater | Wind and contact":
        existing = graph.get_inputs_for_material_expression(material,existing)[0]
    if existing:
        if not isinstance(existing, ue.MaterialExpressionCustom) or existing.get_editor_property("description") != TREE_NODE:
            raise RuntimeError(f"Preserving hand-edited WPO on {material.get_name()}")
        if existing.get_editor_property("code") == code:
            return
        existing.set_editor_property("code", code)
    else:
        _add_canopy(material, code)
    limit = material.get_editor_property("max_world_position_offset_displacement")
    material.set_editor_property("max_world_position_offset_displacement", max(limit,10.0))
    graph.recompile_material(material)
    _save(material)


def _add_canopy(material, code):
    def node(kind, x, y, **params):
        expr = graph.create_material_expression(material, kind, x, y)
        for key, value in params.items():
            expr.set_editor_property(key, value)
        return expr

    collection = _load(WIND)

    def channel(name, y):
        return node(ue.MaterialExpressionCollectionParameter, -990, y,
                    collection=collection, parameter_name=name)

    inputs = {
        "PointWS": node(ue.MaterialExpressionWorldPosition, -990, 670,
                        world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS),
        "ModelPoint": node(ue.MaterialExpressionPreSkinnedPosition, -990, 840),
        "EyeWS": node(ue.MaterialExpressionCameraPositionWS, -990, 1000),
        "Seconds": node(ue.MaterialExpressionTime, -990, 1160),
        "Turns": channel("Wind Direction", 1320),
        "Rate": channel("Wind Speed", 1500),
        "Force": channel("Wind Strength", 1680),
        "Flex": node(ue.MaterialExpressionScalarParameter, -990, 1860,
                     parameter_name="Canopy bend (cm per wind unit)", default_value=2.15, group="Breeze")
    }
    pins = []
    for name in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    bend = node(ue.MaterialExpressionCustom, -460, 830, inputs=pins, code=code,
                description=TREE_NODE, output_type=ue.CustomMaterialOutputType.CMOT_FLOAT3)
    for name, source in inputs.items():
        if not graph.connect_material_expressions(source, "", bend, name):
            raise RuntimeError("Could not connect canopy input " + name)
    if not graph.connect_material_property(bend, "", ue.MaterialProperty.MP_WORLD_POSITION_OFFSET):
        raise RuntimeError("Could not connect canopy bend to " + material.get_name())


def configure_distances():
    """Disable vertex animation only, without changing visibility or shadow distances."""
    paths = json.loads(Path(__file__).with_name("plants.json").read_text())
    limits = {"/Game/Dale/Broadleaf/tree_small_02_1k": 14000}
    for group, limit in (("trees", 11000), ("shrubs", 8000), ("meadow", 5500),
                         ("grass", 4800), ("ferns", 4000), ("dry", 4000), ("herbs", 4000)):
        limits.update(dict.fromkeys(paths[group], limit))

    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    count = 0
    for actor in actors.get_all_level_actors():
        for component in actor.get_components_by_class(ue.InstancedStaticMeshComponent):
            mesh = component.get_editor_property("static_mesh")
            if not mesh:
                continue
            limit = limits.get(mesh.get_path_name().split(".")[0])
            if limit is None:
                continue
            if (component.get_editor_property("world_position_offset_disable_distance") != limit
                    or not component.get_editor_property("evaluate_world_position_offset")):
                component.modify()
                component.set_evaluate_world_position_offset(True)
                component.set_world_position_offset_disable_distance(limit)
            count += 1
    ue.log(f"WIND Configured distance limits on {count} foliage groups")
    return count


def apply():
    """Apply the shared breeze and update foliage groups. The caller saves the level."""
    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    if world.get_path_name().split(".")[0] != "/Game/Dale/Fellwater":
        raise RuntimeError("Open the Fellwater level before applying foliage changes")
    # Frostscape angles use revolutions, PN uses degrees.
    _collection(WIND, {"Wind Direction": HEADING / math.tau, "Wind Speed": 0.25,
                       "Wind Strength": 3.45, "Wind Noise": 2.8})
    _collection(PINE_WIND, {"WindDirection": math.degrees(HEADING), "WindStrength": 0.95})
    # Use the master's existing tip motion in addition to its broad Pivot Painter gusts.
    for variant in ("A", "B"):
        _tune(MEADOW + "Grass_" + variant, {"Use Additional Wind Animation": True})
    for variant in ("A", "C"):
        _tune(MEADOW + f"Bushes_{variant}_Leaves", {"Additional Wind Animation Noise Str": 0.32})
    _tune(MW, {"MW_WindSpeed": 0.32})
    for part in ("Trunk", "Branches", "Leaves"):
        _broadleaf(part)
    return configure_distances()
