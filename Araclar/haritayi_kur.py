"""
Sur İçi taslak haritasını (blockout) Veri/harita.json'dan kurar.

Editörde: Tools → Execute Python Script → bu dosya.
Komut satırından:
  UnrealEditor-Cmd.exe Newroz.uproject -ExecutePythonScript="Araclar/haritayi_kur.py" -unattended -nosplash

Harita /Game/Haritalar/SurIci olarak kaydedilir. Rerunning replaces only the actors this script made.
Web sürümünün ölçüleri kullanılır: sur 12 m yüksek, 3,2 m kalın; burçlar 15-19 m.
Koordinat: Unreal X = x * 100, Y = z * 100, Z = y * 100 (cm).
"""
import json
import math
import os

import unreal

HARITA = "/Game/Haritalar/SurIci"
MALZEME_KLASORU = "/Game/Malzemeler/Taslak"

PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
with open(os.path.join(PROJE, "Veri", "harita.json"), encoding="utf-8") as f:
    H = json.load(f)
with open(os.path.join(PROJE, "Veri", "hikaye.json"), encoding="utf-8") as f:
    HIKAYE = json.load(f)

SUR_Y, SUR_K = 12.0, 3.2          # sur yüksekliği ve kalınlığı (m)
KAPI_G = H["kapiGenisligi"]       # kapı boşluğu (m)

KUP = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
SILINDIR = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")

# Türkçe ve Kurmancî harfli etiket yazı tipi (Araclar/yazitipi_kur.py üretir). Yoksa motorun yazı tipi kalır; ş, ı, ê görünmez.
ETIKET_YAZITIPI = unreal.load_asset("/Game/Arayuz/Yazitipleri/Font_NotoSans_Etiket")

aktorler = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
seviye = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
varliklar = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary


def cm(x, z, y=0.0):
    return unreal.Vector(x * 100.0, z * 100.0, y * 100.0)


# --- Malzemeler: tek renk parametreli ana malzeme ve renk örnekleri ---------
def ana_malzeme():
    yol = f"{MALZEME_KLASORU}/M_TaslakRenk"
    if unreal.EditorAssetLibrary.does_asset_exist(yol):
        return unreal.load_asset(yol)
    m = varliklar.create_asset("M_TaslakRenk", MALZEME_KLASORU, unreal.Material, unreal.MaterialFactoryNew())
    renk = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -400, 0)
    renk.set_editor_property("parameter_name", "Renk")
    renk.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1))
    puruz = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -400, 200)
    puruz.set_editor_property("parameter_name", "Puruz")
    puruz.set_editor_property("default_value", 0.85)
    mel.connect_material_property(renk, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(puruz, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    unreal.EditorAssetLibrary.save_loaded_asset(m)
    return m


def renk_ornegi(ad, r, g, b, puruz=0.85):
    yol = f"{MALZEME_KLASORU}/MI_{ad}"
    if unreal.EditorAssetLibrary.does_asset_exist(yol):
        return unreal.load_asset(yol)
    mi = varliklar.create_asset(f"MI_{ad}", MALZEME_KLASORU, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ANA)
    mel.set_material_instance_vector_parameter_value(mi, "Renk", unreal.LinearColor(r, g, b, 1))
    mel.set_material_instance_scalar_parameter_value(mi, "Puruz", puruz)
    unreal.EditorAssetLibrary.save_loaded_asset(mi)
    return mi


ANA = ana_malzeme()
BAZALT = renk_ornegi("Bazalt", 0.045, 0.042, 0.04)
SU = renk_ornegi("Su", 0.03, 0.12, 0.16, 0.1)


# --- Yardımcılar -------------------------------------------------------------
def mesh_aktor(mesh, konum, rot=unreal.Rotator(0, 0, 0)):
    # spawn_actor_from_object returns None when run headless (-run=pythonscript)
    a = aktorler.spawn_actor_from_class(unreal.StaticMeshActor, konum, rot)
    a.static_mesh_component.set_static_mesh(mesh)
    return a


def kutu(ad, klasor, merkez, boyut_m, yaw=0.0, malzeme=BAZALT):
    a = mesh_aktor(KUP, merkez, unreal.Rotator(0, 0, yaw))
    a.set_actor_label(ad)
    a.set_folder_path(klasor)
    a.set_actor_scale3d(unreal.Vector(*boyut_m))  # küp 1 m, ölçek = metre
    a.static_mesh_component.set_material(0, malzeme)
    return a


def duvar(ad, klasor, ax, az, bx, bz, yukseklik=SUR_Y, kalinlik=SUR_K, malzeme=BAZALT, taban=0.0):
    dx, dz = bx - ax, bz - az
    boy = math.hypot(dx, dz)
    if boy < 0.5:
        return
    yaw = math.degrees(math.atan2(dz, dx))
    kutu(ad, klasor, cm((ax + bx) / 2, (az + bz) / 2, taban + yukseklik / 2), (boy, kalinlik, yukseklik), yaw, malzeme)


def etiket(ad, x, z, y, metin, klasor="Yerler"):
    t = aktorler.spawn_actor_from_class(unreal.TextRenderActor, cm(x, z, y), unreal.Rotator(0, 0, 0))
    t.set_actor_label(f"Etiket_{ad}")
    t.set_folder_path(klasor)
    yazi = t.text_render
    yazi.set_editor_property("text", metin)
    yazi.set_editor_property("world_size", 220.0)
    yazi.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
    yazi.set_editor_property("text_render_color", unreal.Color(255, 210, 80, 255))
    if ETIKET_YAZITIPI:
        yazi.set_font(ETIKET_YAZITIPI)
    yazi.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    return t


# --- Rebuild what this script owns -------------------------------------------
# Actors this script spawns carry KURULAN, so a rerun replaces only those and keeps what was
# added by hand or by other scripts (Landscape, water, crowd spawners).
KURULAN = "haritayi_kur"


# What the script made before it tagged its actors: everything in these folders, and the player start
ESKI_KLASORLER = {"Sur", "Isik", "Arazi", "Yollar", "Dicle", "Hevsel", "Yerler"}


def bizim(a):
    return a.actor_has_tag(KURULAN)


def eski(a):
    return str(a.get_folder_path()).split("/")[0] in ESKI_KLASORLER or a.get_actor_label() == "OyuncuBaslangici"


# The kit is loaded before the level is touched: a missing mesh or surface would build a city without
# it, and stopping half-way would leave a cleared level open in the editor for the next save to write
parts = {"Cube": KUP, "Cylinder": SILINDIR, "Cone": unreal.load_asset("/Engine/BasicShapes/Cone.Cone"),
         "Sphere": unreal.load_asset("/Engine/BasicShapes/Sphere.Sphere")}
parts.update({name: unreal.load_asset(f"/Game/Modeller/Kit/SM_{name}") for name in ("ArchHead", "Pyramid", "Dome", "Gable", "Crown")})
# Every surface build_kit.py made, by the name the builders ask for
surfaces = {os.path.basename(s).split(".")[0][3:]: unreal.load_asset(s)
            for s in unreal.EditorAssetLibrary.list_assets("/Game/Malzemeler", recursive=False) if "/MI_" in s}
eksik = sorted(ad for ad, varlik in {**parts, **surfaces, "M_Terrain": unreal.load_asset("/Game/Malzemeler/M_Terrain")}.items() if not varlik)
if eksik or not surfaces:
    raise RuntimeError(f"Kit meshes or surfaces missing: {', '.join(eksik) or 'no MI_ surface at all'}. "
                       "Run Araclar/build_kit.py first; the map is not touched.")

if unreal.EditorAssetLibrary.does_asset_exist(HARITA):
    seviye.load_level(HARITA)
    mevcut = aktorler.get_all_level_actors()
    # A map from before the tag existed is recognised by where the old script filed its actors
    etiketli = any(bizim(a) for a in mevcut)
    for a in mevcut:
        if bizim(a) or (not etiketli and eski(a)):
            aktorler.destroy_actor(a)
else:
    seviye.new_level(HARITA)
korunan = set(a.get_path_name() for a in aktorler.get_all_level_actors())

# Işık ve gökyüzü: güneş, atmosfer, gökyüzü ışığı, sis, bulutlar
gunes = aktorler.spawn_actor_from_class(unreal.DirectionalLight, cm(0, 0, 30), unreal.Rotator(0, -38, 135))
gunes.set_actor_label("Gunes")
gunes.set_folder_path("Isik")
gunes.light_component.set_editor_property("atmosphere_sun_light", True)
gunes.light_component.set_editor_property("intensity", 10.0)
for sinif, ad in ((unreal.SkyAtmosphere, "Gokyuzu"), (unreal.SkyLight, "GokIsigi"), (unreal.ExponentialHeightFog, "Sis"), (unreal.VolumetricCloud, "Bulutlar")):
    a = aktorler.spawn_actor_from_class(sinif, cm(0, 0, 0))
    a.set_actor_label(ad)
    a.set_folder_path("Isik")
gok = [a for a in aktorler.get_all_level_actors() if isinstance(a, unreal.SkyLight)][0]
gok.light_component.set_editor_property("real_time_capture", True)
gok.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)

# Terrain: the heightmap becomes a Landscape, with the mound, the slope down to Hevsel and the river bed.
# A sample spans the stored height range in 65536 steps, and a Landscape moves 1/128 cm per step and scale unit.
with open(os.path.join(PROJE, "Veri", "arazi.json"), encoding="utf-8") as f:
    ARAZI = json.load(f)
en_alcak, en_yuksek = ARAZI["yukseklikAraligiMetre"]
arazi = unreal.SurTerrain.import_heightmap(
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), os.path.join(PROJE, "Veri", ARAZI["dosya"]),
    ARAZI["boyut"], 2, ARAZI["aralikMetre"] * 100.0, (en_yuksek - en_alcak) * 100.0 * 128.0 / 65536.0,
    (en_alcak + en_yuksek) / 2 * 100.0, unreal.load_asset("/Game/Malzemeler/M_Terrain"))
arazi.set_actor_label("Arazi")
arazi.set_folder_path("Arazi")

# Walls: one SurWalls actor lays out the outer wall, its towers and gates and the citadel wall
# from the plan, as instances of the building kit that Araclar/build_kit.py makes
plan = unreal.SurPlan()
plan.set_editor_property("outer_wall", [unreal.Vector2D(x, z) for x, z in H["disSur"]])
plan.set_editor_property("major_towers", H["buyukBurclar"])
plan.set_editor_property("gate_edges", [k["edge"] for k in H["kapilar"]])
plan.set_editor_property("gate_width", KAPI_G)
# How each gate is built: the keys of "yapi" in Veri/harita.json and the FSurGate field each one fills
KAPI_YAPISI = {"gecit": "passages", "govdeGenislik": "block_width", "yukseklik": "height", "kemerGenislik": "arch_width",
               "kemerYukseklik": "arch_height", "burcYaricap": "bastion_radius", "burcYukseklik": "bastion_height",
               "burcCikinti": "bastion_offset", "pilastr": "pilasters", "kabartma": "reliefs"}
YONLER = {"dogu": (1, 0), "bati": (-1, 0), "kuzey": (0, -1), "guney": (0, 1)}
gates = []
for k in H["kapilar"]:
    gate = unreal.SurGate()
    yapi = k.get("yapi", {})
    for anahtar, alan in KAPI_YAPISI.items():
        if anahtar in yapi:
            gate.set_editor_property(alan, yapi[anahtar])
    if "kitabeliBurc" in yapi:
        gate.set_editor_property("inscribed_bastion", unreal.Vector2D(*YONLER[yapi["kitabeliBurc"]]))
    gates.append(gate)
plan.set_editor_property("gates", gates)
plan.set_editor_property("citadel_wall", [unreal.Vector2D(x, z) for x, z in H["ickaleSuru"]])
plan.set_editor_property("citadel_gate", unreal.Vector2D(H["ickaleKapisi"]["x"], H["ickaleKapisi"]["z"]))
plan.set_editor_property("citadel_area", [unreal.Vector2D(x, z) for x, z in H["ickaleAlani"]])
plan.set_editor_property("mound_height", H["hoyuk"]["h"])
roads = []
for r in H["yollar"]:
    road = unreal.SurRoad()
    road.set_editor_property("from", unreal.Vector2D(r["from"]["x"], r["from"]["z"]))
    road.set_editor_property("to", unreal.Vector2D(r["to"]["x"], r["to"]["z"]))
    road.set_editor_property("width", r["width"])
    roads.append(road)
plan.set_editor_property("roads", roads)
plan.set_editor_property("places", {ad: unreal.Vector2D(p["x"], p["z"]) for ad, p in H["yerler"].items()})
kit = unreal.SurKitSettings()
kit.set_editor_property("parts", parts)
kit.set_editor_property("materials", surfaces)
walls = aktorler.spawn_actor_from_class(unreal.SurWalls, cm(0, 0, 0))
walls.set_actor_label("SurWalls")
walls.set_folder_path("Sur")
walls.set_editor_property("plan", plan)
# The wall tops are walked on, so the merlons up there must block too
kit.set_editor_property("solid_below", 100.0)
walls.set_editor_property("kit", kit)
walls.rebuild()
kit.set_editor_property("solid_below", 3.5)
# Inside the walls: monuments, houses, stalls and lamps, from the same plan and kit
city = aktorler.spawn_actor_from_class(unreal.SurCity, cm(0, 0, 0))
city.set_actor_label("SurCity")
city.set_folder_path("Sur")
city.set_editor_property("plan", plan)
city.set_editor_property("kit", kit)
city.rebuild()
for k in H["kapilar"]:
    etiket(k["id"], k["konum"]["x"], k["konum"]["z"], SUR_Y + 6, k["name"], "Sur/Kapilar")
etiket("ickaleKapi", H["ickaleKapisi"]["x"], H["ickaleKapisi"]["z"], 14, "İçkale Kapısı")

# Dicle: a strip of water at river level, a piece every 8 points. Wider than the channel so the banks cut its edge.
d = H["dicle"]
for i in range(0, len(d) - 8, 8):
    a, b = d[i], d[i + 8]
    duvar(f"Dicle_{i:03d}", "Dicle", a["x"], a["z"], b["x"], b["z"], 0.1, 60.0, SU, H["suSeviyesi"])

# Place names; the gates already carry theirs, above the arch
kapi_etiketleri = {k["id"] for k in H["kapilar"]} | {"ickaleKapi"}
for yer in HIKAYE["yerler"]:
    if yer["id"] in kapi_etiketleri:
        continue
    p = yer["pos"]
    etiket(yer["id"], p["x"], p["z"], p.get("y", 0) + 6, yer["name"])

# Oyuncu başlangıcı: Dört Yol (Gazi Caddesi ile Melik Ahmet Caddesi'nin kesiştiği yer)
dy = H["yerler"]["dortYol"]
# Dört Yol'un 15 m güneyinde, kuzeye (Dağ Kapı'ya) bakarak başla
bas = aktorler.spawn_actor_from_class(unreal.PlayerStart, cm(dy["x"], dy["z"] + 15, 1.2), unreal.Rotator(0, 0, -90))
bas.set_actor_label("OyuncuBaslangici")

for a in aktorler.get_all_level_actors():
    if a.get_path_name() not in korunan:
        a.set_editor_property("tags", list(a.tags) + [KURULAN])

if seviye.save_current_level():
    unreal.log("Newroz: SurIci haritası kuruldu ve kaydedildi.")
else:
    # Raised, not only logged: an unattended run must not end as a success
    raise RuntimeError("Newroz: SurIci could not be saved (read-only or locked file?); the map on disk is unchanged.")
