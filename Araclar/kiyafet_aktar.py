"""
Araclar/kiyafet_parcalari.py'nin kurduğu kıyafet parçalarını /Game/Karakterler/Kiyafetler altına aktarır (#90):
ortak dokular, tek ana malzeme ve desen başına bir malzeme örneği, parça başına bir model. Modeller halkın hazır
iskeletine bağlanır; her birine uzakta ve telefonda kullanılacak daha az üçgenli hâlleri (LOD) eklenir.

Renkler malzemede durmaz: her parça üç rengini Custom Primitive Data'dan (0-2, 4-6, 8-10) alır, Source/Newroz/Kiyafet.cpp
bunları Veri/kiyafetler.json'dan okuyup yazar. Böylece binlerce renk seçeneği için tek malzeme yeter.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/kiyafet_aktar.py" -unattended -nosplash -AllowCommandletRendering
"""
import glob
import os

import unreal

PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
KAYNAK = os.path.join(PROJE, "Kaynaklar", "Modeller")
KOK = "/Game/Karakterler/Kiyafetler"
mel = unreal.MaterialEditingLibrary
varlik = unreal.EditorAssetLibrary
araclar = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
RENKLER = (("Renk1", 0, (0.35, 0.28, 0.20)), ("Renk2", 4, (0.10, 0.09, 0.08)), ("Renk3", 8, (0.60, 0.45, 0.18)))

# Desen: (doku, yüzey dokusu, bir desende kaç dokuma tekrarı, öbür ayarlar)
DESENLER = {
    "Duz": ("Duz", "Kumas", 7, {}),
    "Astar": ("Duz", "Kumas", 7, {"Astar": 1.0}),
    "Yollu": ("Yollu", "Kumas", 2, {}),
    "Pusi": ("Pusi", "Kumas", 5, {}),
    "Cemedani": ("Cemedani", "Kumas", 4, {}),
    "Kusak": ("Kusak", "Kumas", 5, {}),
    "Cicek": ("Cicek", "Kumas", 7, {}),
    "Kadife": ("Kadife", "Kumas", 9, {"Yansima": 0.30, "Puruz": 0.70}),
    "Isleme": ("Isleme", "Kumas", 3, {}),
    "Corap": ("Corap", "Kumas", 3, {}),
    "Deri": ("Deri", "Deri", 1, {"Yansima": 0.35, "Puruz": 0.58}),
    "Kosele": ("Deri", "Deri", 1, {"Koyu": 0.24, "TekRenk": 1.0, "Yansima": 0.25, "Puruz": 0.72}),
    "Altin": ("Duz", "Kumas", 1, {"SabitRenk": (0.60, 0.33, 0.075, 1.0), "Metal": 1.0, "Puruz": 0.36, "Yansima": 0.5, "Koyu": 1.0}),
    "Sac": ("Duz", "Kumas", 1, {"SabitRenk": (0.020, 0.012, 0.008, 1.0), "Puruz": 0.62, "Yansima": 0.35, "Koyu": 1.0}),
    "Sacak": ("Sacak", "Kumas", 2, {}),
}

if varlik.does_directory_exist(KOK):
    varlik.delete_directory(KOK)


# ---------------------------------------------------------------- dokular
gorevler = []
for yol in sorted(glob.glob(os.path.join(KAYNAK, "kiyafet", "T_*.png"))):
    g = unreal.AssetImportTask()
    g.filename, g.destination_path, g.automated, g.replace_existing, g.save = yol, KOK + "/Dokular", True, True, False
    gorevler.append(g)
araclar.import_asset_tasks(gorevler)
for yol in varlik.list_assets(KOK + "/Dokular"):
    d = unreal.load_asset(yol)
    d.set_editor_property("srgb", False)
    d.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7 if "Yuzey" in yol else unreal.TextureCompressionSettings.TC_DEFAULT)
    varlik.save_loaded_asset(d, False)


# ---------------------------------------------------------------- malzeme
RENK = """
float3 a = lerp(Renk1, Renk3, Astar);
float3 b = lerp(Renk2, a, saturate(Astar + TekRenk));
float3 c = lerp(Renk3, a, saturate(Astar + TekRenk));
float3 s = lerp(lerp(a, b, Desen.g), c, Desen.b);
s = lerp(s, Sabit.rgb, Sabit.a);
// Yıpranma, iplik ve kıvrım gölgesi
return s * (0.72 + 0.5 * (Desen.r - 0.5) + 0.45 * Yuzey.r) * saturate(Golge * 1.12) * Koyu;
"""
NORMAL = """
float2 xy = (Yuzey.gb * 2.0 - 1.0) * Guc;
return normalize(float3(xy.x, xy.y, sqrt(saturate(1.0 - dot(xy, xy)))));
"""


def dugum(m, sinif, x, y, **ayar):
    d = mel.create_material_expression(m, sinif, x, y)
    for k, v in ayar.items():
        d.set_editor_property(k, v)
    return d


def bagla(a, cikis, b, giris):
    if not mel.connect_material_expressions(a, cikis, b, giris):
        unreal.log_error(f"Newroz: {giris} bağlanamadı")


def ozel(m, kod, tur, x, y, girdiler):
    c = dugum(m, unreal.MaterialExpressionCustom, x, y, code=kod, output_type=tur)
    liste = []
    for ad in girdiler:
        g = unreal.CustomInput()
        g.set_editor_property("input_name", ad)
        liste.append(g)
    c.set_editor_property("inputs", liste)
    for ad, (d, cikis) in girdiler.items():
        bagla(d, cikis, c, ad)
    return c


def ana_malzeme(ad, maskeli):
    m = araclar.create_asset(ad, KOK, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("two_sided", True)
    m.set_editor_property("used_with_skeletal_mesh", True)
    if maskeli:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)

    def sayi(isim, deger, y):
        return dugum(m, unreal.MaterialExpressionScalarParameter, -1200, y, parameter_name=isim, default_value=deger), ""

    def doku(isim, dosya, y, uv=None):
        d = dugum(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, y, parameter_name=isim, texture=unreal.load_asset(f"{KOK}/Dokular/{dosya}"),
                  sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        if uv:
            bagla(uv, "", d, "UVs")
        return d

    desen = doku("Desen", "T_Desen_Sacak" if maskeli else "T_Desen_Duz", -600)
    uv = dugum(m, unreal.MaterialExpressionTextureCoordinate, -1500, -200)
    kat = dugum(m, unreal.MaterialExpressionMultiply, -1100, -250)
    bagla(uv, "", kat, "A")
    bagla(sayi("DokuTekrar", 5.0, -100)[0], "", kat, "B")
    yuzey = doku("Yuzey", "T_Yuzey_Kumas", -300, kat)

    girdi = {"Desen": (desen, "RGB"), "Yuzey": (yuzey, "RGB")}
    for i, (isim, sira, deger) in enumerate(RENKLER):
        girdi[isim] = (dugum(m, unreal.MaterialExpressionVectorParameter, -1200, i * 200 + 100, parameter_name=isim, default_value=unreal.LinearColor(*deger, 1),
                             use_custom_primitive_data=True, primitive_data_index=sira), "")
    sabit = dugum(m, unreal.MaterialExpressionVectorParameter, -1200, 700, parameter_name="SabitRenk", default_value=unreal.LinearColor(0, 0, 0, 0))
    birlestir = dugum(m, unreal.MaterialExpressionAppendVector, -900, 700)
    bagla(sabit, "", birlestir, "A")
    bagla(sabit, "A", birlestir, "B")
    girdi["Sabit"] = (birlestir, "")
    girdi["Golge"] = (dugum(m, unreal.MaterialExpressionVertexColor, -1200, 900), "R")
    girdi["Astar"] = sayi("Astar", 0.0, 1100)
    girdi["TekRenk"] = sayi("TekRenk", 0.0, 1200)
    girdi["Koyu"] = sayi("Koyu", 0.62, 1300)
    renk = ozel(m, RENK, unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, 0, girdi)
    norm = ozel(m, NORMAL, unreal.CustomMaterialOutputType.CMOT_FLOAT3, -500, 400, {"Yuzey": (yuzey, "RGB"), "Guc": sayi("NormalGucu", 1.0, 1400)})
    mel.connect_material_property(renk, "", MP.MP_BASE_COLOR)
    mel.connect_material_property(norm, "", MP.MP_NORMAL)
    mel.connect_material_property(sayi("Puruz", 0.88, 1500)[0], "", MP.MP_ROUGHNESS)
    mel.connect_material_property(sayi("Yansima", 0.18, 1600)[0], "", MP.MP_SPECULAR)
    mel.connect_material_property(sayi("Metal", 0.0, 1700)[0], "", MP.MP_METALLIC)
    if maskeli:
        mel.connect_material_property(desen, "A", MP.MP_OPACITY_MASK)
    mel.recompile_material(m)
    varlik.save_loaded_asset(m, False)
    return m


ana, ana_maskeli = ana_malzeme("M_Kiyafet", False), ana_malzeme("M_KiyafetSacak", True)
ornekler = {"Ten": unreal.load_asset("/Game/Karakterler/HalkKadin/halk_kadin/Materials/MI_Superhero_Female")}
for ad, (desen, yuzey, tekrar, ayar) in DESENLER.items():
    mi = araclar.create_asset(f"MI_{ad}", KOK + "/Malzemeler", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ana_maskeli if ad == "Sacak" else ana)
    mel.set_material_instance_texture_parameter_value(mi, "Desen", unreal.load_asset(f"{KOK}/Dokular/T_Desen_{desen}"))
    mel.set_material_instance_texture_parameter_value(mi, "Yuzey", unreal.load_asset(f"{KOK}/Dokular/T_Yuzey_{yuzey}"))
    mel.set_material_instance_scalar_parameter_value(mi, "DokuTekrar", tekrar)
    for k, v in ayar.items():
        if isinstance(v, tuple):
            mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v))
        else:
            mel.set_material_instance_scalar_parameter_value(mi, k, v)
    mel.update_material_instance(mi)
    varlik.save_loaded_asset(mi, False)
    ornekler[ad] = mi


# ---------------------------------------------------------------- modeller
duzenle = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
for cins, iskelet in (("erkek", "/Game/Karakterler/HalkErkek/halk_erkek/SkeletalMeshes/root_Skeleton"), ("kadin", "/Game/Karakterler/HalkKadin/halk_kadin/SkeletalMeshes/root_Skeleton")):
    hat = unreal.InterchangeGenericAssetsPipeline()
    hat.common_skeletal_meshes_and_animations_properties.set_editor_property("skeleton", unreal.load_asset(iskelet))
    hat.common_meshes_properties.set_editor_property("recompute_normals", False)
    hat.mesh_pipeline.set_editor_property("combine_skeletal_meshes_behavior", unreal.InterchangeCombineSkeletalMeshesBehavior.DO_NOT_COMBINE)
    hat.mesh_pipeline.set_editor_property("create_physics_asset", False)
    hat.mesh_pipeline.set_editor_property("import_static_meshes", False)
    hat.material_pipeline.set_editor_property("import_materials", False)
    hat.animation_pipeline.set_editor_property("import_animations", False)
    secenek = unreal.InterchangePipelineStackOverride()
    secenek.add_pipeline(hat)
    g = unreal.AssetImportTask()
    g.filename, g.destination_path, g.automated, g.replace_existing, g.save, g.options = os.path.join(KAYNAK, f"kiyafet_{cins}.glb"), f"{KOK}/Aktarim", True, True, False, secenek
    araclar.import_asset_tasks([g])
    for yol in sorted(varlik.list_assets(f"{KOK}/Aktarim", recursive=True)):
        model = unreal.load_asset(yol)
        if not isinstance(model, unreal.SkeletalMesh):
            unreal.log(f"Newroz: beklenmeyen {yol} {type(model).__name__}")
            continue
        malzemeler = []
        for s in model.materials:
            isim = str(s.material_slot_name).replace("Kiyafet_", "")
            s.set_editor_property("material_interface", ornekler[isim])
            malzemeler.append(s)
        model.set_editor_property("materials", malzemeler)
        duzenle.regenerate_lod(model, 4)
        if model.get_name() in ("gomlek", "gomlek_sivali", "sapik", "fistan", "fistan_cocuk"):
            # Öbür parçalar görünürlük için bunun kutusunu kullanır: başı, ayakları ve adımı da kapsasın
            k = model.get_bounds()
            model.set_editor_property("positive_bounds_extension", unreal.Vector(*(max(0.0, h - o - e) for h, o, e in zip((60, 60, 200), k.origin.to_tuple(), k.box_extent.to_tuple()))))
            model.set_editor_property("negative_bounds_extension", unreal.Vector(*(max(0.0, h + o - e) for h, o, e in zip((60, 60, 5), k.origin.to_tuple(), k.box_extent.to_tuple()))))
            unreal.log(f"Newroz: {model.get_name()} kutusu {model.get_bounds()}")
        hedef = f"{KOK}/{model.get_name()}"
        varlik.rename_loaded_asset(model, hedef)
        varlik.save_loaded_asset(model, False)
        unreal.log(f"Newroz: {hedef} noktalar {[duzenle.get_num_verts(model, i) for i in range(duzenle.get_lod_count(model))]} "
                   f"iskelet {model.skeleton.get_path_name()} malzemeler {[str(s.material_slot_name) for s in model.materials]}")
varlik.delete_directory(f"{KOK}/Aktarim")
unreal.log("Newroz: kıyafetler aktarıldı.")
