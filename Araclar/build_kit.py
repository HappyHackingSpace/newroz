"""
Builds the building kit the Sur builders use: stone textures, surface materials and kit meshes.

The assets it writes are committed, so run it only when the kit itself changes:
  UnrealEditor-Cmd Newroz.uproject -run=pythonscript -script=Araclar/build_kit.py -AllowCommandletRendering

Textures are the CC0 Poly Haven sets credited in Kaynaklar/Dokular/KAYNAK.md. They are downloaded
into Saved/Downloads once; existing assets are updated in place so references to them stay valid.

The game module holds MI_Wood from the moment it loads, and the editor stops ("!IsRooted") when a held
material is rebuilt. Run it with a copy of Newroz.uproject that has no "Modules" entry.
"""
import json
import math
import os
import struct
import urllib.request
import zlib

import unreal

MATERIALS = "/Game/Malzemeler"
TEXTURES = "/Game/Malzemeler/Dokular"
MESHES = "/Game/Modeller/Kit"
CACHE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Downloads")

# Poly Haven map names and the suffix each gets here. nor_dx is the DirectX normal map Unreal expects.
MAPS = {"Diffuse": "diff", "nor_dx": "nor", "arm": "arm", "Displacement": "height"}

# The terrain blends these two sets: open ground, and the paving inside the walls
TERRAIN = {"Ground": "sparse_grass", "Paving": "cobblestone_floor_08"}
# Only the brightness of the ground texture is used, under a tint. The set is a dark one: this brings its average to mid grey.
GROUND_GAIN = 3.6

# Diyarbakir basalt is close to black and its limestone bands are bright: the contrast the walls are known for.
# Surface: (Poly Haven set, linear tint, saturation, tile size in metres, normal strength, macro variation)
SURFACES = {
    "Basalt": ("castle_wall_slates", (0.075, 0.072, 0.07), 0.1, 3.0, 1.0, 1.2),
    "DarkBasalt": ("castle_wall_slates", (0.05, 0.048, 0.046), 0.1, 2.5, 1.2, 1.2),
    # On a bright stone the full variation reads as dirt
    "Limestone": ("castle_wall_slates", (1.0, 0.92, 0.78), 0.35, 2.0, 0.6, 0.35),
    "Wood": ("brown_planks_05", (0.45, 0.36, 0.28), 1.0, 2.0, 1.0, 1.2),
    "Ablak": ("castle_wall_slates", (0.075, 0.072, 0.07), 0.2, 3.0, 0.9, 0.5),
    # Squares and thresholds: the same setts, size and shade as the avenues painted on the terrain
    "Street": (TERRAIN["Paving"], (0.15, 0.145, 0.14), 1.0, 4.0, 1.0, 0.0),
}

# How far the joints sink below the face of the stone, in centimetres. The rest stay flat.
DEPTHS = {"Basalt": 5.0, "DarkBasalt": 5.0, "Limestone": 3.0, "Ablak": 4.0, "Street": 3.5, "Wood": 1.5}

# Ablak is the local masonry of alternating black basalt and white limestone courses.
# Surface: (tint of every second course, course height in metres)
BANDS = {"Ablak": ((1.0, 0.92, 0.78), 0.45)}

# Small or distant parts need no texture. Surface: (linear colour, roughness, metallic, glow)
FLATS = {
    "Roof": ((0.19, 0.155, 0.115), 0.95, 0.0, 0.0),
    "LightWood": ((0.45, 0.3, 0.17), 0.7, 0.0, 0.0),
    "Tile": ((0.45, 0.16, 0.09), 0.8, 0.0, 0.0),
    "Water": ((0.03, 0.12, 0.16), 0.08, 0.0, 0.0),
    "Gold": ((1.0, 0.71, 0.29), 0.3, 1.0, 0.0),
    "Copper": ((0.95, 0.5, 0.34), 0.35, 1.0, 0.0),
    "Iron": ((0.05, 0.05, 0.055), 0.5, 1.0, 0.0),
    "Ember": ((1.0, 0.25, 0.03), 0.6, 0.0, 8.0),
    "Lamp": ((1.0, 0.72, 0.35), 0.6, 0.0, 12.0),
}

# Leaf greens, light and dark; each tree lands somewhere between them
LEAF = ((0.075, 0.125, 0.025), (0.018, 0.048, 0.012))

# Blend weights from the surface normal, sharpened so the three projections don't smear into each other
WEIGHTS = "float3 w = pow(abs(N), 4); w /= dot(w, 1); float3 p = WP * Scale;"

# The depth below moves WP from stone to stone. The gradients come from the flat position, so the mip
# level does not jump along the edge of a stone.
FLAT = WEIGHTS + " float3 px = ddx(Flat * Scale); float3 py = ddy(Flat * Scale);"

TRIPLANAR_SAMPLE = FLAT + """
return Tex.SampleGrad(TexSampler, p.yz, px.yz, py.yz) * w.x + Tex.SampleGrad(TexSampler, p.xz, px.xz, py.xz) * w.y
    + Tex.SampleGrad(TexSampler, p.xy, px.xy, py.xy) * w.z;
"""

# Parallax occlusion: walks from the flat face into the stone along the view ray until it meets the
# height map, and returns the point it meets. Height 1 is the face of the stone; nothing rises above it.
# It fades out with distance, where a joint is thinner than a pixel. SETUP and HEIGHT differ per material.
DEPTH_FADE = (2500, 4000)
STONE_DEPTH = """
float range = distance(WP, Eye);
float deep = Depth * saturate((FAR - range) / (FAR - NEAR));
float facing = dot(V, N);
SETUP
[branch] if (deep < 0.05 || facing < 0.05) return WP;
float2 size; Tex.GetDimensions(size.x, size.y);
float mip = max(0, log2(range * PixelAngle * Scale * size.x));
// Along a grazing ray the walk is held back, or the stone smears into streaks
float3 ray = -V / max(facing, 0.3) * deep;
int steps = (int)lerp(18, 8, saturate(facing));
float before = 0, gap = 1;
float3 hit = WP;
[loop] for (int i = 1; i <= steps; ++i)
{
    float t = (float)i / steps;
    float3 p = (WP + ray * t) * Scale;
    float h = 0;
    HEIGHT
    float over = (1 - h) - t;
    if (over <= 0)
    {
        // Between the last step above the stone and the first below it
        hit = WP + ray * lerp(before, t, gap / max(gap - over, 1e-4));
        break;
    }
    before = t; gap = over; hit = WP + ray * t;
}
return hit;
""".replace("NEAR", str(DEPTH_FADE[0])).replace("FAR", str(DEPTH_FADE[1]))

# The height is blended over the three projections like the colour is, so no seam shows round a corner or a tower
WALL_DEPTH = STONE_DEPTH.replace("SETUP", """
float3 w = pow(abs(N), 4); w /= dot(w, 1); w *= step(0.02, w); w /= dot(w, 1);
""").replace("HEIGHT", """
    [branch] if (w.x > 0) h += Tex.SampleLevel(TexSampler, p.yz, mip).r * w.x;
    [branch] if (w.y > 0) h += Tex.SampleLevel(TexSampler, p.xz, mip).r * w.y;
    [branch] if (w.z > 0) h += Tex.SampleLevel(TexSampler, p.xy, mip).r * w.z;
""")

# Whiteout blend (Ben Golus, "Normal Mapping for a Triplanar Shader"): each projection's tangent
# normal is turned into world space before blending, so lighting stays right on every face of the
# stretched kit parts.
TRIPLANAR_NORMAL = FLAT + """
float3 tx = Tex.SampleGrad(TexSampler, p.yz, px.yz, py.yz).xyz * 2 - 1;
float3 ty = Tex.SampleGrad(TexSampler, p.xz, px.xz, py.xz).xyz * 2 - 1;
float3 tz = Tex.SampleGrad(TexSampler, p.xy, px.xy, py.xy).xyz * 2 - 1;
tx.xy *= Strength; ty.xy *= Strength; tz.xy *= Strength;
float3 nx = float3(tx.xy + N.zy, abs(tx.z) * N.x);
float3 ny = float3(ty.xy + N.xz, abs(ty.z) * N.y);
float3 nz = float3(tz.xy + N.xy, abs(tz.z) * N.z);
return normalize(nx.zyx * w.x + ny.xzy * w.y + nz.xyz * w.z);
"""

# Phones get one sample on the plane the face looks along instead of three. The gradients come
# from the continuous position, so the mip level does not jump where the plane switches.
PLANAR = "float3 a = abs(N); float3 p = WP * Scale; float3 px = ddx(p); float3 py = ddy(p);"

PLANAR_SAMPLE = PLANAR + """
if (a.z >= max(a.x, a.y)) return Tex.SampleGrad(TexSampler, p.xy, px.xy, py.xy);
if (a.x >= a.y) return Tex.SampleGrad(TexSampler, p.yz, px.yz, py.yz);
return Tex.SampleGrad(TexSampler, p.xz, px.xz, py.xz);
"""

PLANAR_NORMAL = PLANAR + """
float3 t;
if (a.z >= max(a.x, a.y))
{
    t = Tex.SampleGrad(TexSampler, p.xy, px.xy, py.xy).xyz * 2 - 1; t.xy *= Strength;
    return normalize(float3(t.xy + N.xy, abs(t.z) * N.z));
}
if (a.x >= a.y)
{
    t = Tex.SampleGrad(TexSampler, p.yz, px.yz, py.yz).xyz * 2 - 1; t.xy *= Strength;
    return normalize(float3(t.xy + N.zy, abs(t.z) * N.x).zyx);
}
t = Tex.SampleGrad(TexSampler, p.xz, px.xz, py.xz).xyz * 2 - 1; t.xy *= Strength;
return normalize(float3(t.xy + N.xz, abs(t.z) * N.y).xzy);
"""

# Side of the terrain mask in pixels; the terrain is 2016 m across, so a pixel is about 1 m
MASK_SIZE = 2048

# Mask: r = inside the walls, g = citadel, b = Hevsel gardens. Slopes turn to bare rock.
TERRAIN_MASKS = """
float3 mask = Mask.Sample(MaskSampler, Flat.xy / Extent + 0.5).rgb;
// Red is half inside the walls and full on the avenues
float paving = saturate(mask.r * 2) * (1 - mask.g);
float avenue = smoothstep(0.7, 0.8, mask.r);
"""

# Flat is the ground itself; WP is where the view meets the sunken paving. The gradients come from the first.
TERRAIN_BLEND = TERRAIN_MASKS + """
float2 uv = WP.xy / (Tile * 100);
float2 gx = ddx(Flat.xy / (Tile * 100));
float2 gy = ddy(Flat.xy / (Tile * 100));
float grass = max(mask.g, mask.b);
float rock = saturate((0.85 - N.z) * 4);
"""

# The avenues are laid in larger setts than the lanes
TERRAIN_PAVED = "lerp(Paving.SampleGrad(PavingSampler, uv * 2, gx * 2, gy * 2).rgb, Paving.SampleGrad(PavingSampler, uv, gx, gy).rgb AVENUE_GAIN, avenue)"

# Smooth noise from the position alone
TERRAIN_NOISE = """
struct Noise
{
    float at(float2 p) { float3 q = frac(p.xyx * 0.1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
    float smooth(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3 - 2 * f);
        return lerp(lerp(at(i), at(i + float2(1, 0)), f.x), lerp(at(i + float2(0, 1)), at(i + float2(1, 1)), f.x), f.y);
    }
} noise;
float2 metres = Flat.xy / 100;
float tufts = noise.smooth(metres * 0.21);
float cover = noise.smooth(metres * 0.045) * 0.5 + tufts * 0.32 + noise.smooth(metres * 1.1) * 0.18;
"""

TERRAIN_COLOR = TERRAIN_BLEND + TERRAIN_NOISE + """
float3 ground = Ground.SampleGrad(GroundSampler, uv, gx, gy).rgb * GAIN;
// A much larger, blurred sample of the same texture breaks up the repeat over open country.
// A small mip keeps it to soft patches: at full sharpness its clumps show as boulders from the air.
float macro = dot(Ground.SampleLevel(GroundSampler, uv / 23, 5).rgb, 1.0 / 3) * GAIN * 2;
// Spring grass comes up in patches over open country, and bare earth shows through where it is thick
grass = lerp(0.6 * smoothstep(0.47, 0.62, cover), lerp(0.45, 1, smoothstep(0.34, 0.52, cover)), grass);
float3 green = lerp(Grass, float3(0.22, 0.19, 0.09), 0.45 + 0.4 * smoothstep(0.35, 0.75, tufts));
float3 tint = lerp(lerp(Earth, green, grass), Rock, rock);
float3 open = dot(ground, 1.0 / 3) * tint * lerp(1, macro, 0.6) * 2;
// The avenues' basalt is darker as well
float3 stone = PAVED * Stone;
// Trodden earth lies on the paving here and there
stone = lerp(stone, Earth * 0.55, 0.4 * smoothstep(0.48, 0.66, cover));
return lerp(open, stone, paving);
""".replace("PAVED", TERRAIN_PAVED.replace("AVENUE_GAIN", "* 0.5")).replace("GAIN", str(GROUND_GAIN))

TERRAIN_DATA = TERRAIN_BLEND + """
return lerp(Ground.SampleGrad(GroundSampler, uv, gx, gy).rgb, PAVED, paving);
""".replace("PAVED", TERRAIN_PAVED.replace(" AVENUE_GAIN", ""))

# The normal maps are stored as plain data (see texture()), so they are unpacked here
TERRAIN_NORMAL = TERRAIN_DATA.replace("return lerp(", "return normalize(lerp(").replace(", paving);", ", paving) * 2 - 1);")

# Only the paving is sunken; open ground stays as the terrain has it
TERRAIN_DEPTH = STONE_DEPTH.replace("SETUP", TERRAIN_MASKS + """
deep *= paving;
Scale *= avenue < 0.5 ? 2 : 1;
""").replace("HEIGHT", "h = Tex.SampleLevel(TexSampler, p.xy, mip).r;")

assets = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
# The editor subsystem does not exist in a commandlet run; the older library does the same job there
MESH_LIB = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary


def load_or_create(folder, name, cls, factory=None):
    path = f"{folder}/{name}"
    return unreal.load_asset(path) if eal.does_asset_exist(path) else assets.create_asset(name, folder, cls, factory)


# --- Textures ---------------------------------------------------------------
def download(name):
    files = {}
    listing = None
    for key, short in MAPS.items():
        path = os.path.join(CACHE, f"{name}_{short}_1k.jpg")
        if not os.path.exists(path):
            if listing is None:
                listing = fetch_json(f"https://api.polyhaven.com/files/{name}")
            os.makedirs(CACHE, exist_ok=True)
            with fetch(listing[key]["1k"]["jpg"]["url"]) as response:
                data = response.read()
            # Written whole or not at all: a half-written file would be taken for the cached texture next run
            with open(path + ".part", "wb") as f:
                f.write(data)
            os.replace(path + ".part", path)
        files[short] = path
    return files


def fetch(url):
    # Poly Haven refuses Python's default user agent
    return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "newroz-kit"}))


def fetch_json(url):
    with fetch(url) as response:
        return json.load(response)


def texture(name, short):
    asset = f"T_{name}_{short}"
    if eal.does_asset_exist(f"{TEXTURES}/{asset}"):
        return unreal.load_asset(f"{TEXTURES}/{asset}")
    tex = import_texture(download(name)[short], TEXTURES, asset)
    if short != "diff":
        # Read as raw data by the projection nodes: no sRGB and no normal-map unpacking
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    eal.save_loaded_asset(tex)
    return tex


def import_texture(source, folder, asset):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    # The default (Interchange) import keeps the source's full path as the asset's node id, which
    # would commit the home folder of whoever ran this; the plain factory keeps only a file name
    task.set_editor_property("factory", unreal.TextureFactory())
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", asset)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    assets.import_asset_tasks([task])
    tex = unreal.load_asset(f"{folder}/{asset}")
    tex.get_editor_property("asset_import_data").scripted_add_filename(os.path.basename(source), 0, "")
    return tex


# --- Terrain mask -----------------------------------------------------------
def spans(polygon, y):
    """Where a horizontal line at y is inside the polygon, as (from, to) pairs along x."""
    xs = []
    for (ax, ay), (bx, by) in zip(polygon, polygon[1:] + polygon[:1]):
        if (ay > y) != (by > y):
            xs.append(ax + (bx - ax) * (y - ay) / (by - ay))
    xs.sort()
    return list(zip(xs[::2], xs[1::2]))


def terrain_mask():
    """Paints the plan onto the terrain: red inside the walls and brighter on the avenues, green in the citadel, blue for the Hevsel gardens."""
    project = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    with open(os.path.join(project, "Veri", "harita.json"), encoding="utf-8") as f:
        plan = json.load(f)
    with open(os.path.join(project, "Veri", "arazi.json"), encoding="utf-8") as f:
        terrain = json.load(f)
    extent = (terrain["boyut"] - 1) * terrain["aralikMetre"]
    river = [(p["z"], p["x"]) for p in plan["dicle"]]
    roads = [((r["from"]["x"], r["from"]["z"]), (r["to"]["x"], r["to"]["z"]), r["width"] / 2) for r in plan["yollar"]]

    def on_road(x, z):
        for (ax, az), (bx, bz), half in roads:
            dx, dz = bx - ax, bz - az
            t = max(0, min(1, ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz)))
            if math.hypot(x - ax - dx * t, z - az - dz * t) <= half:
                return True
        return False

    def metres(pixel):
        return (pixel + 0.5) / MASK_SIZE * extent - extent / 2

    def pixels(a, b):
        scale = MASK_SIZE / extent
        return range(max(0, round((a + extent / 2) * scale)), min(MASK_SIZE, round((b + extent / 2) * scale)))

    rows = bytearray()
    for j in range(MASK_SIZE):
        z = metres(j)
        row = bytearray(MASK_SIZE * 3)
        walled = set()
        for channel, polygon in ((0, plan["disSur"]), (1, plan["ickaleAlani"])):
            for a, b in spans(polygon, z):
                for i in pixels(a, b):
                    row[i * 3 + channel] = 255 if channel or on_road(metres(i), z) else 128
                    walled.add(i)
        # The gardens lie on the river terrace east of the city: a band along the west bank, fading out at its edges
        bank = next((ax + (bx - ax) * (z - az) / (bz - az) for (az, ax), (bz, bx) in zip(river, river[1:]) if az <= z < bz), None)
        if bank is not None:
            for i in pixels(bank - 130, bank - 25):
                if i not in walled:
                    x = metres(i)
                    fade = min((x - (bank - 130)) / 30, (bank - 25 - x) / 15, (420 - abs(z)) / 60, 1)
                    row[i * 3 + 2] = round(255 * max(fade, 0))
        rows += b"\x00" + row

    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    os.makedirs(CACHE, exist_ok=True)
    path = os.path.join(CACHE, "terrain_mask.png")
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", MASK_SIZE, MASK_SIZE, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))
    tex = import_texture(path, TEXTURES, "T_TerrainMask")
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    # Past the terrain's edge the mask must read as open ground, not wrap around to the city
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    eal.save_loaded_asset(tex)
    return tex, extent


# --- Materials --------------------------------------------------------------
def expr(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for key, value in props.items():
        e.set_editor_property(key, value)
    return e


def link(source, target, pin):
    mel.connect_material_expressions(source, "", target, pin)


def custom(mat, x, y, code, output, inputs):
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    return expr(mat, unreal.MaterialExpressionCustom, x, y, code=code, output_type=output, inputs=pins)


def stone_depth(mat, code, wp, n, scale, height, depth, extra=None):
    """World position moved into the stone along the view; the flat position itself on low material quality."""
    extra = extra or {}
    node = custom(mat, -2100, 0, code, unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                  ["Tex", "WP", "N", "Scale", "V", "Eye", "Depth", "PixelAngle"] + list(extra))
    # Angle one pixel covers, for the mip level: the width of the view over its pixels
    fov = expr(mat, unreal.MaterialExpressionViewProperty, -2500, 500, property=unreal.MaterialExposedViewProperty.MEVP_TAN_HALF_FIELD_OF_VIEW)
    pixels = expr(mat, unreal.MaterialExpressionViewProperty, -2500, 600, property=unreal.MaterialExposedViewProperty.MEVP_VIEW_SIZE)
    angle = custom(mat, -2300, 550, "return 2 * Tan.x / Size.x;", unreal.CustomMaterialOutputType.CMOT_FLOAT1, ["Tan", "Size"])
    link(fov, angle, "Tan")
    link(pixels, angle, "Size")
    for source, pin in ((height, "Tex"), (wp, "WP"), (n, "N"), (scale, "Scale"), (depth, "Depth"), (angle, "PixelAngle"),
                        (expr(mat, unreal.MaterialExpressionCameraVectorWS, -2500, 300), "V"),
                        (expr(mat, unreal.MaterialExpressionCameraPositionWS, -2500, 400), "Eye")):
        link(source, node, pin)
    for pin, source in extra.items():
        link(source, node, pin)
    switch = expr(mat, unreal.MaterialExpressionQualitySwitch, -1900, 0)
    link(node, switch, "Default")
    link(wp, switch, "Low")
    return switch


def surface_material():
    """World-aligned stone: the kit stretches a few meshes to any size, so UVs cannot carry the texture."""
    mat = load_or_create(MATERIALS, "M_Surface", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    # The projection nodes already return a world-space normal
    mat.set_editor_property("tangent_space_normal", False)

    float3, float4 = unreal.CustomMaterialOutputType.CMOT_FLOAT3, unreal.CustomMaterialOutputType.CMOT_FLOAT4
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -1700, 0)
    n = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1700, 120)
    strength = expr(mat, unreal.MaterialExpressionScalarParameter, -1700, 900, parameter_name="NormalStrength", default_value=1.0)

    def per_metre(name, default, y):
        # Scale that turns centimetres into texture repeats: 1 / (metres * 100)
        metres = expr(mat, unreal.MaterialExpressionScalarParameter, -1900, y, parameter_name=name, default_value=default)
        centimetres = expr(mat, unreal.MaterialExpressionMultiply, -1750, y, const_b=100.0)
        link(metres, centimetres, "A")
        scale = expr(mat, unreal.MaterialExpressionDivide, -1600, y, const_a=1.0)
        link(centimetres, scale, "B")
        return scale

    scale = per_metre("TileMeters", 3.0, 300)

    deep = stone_depth(mat, WALL_DEPTH, wp, n, scale,
                       expr(mat, unreal.MaterialExpressionTextureObjectParameter, -2500, 0, parameter_name="Height",
                            texture=texture(SURFACES["Basalt"][0], "height"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
                       expr(mat, unreal.MaterialExpressionScalarParameter, -2500, 200, parameter_name="DepthCm", default_value=0.0))

    def sample(tex, code, output, y, tile=scale, normal=False, at=wp):
        flat_too = "Flat *" in code
        node = custom(mat, -1100, y, code, output, ["Tex", "WP", "N", "Scale"] + (["Flat"] if flat_too else [])
                      + (["Strength"] if normal else []))
        link(tex, node, "Tex")
        link(at, node, "WP")
        if flat_too:
            link(wp, node, "Flat")
        link(n, node, "N")
        link(tile, node, "Scale")
        if normal:
            link(strength, node, "Strength")
        return node

    def projected(name, y, desktop, phone, output, normal=False):
        tex = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1500, y, parameter_name=name)
        switch = expr(mat, unreal.MaterialExpressionFeatureLevelSwitch, -800, y)
        link(sample(tex, desktop, output, y, normal=normal, at=deep), switch, "Default")
        link(sample(tex, phone, output, y + 150, normal=normal), switch, "ES3_1")
        return tex, switch

    color_tex, color = projected("BaseColor", -400, TRIPLANAR_SAMPLE, PLANAR_SAMPLE, float4)
    _, arm = projected("ARM", 100, TRIPLANAR_SAMPLE, PLANAR_SAMPLE, float4)
    _, normal = projected("Normal", 600, TRIPLANAR_NORMAL, PLANAR_NORMAL, float3, normal=True)

    # Base colour = tint * colour with its saturation pulled toward grey
    rgb = expr(mat, unreal.MaterialExpressionComponentMask, -600, -400, r=True, g=True, b=True, a=False)
    link(color, rgb, "")
    saturation = expr(mat, unreal.MaterialExpressionScalarParameter, -750, -250, parameter_name="Saturation", default_value=1.0)
    grey = expr(mat, unreal.MaterialExpressionOneMinus, -600, -250)
    link(saturation, grey, "")
    desaturated = expr(mat, unreal.MaterialExpressionDesaturation, -450, -400)
    link(rgb, desaturated, "")
    link(grey, desaturated, "Fraction")
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -450, -250, parameter_name="Tint",
                default_value=unreal.LinearColor(1, 1, 1, 1))
    # Every second course takes BandTint when Banding is 1
    band_tint = expr(mat, unreal.MaterialExpressionVectorParameter, -450, -100, parameter_name="BandTint",
                     default_value=unreal.LinearColor(1, 1, 1, 1))
    banding = expr(mat, unreal.MaterialExpressionScalarParameter, -450, 50, parameter_name="Banding", default_value=0.0)
    band_metres = expr(mat, unreal.MaterialExpressionScalarParameter, -450, 150, parameter_name="BandMeters", default_value=0.45)
    banded = custom(mat, -300, -200, "return lerp(Tint, BandTint, Banding * step(0.5, frac(WP.z / (BandMeters * 200))));",
                    float3, ["Tint", "BandTint", "Banding", "BandMeters", "WP"])
    for source, pin in ((tint, "Tint"), (band_tint, "BandTint"), (banding, "Banding"), (band_metres, "BandMeters"), (wp, "WP")):
        link(source, banded, pin)
    tinted = expr(mat, unreal.MaterialExpressionMultiply, -300, -350)
    link(desaturated, tinted, "A")
    link(banded, tinted, "B")

    # A second, much larger sample of the same texture breaks up the repeat along a long wall.
    # It is centred on 1 so it shades the tint up and down without shifting its mean.
    macro = sample(color_tex, PLANAR_SAMPLE, float4, -800, tile=per_metre("MacroMeters", 40.0, -800))
    macro_grey = expr(mat, unreal.MaterialExpressionDesaturation, -800, -800)
    link(macro, macro_grey, "")
    macro_amount = expr(mat, unreal.MaterialExpressionScalarParameter, -800, -650, parameter_name="MacroAmount", default_value=1.2)
    macro_lift = expr(mat, unreal.MaterialExpressionLinearInterpolate, -600, -750, const_a=0.5)
    link(macro_grey, macro_lift, "B")
    link(macro_amount, macro_lift, "Alpha")
    macro_gain = expr(mat, unreal.MaterialExpressionMultiply, -450, -750, const_b=2.0)
    link(macro_lift, macro_gain, "A")
    base = expr(mat, unreal.MaterialExpressionMultiply, -150, -400)
    link(tinted, base, "A")
    link(macro_gain, base, "B")
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # ARM packs ambient occlusion, roughness and metalness into one texture
    for i, prop in enumerate((unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, unreal.MaterialProperty.MP_ROUGHNESS,
                              unreal.MaterialProperty.MP_METALLIC)):
        channel = expr(mat, unreal.MaterialExpressionComponentMask, -600, 100 + 100 * i, r=i == 0, g=i == 1, b=i == 2, a=False)
        link(arm, channel, "")
        mel.connect_material_property(channel, "", prop)
    mel.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def surface(master, name, source, tint, saturation, tile, strength, macro):
    mi = load_or_create(MATERIALS, f"MI_{name}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    for param, short in (("BaseColor", "diff"), ("Normal", "nor"), ("ARM", "arm"), ("Height", "height")):
        mel.set_material_instance_texture_parameter_value(mi, param, texture(source, short))
    mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(*tint, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "Saturation", saturation)
    mel.set_material_instance_scalar_parameter_value(mi, "TileMeters", tile)
    mel.set_material_instance_scalar_parameter_value(mi, "NormalStrength", strength)
    mel.set_material_instance_scalar_parameter_value(mi, "MacroAmount", macro)
    mel.set_material_instance_scalar_parameter_value(mi, "DepthCm", DEPTHS[name])
    if name in BANDS:
        band_tint, metres = BANDS[name]
        mel.set_material_instance_scalar_parameter_value(mi, "Banding", 1.0)
        mel.set_material_instance_vector_parameter_value(mi, "BandTint", unreal.LinearColor(*band_tint, 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "BandMeters", metres)
    eal.save_loaded_asset(mi)
    return mi


def terrain_material():
    mask, extent = terrain_mask()
    mat = load_or_create(MATERIALS, "M_Terrain", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    float3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    wp = expr(mat, unreal.MaterialExpressionWorldPosition, -1500, 0)
    n = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1500, 100)
    shared = {
        "Flat": wp,
        "N": n,
        "Mask": expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1500, 200, parameter_name="Mask", texture=mask,
                     sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
        "Tile": expr(mat, unreal.MaterialExpressionScalarParameter, -1500, 400, parameter_name="TileMeters", default_value=4.0),
        # Width of the terrain in cm, which is what the mask covers
        "Extent": expr(mat, unreal.MaterialExpressionConstant, -1500, 500, r=extent * 100.0),
    }
    tints = {
        name: expr(mat, unreal.MaterialExpressionVectorParameter, -1500, 600 + 150 * i, parameter_name=name,
                   default_value=unreal.LinearColor(*value, 1.0))
        for i, (name, value) in enumerate((("Earth", (0.3, 0.24, 0.16)), ("Grass", (0.1, 0.17, 0.05)),
                                           ("Rock", (0.12, 0.11, 0.1)), ("Stone", (0.3, 0.29, 0.28))))
    }

    tile = expr(mat, unreal.MaterialExpressionMultiply, -2900, 100, const_b=100.0)
    link(shared["Tile"], tile, "A")
    scale = expr(mat, unreal.MaterialExpressionDivide, -2700, 100, const_a=1.0)
    link(tile, scale, "B")
    sunken = stone_depth(mat, TERRAIN_DEPTH, wp, n, scale,
                         expr(mat, unreal.MaterialExpressionTextureObjectParameter, -2500, 0, parameter_name="Paving_height",
                              texture=texture(TERRAIN["Paving"], "height"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
                         expr(mat, unreal.MaterialExpressionScalarParameter, -2500, 200, parameter_name="DepthCm",
                              default_value=DEPTHS["Street"]),
                         {pin: shared[pin] for pin in ("Flat", "Mask", "Extent")})
    at = expr(mat, unreal.MaterialExpressionFeatureLevelSwitch, -1700, 0)
    link(sunken, at, "Default")
    link(wp, at, "ES3_1")
    shared["WP"] = at

    def blend(short, code, y, extra=None):
        inputs = dict(shared, **(extra or {}))
        for layer, source in TERRAIN.items():
            inputs[layer] = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1100, y + 100 * len(inputs),
                                 parameter_name=f"{layer}_{short}", texture=texture(source, short),
                                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if short == "diff"
                                 else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        node = custom(mat, -700, y, code, float3, list(inputs))
        for pin, source in inputs.items():
            link(source, node, pin)
        return node

    mel.connect_material_property(blend("diff", TERRAIN_COLOR, -600, tints), "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Phones keep the colour blend only: flat normal and constant roughness
    def desktop_only(node, fallback, y):
        switch = expr(mat, unreal.MaterialExpressionFeatureLevelSwitch, -400, y)
        link(node, switch, "Default")
        link(fallback, switch, "ES3_1")
        return switch

    up = expr(mat, unreal.MaterialExpressionConstant3Vector, -700, 250, constant=unreal.LinearColor(0, 0, 1, 1))
    mel.connect_material_property(desktop_only(blend("nor", TERRAIN_NORMAL, 400), up, 300), "", unreal.MaterialProperty.MP_NORMAL)
    arm = desktop_only(blend("arm", TERRAIN_DATA, 1400), expr(mat, unreal.MaterialExpressionConstant3Vector, -700, 1300,
                                                               constant=unreal.LinearColor(1, 0.9, 0, 1)), 1400)
    for i, prop in enumerate((unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, unreal.MaterialProperty.MP_ROUGHNESS)):
        channel = expr(mat, unreal.MaterialExpressionComponentMask, -200, 1400 + 100 * i, r=i == 0, g=i == 1, b=False, a=False)
        link(arm, channel, "")
        mel.connect_material_property(channel, "", prop)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def flat_material():
    mat = load_or_create(MATERIALS, "M_Flat", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    color = expr(mat, unreal.MaterialExpressionVectorParameter, -500, 0, parameter_name="Color",
                 default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for i, (name, default, prop) in enumerate((("Roughness", 0.8, unreal.MaterialProperty.MP_ROUGHNESS),
                                               ("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC))):
        scalar = expr(mat, unreal.MaterialExpressionScalarParameter, -500, 200 + 100 * i, parameter_name=name, default_value=default)
        mel.connect_material_property(scalar, "", prop)
    glow = expr(mat, unreal.MaterialExpressionScalarParameter, -500, 400, parameter_name="Glow", default_value=0.0)
    emissive = expr(mat, unreal.MaterialExpressionMultiply, -300, 350)
    link(color, emissive, "A")
    link(glow, emissive, "B")
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def flat(master, name, color, roughness, metallic, glow):
    mi = load_or_create(MATERIALS, f"MI_{name}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*color, 1.0))
    for param, value in (("Roughness", roughness), ("Metallic", metallic), ("Glow", glow)):
        mel.set_material_instance_scalar_parameter_value(mi, param, value)
    eal.save_loaded_asset(mi)
    return mi


# Patterns are drawn from the part's own texture coordinates, so they follow it however its building is turned,
# and need no texture.
# A woven floor: bands of diamonds, zigzags and plain stripes in madder red, indigo, cream and ochre.
KILIM = """
float v = UV.y * 14.0;
float row = fmod(floor(v), 4.0);
float f = frac(v);
float3 red = float3(0.42, 0.065, 0.055), ink = float3(0.03, 0.05, 0.14), cream = float3(0.62, 0.5, 0.34), ochre = float3(0.5, 0.27, 0.06);
float edge = min(min(UV.x, 1.0 - UV.x), min(UV.y, 1.0 - UV.y));
if (edge < 0.03) return ink;
if (row < 0.5) { float d = abs(frac(UV.x * 9.0 + 0.5) - 0.5) * 2.0 + abs(f - 0.5) * 2.0; return d < 0.55 ? cream : (d < 0.8 ? ink : red); }
if (row < 1.5) return (f < 0.14 || f > 0.86) ? ink : red;
if (row < 2.5) { float z = abs(frac(UV.x * 12.0) - 0.5) * 2.0; return abs(f - z) < 0.2 ? ochre : ink; }
return (f < 0.14 || f > 0.86) ? cream : red;
"""


# Market awnings: broad stripes of the stall's colour and undyed canvas
AWNING = """
return frac(UV.x * 6.0) < 0.5 ? Color : lerp(Color, float3(0.72, 0.64, 0.5), 0.9);
"""

# A window: a wooden frame, a cross of glazing bars and dark glass
WINDOW = """
float edge = min(min(UV.x, 1.0 - UV.x), min(UV.y, 1.0 - UV.y));
float bars = min(abs(UV.x - 0.5), abs(UV.y - 0.5));
float3 wood = float3(0.16, 0.1, 0.055);
return (edge < 0.09 || bars < 0.03) ? wood : lerp(float3(0.012, 0.014, 0.02), float3(0.035, 0.045, 0.06), UV.y);
"""

# A dome or a minaret cap sheathed in lead: sheets run from the foot to the crown and are rolled together
# along raised seams, and the metal weathers unevenly. Local is the part's own vertex position, since the
# kit's box-projected texture coordinates do not run around a dome.
LEAD = """
float turn = atan2(Local.y, Local.x) / 6.2831853;
float sheet = frac(turn * 16.0);
float seam = smoothstep(0.42, 0.5, abs(sheet - 0.5));
float worn = 0.5 + 0.5 * sin(floor(turn * 16.0 + 8.0) * 12.9898);
float3 lead = lerp(float3(0.13, 0.145, 0.16), float3(0.2, 0.215, 0.23), worn);
return lerp(lead, float3(0.07, 0.078, 0.088), seam);
"""

# A lime-washed wall: the wash has gone patchy, rain has drawn streaks down from the roof line and the foot
# of the wall is damp. An even plaster texture left such a house a flat tan box. WP is the world position,
# so patches run across a wall whatever its size; Local gives the height on the part itself.
PLASTER = """
float3 p = WP * 0.01;
float patch = 0.5 + 0.5 * sin(p.x * 0.9 + 1.7 * sin(p.z * 1.3 + p.y * 0.6)) * sin(p.y * 0.8 + 2.1 * sin(p.z * 0.7 + p.x * 0.5));
float up = saturate(Local.z / 100.0 + 0.5);
float run = pow(0.5 + 0.5 * sin((p.x + p.y) * 2.9 + 1.3 * sin((p.x - p.y) * 0.7)), 6.0);
float streak = run * smoothstep(0.35, 1.0, up) * 0.35;
float damp = smoothstep(0.4, 0.05, up) * 0.4;
return float3(0.36, 0.265, 0.145) * (0.7 + 0.45 * patch) * (1.0 - streak) * (1.0 - damp);
"""

# Surface: (pattern, tint the pattern reads as Color or None, roughness, metallic)
PATTERNS = {
    "Plaster": (PLASTER, None, 0.92, 0.0),
    "Kilim": (KILIM, None, 0.95, 0.0),
    "Window": (WINDOW, None, 0.35, 0.0),
    "Lead": (LEAD, None, 0.6, 0.5),
    "Awning0": (AWNING, (0.55, 0.08, 0.06), 0.9, 0.0),
    "Awning1": (AWNING, (0.1, 0.3, 0.12), 0.9, 0.0),
    "Awning2": (AWNING, (0.75, 0.55, 0.12), 0.9, 0.0),
    "Awning3": (AWNING, (0.1, 0.2, 0.4), 0.9, 0.0),
}


def pattern_material(name, code, roughness, metallic, tinted):
    mat = load_or_create(MATERIALS, name, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    # A pattern reads whichever of these it names
    sources = {"UV": unreal.MaterialExpressionTextureCoordinate, "Local": unreal.MaterialExpressionLocalPosition,
               "WP": unreal.MaterialExpressionWorldPosition}
    used = [name for name in sources if f"{name}." in code or f"{name} " in code]
    drawn = custom(mat, -450, 0, code, unreal.CustomMaterialOutputType.CMOT_FLOAT3, used + (["Color"] if tinted else []))
    for row, name in enumerate(used):
        link(expr(mat, sources[name], -700, -150 * row), drawn, name)
    if tinted:
        color = expr(mat, unreal.MaterialExpressionVectorParameter, -700, 150, parameter_name="Color",
                     default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
        link(color, drawn, "Color")
    mel.connect_material_property(drawn, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(mat, unreal.MaterialExpressionConstant, -450, 300, r=roughness)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if metallic:
        metal = expr(mat, unreal.MaterialExpressionConstant, -450, 400, r=metallic)
        mel.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def pattern(master, name, tint):
    # The instance keeps its name and place, so the map's references to it stay valid
    mi = load_or_create(MATERIALS, f"MI_{name}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, master)
    mel.clear_all_material_instance_parameters(mi)
    if tint:
        mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*tint, 1.0))
    mel.update_material_instance(mi)
    # Asked for outright: changing the parent alone does not mark the instance as changed
    eal.save_loaded_asset(mi, False)
    return mi


def pattern_materials():
    masters = {}
    for name, (code, tint, roughness, metallic) in PATTERNS.items():
        # Each pattern is its own master; the four awnings share one
        key = "Awning" if code is AWNING else name
        if key not in masters:
            masters[key] = pattern_material(f"M_{key}", code, roughness, metallic, tint is not None)
        pattern(masters[key], name, tint)


def leaf_material():
    """Foliage whose green differs from instance to instance, so a row of trees is not one flat colour."""
    mat = load_or_create(MATERIALS, "M_Leaf", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    light = expr(mat, unreal.MaterialExpressionVectorParameter, -700, 0, parameter_name="Light",
                 default_value=unreal.LinearColor(*LEAF[0], 1))
    dark = expr(mat, unreal.MaterialExpressionVectorParameter, -700, 200, parameter_name="Dark",
                default_value=unreal.LinearColor(*LEAF[1], 1))
    pick = expr(mat, unreal.MaterialExpressionPerInstanceRandom, -700, 400)
    color = expr(mat, unreal.MaterialExpressionLinearInterpolate, -400, 100)
    link(light, color, "A")
    link(dark, color, "B")
    link(pick, color, "Alpha")
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = expr(mat, unreal.MaterialExpressionConstant, -400, 400, r=0.85)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    mi = load_or_create(MATERIALS, "MI_Leaf", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, mat)
    eal.save_loaded_asset(mi)
    return mi


# --- Kit meshes -------------------------------------------------------------
def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


class Mesh:
    """Triangles in centimetres. Vertices shared between triangles shade smooth; separate ones leave a hard edge."""

    def __init__(self):
        self.points = []
        self.triangles = []

    def vertex(self, point):
        self.points.append(tuple(float(c) for c in point))
        return len(self.points) - 1

    def triangle(self, a, b, c, outward):
        """Adds a triangle that faces `outward`."""
        normal = cross(sub(self.points[b], self.points[a]), sub(self.points[c], self.points[a]))
        # Unreal's front face has (b - a) x (c - a) pointing into the surface
        self.triangles.append(((a, c, b) if dot(normal, outward) > 0 else (a, b, c), outward))

    def flat(self, corners, outward):
        """A flat fan with its own vertices."""
        ids = [self.vertex(p) for p in corners]
        for i in range(1, len(ids) - 1):
            self.triangle(ids[0], ids[i], ids[i + 1], outward)

    def strip(self, first, second, outward_of):
        """Quads between two rows of points, smooth along the rows. outward_of(i) gives quad i's facing."""
        a = [self.vertex(p) for p in first]
        b = [self.vertex(p) for p in second]
        for i in range(len(a) - 1):
            self.triangle(a[i], a[i + 1], b[i + 1], outward_of(i))
            self.triangle(a[i], b[i + 1], b[i], outward_of(i))


# Must match SurPart::ArchRise in Source/Newroz/SurKit.h
ARCH_RISE = 0.625


def arch_head(steps=8):
    """The two spandrels over a pointed opening, 1 m wide and deep, ARCH_RISE tall, standing on z = 0.

    The profile is the web version's: each half a quadratic curve from the springing point to the crown.
    """
    mesh = Mesh()
    top = 100.0 * ARCH_RISE
    for side in (-1, 1):
        spring, control, crown = (side * 50.0, 0.0), (side * 50.0, top - 10.0), (0.0, top)
        curve = []
        for i in range(steps + 1):
            t = i / steps
            curve.append(tuple((1 - t) ** 2 * s + 2 * (1 - t) * t * c + t * t * k for s, c, k in zip(spring, control, crown)))
        for y in (-50.0, 50.0):
            corner = (side * 50.0, y, top)
            for i in range(steps):
                mesh.flat([corner, (curve[i][0], y, curve[i][1]), (curve[i + 1][0], y, curve[i + 1][1])], (0, y, 0))

        def into_opening(i):
            # Perpendicular to the curve, on the side of the opening (below and toward the middle)
            dx, dz = curve[i + 1][0] - curve[i][0], curve[i + 1][1] - curve[i][1]
            return (-side * dz, 0, side * dx)

        mesh.strip([(x, -50.0, z) for x, z in curve], [(x, 50.0, z) for x, z in curve], into_opening)
    mesh.flat([(-50, -50, top), (50, -50, top), (50, 50, top), (-50, 50, top)], (0, 0, 1))
    return mesh


def pyramid():
    """Square pyramid, 1 m along each base edge and 1 m tall, standing on z = 0."""
    mesh = Mesh()
    base = [(-50, -50, 0), (50, -50, 0), (50, 50, 0), (-50, 50, 0)]
    for i in range(4):
        a, b = base[i], base[(i + 1) % 4]
        mesh.flat([a, b, (0, 0, 100)], ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 25))
    mesh.flat(base, (0, 0, -1))
    return mesh


def gable():
    """Pitched roof, 1 m across (x), 1 m along its ridge (y) and 1 m tall, standing on z = 0."""
    mesh = Mesh()
    for side in (-1, 1):
        mesh.flat([(side * 50, -50, 0), (side * 50, 50, 0), (0, 50, 100), (0, -50, 100)], (side * 2, 0, 1))
        mesh.flat([(-50, side * 50, 0), (50, side * 50, 0), (0, side * 50, 100)], (0, side, 0))
    mesh.flat([(-50, -50, 0), (50, -50, 0), (50, 50, 0), (-50, 50, 0)], (0, 0, -1))
    return mesh


def dome(rings=6, segments=20):
    """Hemisphere 1 m across, standing on z = 0. Its vertices are shared, so it shades smooth all over."""
    mesh = Mesh()
    rows = []
    for j in range(rings):
        lat = math.pi / 2 * j / rings
        rows.append([mesh.vertex((50 * math.cos(lat) * math.cos(2 * math.pi * i / segments),
                                  50 * math.cos(lat) * math.sin(2 * math.pi * i / segments), 50 * math.sin(lat)))
                     for i in range(segments)])
    top = mesh.vertex((0, 0, 50))

    def facing(*ids):
        return tuple(sum(mesh.points[i][axis] for i in ids) for axis in range(3))

    for j in range(rings):
        for i in range(segments):
            a, b = rows[j][i], rows[j][(i + 1) % segments]
            if j == rings - 1:
                mesh.triangle(a, b, top, facing(a, b, top))
                continue
            c, d = rows[j + 1][(i + 1) % segments], rows[j + 1][i]
            mesh.triangle(a, b, c, facing(a, b, c))
            mesh.triangle(a, c, d, facing(a, c, d))
    mesh.flat([mesh.points[i] for i in rows[0]], (0, 0, -1))
    return mesh


def value_noise(x, y):
    def corner(cx, cy):
        s = math.sin(cx * 127.1 + cy * 311.7) * 43758.5453
        return s - math.floor(s)
    cx, cy = math.floor(x), math.floor(y)
    fx, fy = x - cx, y - cy
    ux, uy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    low = corner(cx, cy) + (corner(cx + 1, cy) - corner(cx, cy)) * ux
    high = corner(cx, cy + 1) + (corner(cx + 1, cy + 1) - corner(cx, cy + 1)) * ux
    return low + (high - low) * uy


def crown(detail=2):
    """Tree crown about 1 m across, centred on the origin: a ball pushed in and out by noise, as the web version shaped it."""
    t = (1 + math.sqrt(5)) / 2
    points = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t),
              (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    faces = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8),
             (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]

    def unit(p):
        length = math.sqrt(dot(p, p))
        return tuple(c / length for c in p)

    points = [unit(p) for p in points]
    for _ in range(detail):
        halfway = {}

        def middle(a, b):
            key = (min(a, b), max(a, b))
            if key not in halfway:
                points.append(unit(tuple((points[a][i] + points[b][i]) / 2 for i in range(3))))
                halfway[key] = len(points) - 1
            return halfway[key]

        split = []
        for a, b, c in faces:
            ab, bc, ca = middle(a, b), middle(b, c), middle(c, a)
            split += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        faces = split
    mesh = Mesh()
    for x, y, z in points:
        # Two octaves over the ball, between 0.8 and 1.25 of its radius
        bump = 0.8 + (value_noise(x * 2 + 5, y * 2 + z * 2) * 0.65 + value_noise(x * 4 + 10, y * 4 + z * 4) * 0.35) * 0.45
        mesh.vertex((50 * x * bump, 50 * y * bump, 50 * z * bump))
    for a, b, c in faces:
        mesh.triangle(a, b, c, tuple(sum(mesh.points[i][axis] for i in (a, b, c)) for axis in range(3)))
    return mesh


def static_mesh(name, mesh, material):
    asset = load_or_create(MESHES, name, unreal.StaticMesh)
    asset.set_editor_property("static_materials", [unreal.StaticMaterial(material_interface=material, material_slot_name="Surface")])
    description = unreal.StaticMesh.create_static_mesh_description(asset)
    group = description.create_polygon_group()
    description.set_polygon_group_material_slot_name(group, "Surface")
    vertices = []
    for point in mesh.points:
        vertex = description.create_vertex()
        description.set_vertex_position(vertex, unreal.Vector(*point))
        vertices.append(vertex)
    for corners, outward in mesh.triangles:
        # UVs are only a fallback (the kit surfaces are world-aligned): metres on the plane the face looks along
        axis = max(range(3), key=lambda i: abs(outward[i]))
        u, v = [i for i in range(3) if i != axis]
        instances = []
        for corner in corners:
            instance = description.create_vertex_instance(vertices[corner])
            description.set_vertex_instance_uv(instance, unreal.Vector2D(mesh.points[corner][u] / 100, mesh.points[corner][v] / 100), 0)
            instances.append(instance)
        description.create_triangle(group, instances)
    asset.build_from_static_mesh_descriptions([description], False, False)
    # No baked lighting in this project, so the second UV channel would be dead weight
    settings = MESH_LIB.get_lod_build_settings(asset, 0)
    settings.set_editor_property("generate_lightmap_u_vs", False)
    MESH_LIB.set_lod_build_settings(asset, 0, settings)
    eal.save_loaded_asset(asset)
    return asset


def main():
    master = surface_material()
    surfaces = {name: surface(master, name, *spec) for name, spec in SURFACES.items()}
    flat_master = flat_material()
    for name, spec in FLATS.items():
        flat(flat_master, name, *spec)
    pattern_materials()
    terrain_material()
    static_mesh("SM_ArchHead", arch_head(), surfaces["Basalt"])
    static_mesh("SM_Pyramid", pyramid(), surfaces["DarkBasalt"])
    static_mesh("SM_Gable", gable(), surfaces["DarkBasalt"])
    static_mesh("SM_Dome", dome(), surfaces["Basalt"])
    static_mesh("SM_Crown", crown(), leaf_material())
    unreal.log("Newroz: building kit is ready.")


main()
