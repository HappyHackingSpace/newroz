"""Builds the spring meadow's two flowers and their material; the grass and the stones come from yer_ortusu.py.
Run it in the editor: Tools > Execute Python Script.

Gelincik has four crinkled petals around a black heart, nergis carries a few blooms of six petals and a cup on one
stem. What a triangle is rides in its UVs: U says which part it belongs to (0 leaf and stem, 0.4 to 0.75 a petal from
its root to its rim, 1 flower centre) and V how far up the plant it is, so the material can colour the parts and bend
the tips in the wind without a texture or vertex colours.
"""
import math

import unreal

MESHES = "/Game/Modeller/Doga"
MATERIALS = "/Game/Malzemeler"
LEAF, CENTRE = 0.0, 1.0
PETAL = 0.4, 0.75
# Share of the screen's height below which the plain flower takes over
PLAIN_BELOW = 0.05

# The petal darkens into the heart's colour at its root and lightens towards the rim
COLOUR = """
float t = saturate((Part - 0.4) / 0.35);
float3 petal = lerp(Heart, Petal, smoothstep(0.06, 0.3, t)) * lerp(0.62, 1.12, t);
return Part < 0.25 ? Leaf : Part < 0.8 ? petal : Heart;
"""
# Petals take the light as they are turned; stems and leaves as the ground they stand on, or every one facing away
# from the sun would turn black
NORMAL = "return Part < 0.25 ? float3(0, 0, 1) : normalize(N * Side * 0.8 + float3(0, 0, 0.55));"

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

    def custom(code, y, **inputs):
        node = expr(mat, unreal.MaterialExpressionCustom, -350, y, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        node.set_editor_property("inputs", pins)
        for name, source in inputs.items():
            link(source, node, name)
        return node

    colour = custom(COLOUR, 0, Part=part, Leaf=leaf, Petal=petal, Heart=centre)
    mel.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # The sun shines through petals and leaves
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    through = expr(mat, unreal.MaterialExpressionMultiply, -150, 120, const_b=0.5)
    link(colour, through, "A")
    mel.connect_material_property(through, "", unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
    roughness = expr(mat, unreal.MaterialExpressionConstant, -350, 250, r=0.85)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat.set_editor_property("tangent_space_normal", False)
    normal = custom(NORMAL, 400, Part=part, N=expr(mat, unreal.MaterialExpressionVertexNormalWS, -600, 750),
                    Side=expr(mat, unreal.MaterialExpressionTwoSidedSign, -600, 850))
    mel.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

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


def describe(asset, triangles):
    """Corners in the same place share a vertex, so a petal's surface is smooth."""
    description = unreal.StaticMesh.create_static_mesh_description(asset)
    group = description.create_polygon_group()
    description.set_polygon_group_material_slot_name(group, "Plant")
    vertices = {}
    for triangle in triangles:
        instances = []
        for position, uv in triangle:
            key = tuple(round(value, 3) for value in position)
            if key not in vertices:
                vertices[key] = description.create_vertex()
                description.set_vertex_position(vertices[key], unreal.Vector(*position))
            instance = description.create_vertex_instance(vertices[key])
            description.set_vertex_instance_uv(instance, unreal.Vector2D(*uv), 0)
            instances.append(instance)
        description.create_triangle(group, instances)
    return description


def static_mesh(name, near, far, material):
    """near, far: the plant up close and from afar, each a list of three (position, (u, v)) corners in centimetres."""
    asset = load_or_create(MESHES, name, unreal.StaticMesh)
    asset.set_editor_property("static_materials", [unreal.StaticMaterial(material_interface=material, material_slot_name="Plant")])
    asset.build_from_static_mesh_descriptions([describe(asset, near), describe(asset, far)], False, False)
    # The editor subsystem is not there when a commandlet runs this; its class default does the same work
    lib = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    for lod in range(2):
        settings = lib.get_lod_build_settings(asset, lod)
        # No baked lighting in this project, so the second UV channel would be dead weight
        settings.set_editor_property("generate_lightmap_u_vs", False)
        settings.set_editor_property("recompute_normals", True)
        lib.set_lod_build_settings(asset, lod, settings)
    if not lib.set_lod_screen_sizes(asset, [1.0, PLAIN_BELOW]):
        raise RuntimeError(f"{name}: could not set the LOD screen sizes")
    save(asset)
    unreal.log(f"Meadow: {name} {asset.get_num_triangles(0)} and {asset.get_num_triangles(1)} triangles, {asset.get_num_lods()} LODs")
    return asset


def surface(point, across, along, part, v=1.0):
    """Triangles over point(s, t): s runs 0 to 1 across, t 0 to 1 from root to rim. part: U at the root and at the rim."""
    def corner(i, j):
        return point(i / across, j / along), (part[0] + (part[1] - part[0]) * j / along, v if v is not None else j / along)

    triangles = []
    for i in range(across):
        for j in range(along):
            a, b, c, d = corner(i, j), corner(i + 1, j), corner(i + 1, j + 1), corner(i, j + 1)
            if j:
                triangles.append([a, b, c])
            triangles.append([a, c, d])
    return triangles


def ribbon(path, width, turned, parts=3, tip=1.0):
    """A stem or a leaf that narrows to a point: path(t) is its middle, turned the way it faces, tip how far up the plant it ends."""
    side = (math.cos(turned), math.sin(turned))

    def corner(t, sign):
        x, y, z = path(t)
        half = width / 2 * (1 - t) ** 0.5 * sign
        return (x + side[0] * half, y + side[1] * half, z), (LEAF, t * tip)

    triangles = []
    for i in range(parts):
        a, b = i / parts, (i + 1) / parts
        triangles.append([corner(a, -1), corner(a, 1), corner(b, 1)])
        if i + 1 < parts:
            triangles.append([corner(a, -1), corner(b, 1), corner(b, -1)])
    return triangles


def face(triangles, top, tilt, heading):
    """Turns a bloom modelled looking up around the origin by tilt towards heading and puts it at top."""
    c, s, ch, sh = math.cos(tilt), math.sin(tilt), math.cos(heading), math.sin(heading)

    def turn(p):
        x, y, z = p[0] * ch + p[1] * sh, -p[0] * sh + p[1] * ch, p[2]
        x, z = x * c + z * s, -x * s + z * c
        return x * ch - y * sh + top[0], x * sh + y * ch + top[1], z + top[2]

    return [[(turn(p), uv) for p, uv in triangle] for triangle in triangles]


def petal(heading, half, long, cup, ruffle, pointed, across, along):
    """One petal around the origin, looking up. cup: how far the rim rises; pointed: 0 a broad rim, 1 a pointed one."""
    def point(s, t):
        a = (s - 0.5) * 2
        out = long * t * (1 - pointed * 0.45 * abs(a) * t - (1 - pointed) * 0.12 * a * a * t)
        angle = heading + a * half * (1 - pointed * 0.75 * t ** 2)
        z = cup * t ** 1.5 + ruffle * t * t * math.sin(a * 4.3 + heading * 2.0)
        return math.cos(angle) * out, math.sin(angle) * out, z

    return surface(point, across, along, PETAL)


def cone(radius, height, sides, flare):
    """The heart of a bloom: a knob (flare 0) or an open cup (flare 1)."""
    triangles = []
    for i in range(sides):
        a, b = i * math.tau / sides, (i + 1) * math.tau / sides
        rim = [((math.cos(x) * radius, math.sin(x) * radius, height * flare), (CENTRE, 1.0)) for x in (a, b)]
        triangles.append([*rim, ((0.0, 0.0, height * (1 - flare)), (CENTRE, 1.0))])
    return triangles


def gelincik(near):
    top = (3.5, 1.5, 31.0)

    def stem(t):
        return top[0] * t ** 2, top[1] * t ** 2, top[2] * t

    triangles = ribbon(stem, 0.55, 0.4, 4 if near else 1) + (ribbon(stem, 0.55, 2.0, 4) if near else [])
    across, along = (5, 3) if near else (1, 1)
    bloom = []
    for i in range(4):
        # Two wide petals outside, two inside that stand a little higher
        bloom += petal(i * math.pi / 2, 0.98 if i % 2 else 0.86, 4.9 if i % 2 else 4.5, 2.1 if i % 2 else 2.9, 0.55 if near else 0.0, 0.0, across, along)
    triangles += face(bloom + cone(0.85, 1.5, 6 if near else 3, 0), top, 0.5, 0.4)
    # Feathery leaves low on the stem
    for i in range(7 if near else 2):
        heading, reach = i * 2.4, 6.5 + i % 3 * 1.6

        def leaf(t, heading=heading, reach=reach):
            return math.cos(heading) * reach * t, math.sin(heading) * reach * t, 8.5 * t - 4.5 * t * t

        triangles += ribbon(leaf, 1.3, heading + math.pi / 2, 2 if near else 1, 0.25)
    return triangles


def nergis(near):
    triangles = []
    top = (1.2, 0.4, 27.0)
    triangles += ribbon(lambda t: (top[0] * t * t, top[1] * t * t, top[2] * t), 0.9, 0.5, 3 if near else 1)
    if near:
        triangles += ribbon(lambda t: (top[0] * t * t, top[1] * t * t, top[2] * t), 0.9, 2.1, 3)
    for i in range(4 if near else 2):
        heading = i * math.tau / (4 if near else 2) + 0.5
        at = (top[0] + math.cos(heading) * 2.6, top[1] + math.sin(heading) * 2.6, top[2] + 1.5 + i % 2 * 1.8)
        if near:
            triangles += ribbon(lambda t, at=at: tuple(a + (b - a) * t for a, b in zip((top[0], top[1], top[2] - 1.5), at)), 0.5, heading + math.pi / 2, 1)
        bloom = []
        for k in range(6 if near else 3):
            bloom += petal(k * math.tau / (6 if near else 3), 0.5 if near else 0.9, 2.6, 0.25, 0.0, 1.0 if near else 0.3, 2 if near else 1, 2 if near else 1)
        triangles += face(bloom + cone(0.95, 1.0, 6 if near else 3, 1), at, 1.15, heading)
    # Long flat leaves from the bulb
    for i in range(5 if near else 2):
        heading, tall = i * 2.5 + 0.3, 21 + i % 3 * 3.5

        def leaf(t, heading=heading, tall=tall):
            return math.cos(heading) * (1 + 7 * t * t), math.sin(heading) * (1 + 7 * t * t), tall * t - 3 * t ** 3

        triangles += ribbon(leaf, 1.5, heading + math.pi / 2, 3 if near else 1, 0.8)
    return triangles


def main():
    material = meadow_material()
    static_mesh("SM_Flower", gelincik(True), gelincik(False), material)
    static_mesh("SM_Nergis", nergis(True), nergis(False), material)
    unreal.log("Newroz: meadow assets are ready.")


main()
