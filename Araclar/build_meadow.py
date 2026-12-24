"""Builds the spring meadow assets: a grass tuft, a flower and the one material both use.
Run it in the editor: Tools > Execute Python Script.

Both meshes are a handful of triangles, because a phone draws thousands of them. What a triangle
is rides in its UVs: U says which part it belongs to (0 leaf and stem, 0.5 petal, 1 flower
centre) and V how far up the plant it is, so the material can colour the parts and bend the tips
in the wind without a texture or vertex colours.
"""
import math
import random

import unreal

MESHES = "/Game/Modeller/Doga"
MATERIALS = "/Game/Malzemeler"
LEAF, PETAL, CENTRE = 0.0, 0.5, 1.0

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def load_or_create(folder, name, cls, factory=None):
    path = f"{folder}/{name}"
    if eal.does_asset_exist(path):
        return unreal.load_asset(path)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory)


def save(asset):
    if not eal.save_loaded_asset(asset):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def expr(mat, cls, x, y, **props):
    node = mel.create_material_expression(mat, cls, x, y)
    for key, value in props.items():
        node.set_editor_property(key, value)
    return node


def link(source, target, pin, output=""):
    if not mel.connect_material_expressions(source, output, target, pin):
        raise RuntimeError(f"Could not connect {source.get_name()} to {target.get_name()}.{pin}")


def meadow_material():
    mat = load_or_create(MATERIALS, "M_Meadow", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    # A blade is one triangle: it has to show from both sides
    mat.set_editor_property("two_sided", True)

    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 0)
    part = expr(mat, unreal.MaterialExpressionComponentMask, -1300, -100, r=True, g=False, b=False, a=False)
    up = expr(mat, unreal.MaterialExpressionComponentMask, -1300, 100, r=False, g=True, b=False, a=False)
    link(uv, part, "")
    link(uv, up, "")

    # Leaves: dark at the root, fresh green at the tip, a little different on every plant
    root = expr(mat, unreal.MaterialExpressionConstant3Vector, -1100, 300, constant=unreal.LinearColor(0.03, 0.07, 0.016, 1))
    tip = expr(mat, unreal.MaterialExpressionConstant3Vector, -1100, 500, constant=unreal.LinearColor(0.13, 0.26, 0.05, 1))
    green = expr(mat, unreal.MaterialExpressionLinearInterpolate, -850, 350)
    link(root, green, "A")
    link(tip, green, "B")
    link(up, green, "Alpha")
    vary = expr(mat, unreal.MaterialExpressionPerInstanceRandom, -1100, 700)
    shade = expr(mat, unreal.MaterialExpressionLinearInterpolate, -850, 650, const_a=0.75, const_b=1.25)
    link(vary, shade, "Alpha")
    leaf = expr(mat, unreal.MaterialExpressionMultiply, -600, 450)
    link(green, leaf, "A")
    link(shade, leaf, "B")

    # Petals and the flower's centre take their colour from the instance: one material for every species
    petal = expr(mat, unreal.MaterialExpressionPerInstanceCustomData3Vector, -850, -500, data_index=0,
                 const_default_value=unreal.LinearColor(0.9, 0.88, 0.8, 1))
    centre = expr(mat, unreal.MaterialExpressionPerInstanceCustomData3Vector, -850, -300, data_index=3,
                  const_default_value=unreal.LinearColor(0.9, 0.55, 0.05, 1))

    def mask(threshold, y):
        shifted = expr(mat, unreal.MaterialExpressionAdd, -1100, y, const_b=-threshold)
        link(part, shifted, "A")
        steep = expr(mat, unreal.MaterialExpressionMultiply, -950, y, const_b=8.0)
        link(shifted, steep, "A")
        clamped = expr(mat, unreal.MaterialExpressionSaturate, -800, y)
        link(steep, clamped, "")
        return clamped

    with_petals = expr(mat, unreal.MaterialExpressionLinearInterpolate, -350, 0)
    link(leaf, with_petals, "A")
    link(petal, with_petals, "B")
    link(mask(0.25, -150), with_petals, "Alpha")
    colour = expr(mat, unreal.MaterialExpressionLinearInterpolate, -150, 0)
    link(with_petals, colour, "A")
    link(centre, colour, "B")
    link(mask(0.75, -50), colour, "Alpha")
    mel.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = expr(mat, unreal.MaterialExpressionConstant, -350, 250, r=0.85)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Lit as the ground it stands on: with its own normals every blade facing away from the sun turns black
    mat.set_editor_property("tangent_space_normal", False)
    skyward = expr(mat, unreal.MaterialExpressionConstant3Vector, -350, 400, constant=unreal.LinearColor(0, 0, 1, 0))
    mel.connect_material_property(skyward, "", unreal.MaterialProperty.MP_NORMAL)

    # Wind: a slow wave that travels across the field and moves the tips, never the roots
    where = expr(mat, unreal.MaterialExpressionWorldPosition, -1500, 1000)
    heading = expr(mat, unreal.MaterialExpressionConstant3Vector, -1500, 1200, constant=unreal.LinearColor(0.004, 0.0027, 0, 0))
    along = expr(mat, unreal.MaterialExpressionDotProduct, -1250, 1050)
    link(where, along, "A")
    link(heading, along, "B")
    clock = expr(mat, unreal.MaterialExpressionTime, -1500, 1400)
    pace = expr(mat, unreal.MaterialExpressionMultiply, -1250, 1350, const_b=1.7)
    link(clock, pace, "A")
    phase = expr(mat, unreal.MaterialExpressionAdd, -1050, 1150)
    link(along, phase, "A")
    link(pace, phase, "B")
    wave = expr(mat, unreal.MaterialExpressionSine, -900, 1150)
    link(phase, wave, "")
    bend = expr(mat, unreal.MaterialExpressionMultiply, -900, 950)
    link(up, bend, "A")
    link(up, bend, "B")
    sway = expr(mat, unreal.MaterialExpressionMultiply, -700, 1050)
    link(wave, sway, "A")
    link(bend, sway, "B")
    reach = expr(mat, unreal.MaterialExpressionConstant3Vector, -700, 1250, constant=unreal.LinearColor(5.0, 3.0, 0, 0))
    offset = expr(mat, unreal.MaterialExpressionMultiply, -450, 1100)
    link(sway, offset, "A")
    link(reach, offset, "B")
    mel.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

    mel.recompile_material(mat)
    save(mat)
    return mat


def static_mesh(name, triangles, material):
    """triangles: a list of three (position, (u, v)) corners each, in centimetres."""
    asset = load_or_create(MESHES, name, unreal.StaticMesh)
    asset.set_editor_property("static_materials", [unreal.StaticMaterial(material_interface=material, material_slot_name="Plant")])
    description = unreal.StaticMesh.create_static_mesh_description(asset)
    group = description.create_polygon_group()
    description.set_polygon_group_material_slot_name(group, "Plant")
    for triangle in triangles:
        instances = []
        for position, uv in triangle:
            vertex = description.create_vertex()
            description.set_vertex_position(vertex, unreal.Vector(*position))
            instance = description.create_vertex_instance(vertex)
            description.set_vertex_instance_uv(instance, unreal.Vector2D(*uv), 0)
            instances.append(instance)
        description.create_triangle(group, instances)
    asset.build_from_static_mesh_descriptions([description], False, False)
    lib = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
    settings = lib.get_lod_build_settings(asset, 0)
    # No baked lighting in this project, so the second UV channel would be dead weight
    settings.set_editor_property("generate_lightmap_u_vs", False)
    lib.set_lod_build_settings(asset, 0, settings)
    save(asset)
    return asset


def blade(angle, foot, height, lean, width, part=LEAF, base_v=0.0, tip_v=1.0, lift=0.0):
    """One triangle standing at `foot` cm from the middle, leaning outward by `lean` cm."""
    out = (math.cos(angle), math.sin(angle))
    side = (-out[1], out[0])
    base = (out[0] * foot, out[1] * foot, lift)
    return [
        ((base[0] - side[0] * width / 2, base[1] - side[1] * width / 2, lift), (part, base_v)),
        ((base[0] + side[0] * width / 2, base[1] + side[1] * width / 2, lift), (part, base_v)),
        ((base[0] + out[0] * lean, base[1] + out[1] * lean, lift + height), (part, tip_v)),
    ]


def grass_tuft():
    rng = random.Random(21)
    triangles = []
    for i in range(10):
        angle = i * math.tau / 10 + rng.uniform(-0.3, 0.3)
        triangles.append(blade(angle, rng.uniform(1.5, 15), rng.uniform(18, 36), rng.uniform(4, 14), rng.uniform(3.6, 5.6)))
    return triangles


def flower():
    stem_top = 30.0
    triangles = [
        blade(0.0, 0.0, stem_top, 0.0, 1.1),
        blade(math.pi / 2, 0.0, stem_top, 0.0, 1.1),
        # Two leaves low on the stem
        blade(0.6, 0.5, 15, 8, 2.6),
        blade(3.9, 0.5, 12, 7, 2.4),
    ]
    # Six petals, cupped so they read from the side as well as from above, and wide at the rim so
    # the flower is a round face and not a star
    for i in range(6):
        middle, half = i * math.tau / 6, 0.5
        triangles.append([
            ((0.0, 0.0, stem_top), (PETAL, 1.0)),
            ((math.cos(middle - half) * 8.5, math.sin(middle - half) * 8.5, stem_top + 4.0), (PETAL, 1.0)),
            ((math.cos(middle + half) * 8.5, math.sin(middle + half) * 8.5, stem_top + 4.0), (PETAL, 1.0)),
        ])
    for i in range(6):
        a, b = i * math.tau / 6, (i + 1) * math.tau / 6
        triangles.append([
            ((math.cos(a) * 2.4, math.sin(a) * 2.4, stem_top + 0.5), (CENTRE, 1.0)),
            ((math.cos(b) * 2.4, math.sin(b) * 2.4, stem_top + 0.5), (CENTRE, 1.0)),
            ((0.0, 0.0, stem_top + 2.2), (CENTRE, 1.0)),
        ])
    return triangles


def main():
    material = meadow_material()
    static_mesh("SM_GrassTuft", grass_tuft(), material)
    static_mesh("SM_Flower", flower(), material)
    unreal.log("Newroz: meadow assets are ready.")


main()
