"""Author the beck's Single Layer Water graph. UV0 is in metres, +U downstream."""

import unreal as ue


WATER_NORMAL = "/Engine/Functions/Engine_MaterialFunctions02/ExampleContent/Textures/water_n"
MATERIAL = "/Game/Dale/M_Stream"
WAKE_NODE = "Fellwater | Footfall ripples"

# Six overlapping impulses, in centimetres and game seconds. The water mesh
# runs along +U, but the spacing of the rings must stay circular at bends.
WAKE_CODE = """
float4 hits[6] = {Wake0, Wake1, Wake2, Wake3, Wake4, Wake5};
float2 slope = 0.0;
float whitewater = 0.0;
float2 along = Parameters.TangentToWorld[0].xy;
float2 across = Parameters.TangentToWorld[1].xy;
[unroll]
for (int i = 0; i < 6; ++i)
{
    float age = Seconds - hits[i].z;
    [branch] if (hits[i].w > 0 && age >= 0 && age < 1.45)
    {
        float2 delta = PointWS.xy - hits[i].xy - along * (31.0 * age);
        float r = length(delta);
        float edge = r - (11.0 + 102.0 * age) + 1.7 * FlowNormal.x;
        [branch] if (edge > -46.0 && edge < 10.0)
        {
            float envelope = smoothstep(-46.0, -9.0, edge) * (1.0 - smoothstep(-1.0, 10.0, edge));
            float fade = smoothstep(0.0, 0.058, age) * (1.0 - smoothstep(0.32, 1.45, age));
            float amplitude = hits[i].w * envelope * fade / (1.0 + 0.72 * age);
            float phase = edge * 0.355;
            slope += delta * (amplitude * sin(phase) / max(r, 8.0));
            float rim = smoothstep(0.57, 1.0, cos(phase));
            whitewater += rim * amplitude * saturate(0.68 + 2.4 * FlowNormal.y);
        }
    }
}
float2 tangentSlope = float2(dot(slope, along), dot(slope, across));
return float4(normalize(FlowNormal + float3(tangentSlope * WakeStrength * 1.35, 0)),
              saturate(whitewater * WakeStrength * 1.8));
"""


def add_footfalls(material):
    """Wrap the live normal input, retaining the original current and its controls."""
    graph = ue.MaterialEditingLibrary
    channel = ue.MaterialProperty.MP_NORMAL
    current = graph.get_material_property_input_node(material, channel)
    if not current or not material.get_editor_property("tangent_space_normal"):
        raise RuntimeError("M_Stream requires a tangent-space normal input")
    if isinstance(current, ue.MaterialExpressionComponentMask) and current.get_editor_property("desc") == WAKE_NODE:
        wave = graph.get_inputs_for_material_expression(material, current)[0]
        if wave.get_editor_property("code") == WAKE_CODE:
            return False
        wave.set_editor_property("code", WAKE_CODE)
        return True

    def node(kind, x, y, **settings):
        expr = graph.create_material_expression(material, kind, x, y)
        for key, value in settings.items():
            expr.set_editor_property(key, value)
        return expr

    def crests(wave):
        wave.set_editor_property("code", WAKE_CODE)
        wave.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT4)
        normal = node(ue.MaterialExpressionComponentMask, -160, 970,
                      desc=WAKE_NODE, r=True, g=True, b=True, a=False)
        foam = node(ue.MaterialExpressionComponentMask, -160, 1210, r=False, g=False, b=False, a=True)
        for mask in (normal, foam):
            if not graph.connect_material_expressions(wave, "", mask, ""):
                raise RuntimeError("Cannot split the ripple normal and crest")
        if not graph.connect_material_property(normal, "", channel):
            raise RuntimeError("Could not connect M_Stream normal")
        # A narrow band of aerated water remains visible when looking straight
        # down through the transparent stream onto a dark bed.
        tint = node(ue.MaterialExpressionConstant3Vector, -340, 1470,
                    constant=ue.LinearColor(.31, .38, .40, 1))
        opacity = node(ue.MaterialExpressionConstant, -340, 1690, r=.49)
        for i, (prop, target) in enumerate(((ue.MaterialProperty.MP_BASE_COLOR, tint),
                                            (ue.MaterialProperty.MP_OPACITY, opacity))):
            base = graph.get_material_property_input_node(material, prop)
            out = graph.get_material_property_input_node_output_name(material, prop)
            mix = node(ue.MaterialExpressionLinearInterpolate, 80, 1410 + 190*i)
            if not (graph.connect_material_expressions(base, out, mix, "A") and
                    graph.connect_material_expressions(target, "", mix, "B") and
                    graph.connect_material_expressions(foam, "", mix, "Alpha") and
                    graph.connect_material_property(mix, "", prop)):
                raise RuntimeError("Could not blend M_Stream crest")
        return True

    if isinstance(current, ue.MaterialExpressionCustom) and current.get_editor_property("description") == WAKE_NODE:
        return crests(current)

    inputs = {
        "FlowNormal": (current, graph.get_material_property_input_node_output_name(material, channel)),
        "PointWS": (node(ue.MaterialExpressionWorldPosition, -990, 1020), ""),
        "Seconds": (node(ue.MaterialExpressionTime, -990, 1190), ""),
        "WakeStrength": (node(ue.MaterialExpressionScalarParameter, -990, 1370,
                              parameter_name="Footfall strength", default_value=0.37), ""),
    }
    for i in range(6):
        impulse = node(ue.MaterialExpressionVectorParameter, -990, 1560 + 215 * i,
                       parameter_name=f"Wake{i}", use_custom_primitive_data=True,
                       primitive_data_index=4 * i, default_value=ue.LinearColor(0, 0, 0, 0))
        inputs[f"Wake{i}"] = (impulse, "RGBA")
    pins = []
    for name in inputs:
        pin = ue.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    wave = node(ue.MaterialExpressionCustom, -470, 990, inputs=pins, code=WAKE_CODE,
                description=WAKE_NODE, output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4)
    for name, (source, output) in inputs.items():
        if not graph.connect_material_expressions(source, output, wave, name):
            raise RuntimeError(f"Could not connect M_Stream ripple pin {name}")
    return crests(wave)


def build(rebuild=False):
    """Keep hand edits on subsequent map builds unless explicitly rebuilding the graph."""
    assets = ue.EditorAssetLibrary
    graph = ue.MaterialEditingLibrary
    if assets.does_asset_exist(MATERIAL):
        material = assets.load_asset(MATERIAL)
        if not rebuild:
            return material
        graph.delete_all_material_expressions(material)
    else:
        material = ue.AssetToolsHelpers.get_asset_tools().create_asset(
            "M_Stream", "/Game/Dale", ue.Material, ue.MaterialFactoryNew()
        )
    texture = ue.load_asset(WATER_NORMAL)
    if not texture:
        raise RuntimeError(f"Missing engine water normal {WATER_NORMAL}")

    def node(kind, x, y, **settings):
        expr = graph.create_material_expression(material, kind, x, y)
        for key, value in settings.items():
            expr.set_editor_property(key, value)
        return expr

    def link(source, dest, pin):
        if not graph.connect_material_expressions(source, "", dest, pin):
            raise RuntimeError(f"Could not connect {dest.get_name()}.{pin}")

    def output(source, prop):
        if not graph.connect_material_property(source, "", prop):
            raise RuntimeError(f"Could not connect M_Stream {prop}")

    def parameter(name, value, x, y):
        return node(ue.MaterialExpressionScalarParameter, x, y,
                    parameter_name=name, default_value=value)

    def vector(x, y, r, g, b):
        return node(ue.MaterialExpressionConstant3Vector, x, y,
                    constant=ue.LinearColor(r, g, b, 1.0))

    # A clear, slightly tea-coloured upland stream. The coefficients are per cm.
    volume = node(ue.MaterialExpressionSingleLayerWaterMaterialOutput, -750, -420)
    link(vector(-1120, -560, 0.00065, 0.00079, 0.00063), volume, "ScatteringCoefficients")
    link(vector(-1120, -340, 0.0043, 0.0030, 0.0052), volume, "AbsorptionCoefficients")
    link(node(ue.MaterialExpressionConstant, -1120, -120, r=0.24), volume, "PhaseG")
    material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    material.set_editor_property("refraction_method", ue.RefractionMode.RM_PIXEL_NORMAL_OFFSET)
    prop = ue.MaterialProperty
    output(vector(-340, -420, 0.034, 0.047, 0.038), prop.MP_BASE_COLOR)
    output(node(ue.MaterialExpressionConstant, -340, -200, r=0.255), prop.MP_SPECULAR)
    output(parameter("Surface roughness", 0.115, -340, -70), prop.MP_ROUGHNESS)
    # In Single Layer Water, opacity covers the volume with the surface BRDF.
    output(node(ue.MaterialExpressionConstant, -340, 100, r=0.018), prop.MP_OPACITY)
    output(parameter("Refraction", 1.105, -340, 580), prop.MP_REFRACTION)

    distance = node(ue.MaterialExpressionMultiply, -2120, 490)
    link(node(ue.MaterialExpressionTime, -2400, 380), distance, "A")
    link(parameter("Flow m per s", 0.31, -2400, 570), distance, "B")

    def ripples(y, u_scale, v_scale, speed, drift):
        # Sample upstream so the visible pattern travels downstream.
        pan = node(ue.MaterialExpressionPanner, -1900, y, speed_x=-speed, speed_y=drift)
        link(distance, pan, "Time")
        scale = node(ue.MaterialExpressionConstant2Vector, -1900, y + 165, r=u_scale, g=v_scale)
        uv = node(ue.MaterialExpressionMultiply, -1640, y)
        link(pan, uv, "A")
        link(scale, uv, "B")
        sample = node(ue.MaterialExpressionTextureSample, -1440, y, texture=texture,
                      sampler_type=ue.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        link(uv, sample, "Coordinates")
        return sample

    current = node(ue.MaterialExpressionLinearInterpolate, -1110, 470, const_alpha=0.35)
    link(ripples(170, 0.30, 0.22, 1.0, 0.06), current, "A")
    link(ripples(600, 0.68, 0.59, 0.72, -0.12), current, "B")
    strength = node(ue.MaterialExpressionLinearInterpolate, -770, 370)
    link(vector(-1110, 200, 0.0, 0.0, 1.0), strength, "A")
    link(current, strength, "B")
    link(parameter("Ripple strength", 0.41, -1110, 700), strength, "Alpha")
    normal = node(ue.MaterialExpressionNormalize, -510, 370)
    link(strength, normal, "")
    output(normal, prop.MP_NORMAL)
    add_footfalls(material)

    graph.recompile_material(material)
    if not assets.save_loaded_asset(material, False):
        raise RuntimeError(f"Could not save {MATERIAL}")
    return material
