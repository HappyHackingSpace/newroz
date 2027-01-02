"""
Araclar/yuz_parcalari.py'nin kurduğu yüzleri ve sakalları /Game/Karakterler/Yuzler altına aktarır (#94): dokular, ten, göz
ve kıl malzemeleri, yüz ve sakal başına bir model ile uzakta kullanılacak daha az üçgenli hâlleri (LOD).

Ten, saç, sakal ve iris rengi malzemede durmaz: Source/Newroz/Yuz.cpp bunları Veri/yuzler.json'dan okuyup her kişiye
Custom Primitive Data ile yazar (0-2 ten, 3 kirli sakal, 4-6 saç ve kaş, 8-10 sakal, 12-14 iris; ellerde ten 16-18).

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/yuz_aktar.py" -unattended -nosplash -AllowCommandletRendering
"""
import glob
import os

import unreal

PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
KAYNAK = os.path.join(PROJE, "Kaynaklar", "Modeller")
KOK = "/Game/Karakterler/Yuzler"
mel = unreal.MaterialEditingLibrary
varlik = unreal.EditorAssetLibrary
araclar = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
DUZ = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
RENKLI = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR

if varlik.does_directory_exist(KOK):
    varlik.delete_directory(KOK)


# ---------------------------------------------------------------- dokular
gorevler = []
for yol in sorted(glob.glob(os.path.join(KAYNAK, "yuz", "T_*.png"))):
    g = unreal.AssetImportTask()
    g.filename, g.destination_path, g.automated, g.replace_existing, g.save = yol, KOK + "/Dokular", True, True, False
    gorevler.append(g)
araclar.import_asset_tasks(gorevler)
for yol in varlik.list_assets(KOK + "/Dokular"):
    d = unreal.load_asset(yol)
    d.set_editor_property("srgb", "Yuzey" not in yol)
    d.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    d.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_CHARACTER)
    varlik.save_loaded_asset(d, False)


# ---------------------------------------------------------------- malzemeler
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


F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


class Malzeme:
    def __init__(self, ad, iki_yuzlu=False):
        self.m = araclar.create_asset(ad, KOK, unreal.Material, unreal.MaterialFactoryNew())
        self.m.set_editor_property("used_with_skeletal_mesh", True)
        self.m.set_editor_property("two_sided", iki_yuzlu)
        self.y = -600

    def sira(self):
        self.y += 180
        return self.y

    def doku(self, isim, dosya, tur):
        return dugum(self.m, unreal.MaterialExpressionTextureSampleParameter2D, -900, self.sira(), parameter_name=isim, texture=unreal.load_asset(f"{KOK}/Dokular/{dosya}"), sampler_type=tur)

    def sayi(self, isim, deger, yer=None):
        ek = {"use_custom_primitive_data": True, "primitive_data_index": yer} if yer is not None else {}
        return dugum(self.m, unreal.MaterialExpressionScalarParameter, -1200, self.sira(), parameter_name=isim, default_value=deger, **ek), ""

    def renk(self, isim, yer, deger):
        return dugum(self.m, unreal.MaterialExpressionVectorParameter, -1200, self.sira(), parameter_name=isim, default_value=unreal.LinearColor(*deger, 1), use_custom_primitive_data=True, primitive_data_index=yer), ""

    def cikar(self, d, hedef, cikis=""):
        mel.connect_material_property(d, cikis, hedef)

    def bitir(self):
        mel.recompile_material(self.m)
        varlik.save_loaded_asset(self.m, False)
        return self.m


TEN = """
float3 r = Ten.rgb * TenRengi;
r = lerp(r, SakalRengi, saturate(Yuzey.a * Kirli) * 0.85);
r = lerp(r, SacRengi * (0.75 + 0.5 * frac(Ten.g * 37.0)), saturate(Ten.a));
return r;
"""
NORMAL = "float2 xy = (Yuzey.rg * 2.0 - 1.0); return normalize(float3(xy, sqrt(saturate(1.0 - dot(xy, xy)))));"
KIL = """
// uv.x kökten uca, uv.y kılın tonu; 2 ise kirpik: saç ağarsa da koyu
float3 r = Uv.y > 1.5 ? float3(0.012, 0.008, 0.006) : Renk * lerp(0.55, 1.5, Uv.y);
return r * lerp(0.55, 1.1, saturate(Uv.x * 2.0));
"""


def ten_malzemesi():
    m = Malzeme("M_Ten")
    m.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_PREINTEGRATED_SKIN)
    t, y = m.doku("Ten", "T_Ten_erkek_genc", RENKLI), m.doku("Yuzey", "T_Yuzey_erkek_genc", DUZ)
    r = ozel(m.m, TEN, F3, -400, 0, {"Ten": (t, "RGBA"), "Yuzey": (y, "RGBA"), "TenRengi": m.renk("TenRengi", 0, (1, 1, 1)), "Kirli": m.sayi("Kirli", 0.0, 3),
                                     "SacRengi": m.renk("SacRengi", 4, (0.01, 0.007, 0.005)), "SakalRengi": m.renk("SakalRengi", 8, (0.01, 0.007, 0.005))})
    m.cikar(r, MP.MP_BASE_COLOR)
    m.cikar(ozel(m.m, NORMAL, F3, -400, 300, {"Yuzey": (y, "RGBA")}), MP.MP_NORMAL)
    m.cikar(y, MP.MP_ROUGHNESS, "B")
    m.cikar(m.sayi("Yansima", 0.38)[0], MP.MP_SPECULAR)
    # Derinin altından geçen ışık: gölgenin kenarı kızarır
    m.cikar(ozel(m.m, "return saturate(R * float3(0.80, 0.34, 0.24) * 0.22);", F3, -200, 500, {"R": (r, "")}), MP.MP_SUBSURFACE_COLOR)
    m.cikar(m.sayi("Gecirgenlik", 0.45)[0], MP.MP_OPACITY)
    return m.bitir()


def el_malzemesi():
    """Kitin el ve ayakları: kendi dokusu, yüzle aynı ten rengi."""
    m = Malzeme("M_TenEl")
    m.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_PREINTEGRATED_SKIN)
    kit = "/Game/Karakterler/HalkErkek/halk_erkek/Textures/T_Superhero_Male_"
    t, n = (dugum(m.m, unreal.MaterialExpressionTextureSampleParameter2D, -900, m.sira(), parameter_name=i, texture=unreal.load_asset(kit + d), sampler_type=s)
            for i, d, s in (("Ten", "Dark", RENKLI), ("Normal", "Normal", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)))
    r = ozel(m.m, "float g = dot(Ten, float3(0.333, 0.333, 0.333)); return (g + (Ten - g) * 0.60) * TenRengi;", F3, -400, 0, {"Ten": (t, "RGB"), "TenRengi": m.renk("TenRengi", 16, (1, 1, 1))})
    m.cikar(r, MP.MP_BASE_COLOR)
    m.cikar(n, MP.MP_NORMAL, "RGB")
    m.cikar(m.sayi("Puruz", 0.62)[0], MP.MP_ROUGHNESS)
    m.cikar(m.sayi("Yansima", 0.38)[0], MP.MP_SPECULAR)
    m.cikar(ozel(m.m, "return saturate(R * float3(0.80, 0.34, 0.24) * 0.22);", F3, -200, 500, {"R": (r, "")}), MP.MP_SUBSURFACE_COLOR)
    m.cikar(m.sayi("Gecirgenlik", 0.45)[0], MP.MP_OPACITY)
    return m.bitir()


def goz_malzemesi():
    m = Malzeme("M_Goz")
    t = m.doku("Goz", "T_Goz", RENKLI)
    m.cikar(ozel(m.m, "return Goz.rgb * lerp(float3(1, 1, 1), Iris, Goz.a);", F3, -400, 0, {"Goz": (t, "RGBA"), "Iris": m.renk("Iris", 12, (0.16, 0.07, 0.03))}), MP.MP_BASE_COLOR)
    m.cikar(m.sayi("Puruz", 0.12)[0], MP.MP_ROUGHNESS)
    m.cikar(m.sayi("Yansima", 0.45)[0], MP.MP_SPECULAR)
    return m.bitir()


def kil_malzemesi():
    m = Malzeme("M_Kil", True)
    uv = dugum(m.m, unreal.MaterialExpressionTextureCoordinate, -1200, m.sira())
    m.cikar(ozel(m.m, KIL, F3, -400, 0, {"Uv": (uv, ""), "Renk": m.renk("SacRengi", 4, (0.01, 0.007, 0.005))}), MP.MP_BASE_COLOR)
    m.cikar(m.sayi("Puruz", 0.58)[0], MP.MP_ROUGHNESS)
    m.cikar(m.sayi("Yansima", 0.30)[0], MP.MP_SPECULAR)
    return m.bitir()


def ornek(ad, ana, dokular):
    mi = araclar.create_asset(ad, KOK, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ana)
    for k, v in dokular.items():
        mel.set_material_instance_texture_parameter_value(mi, k, unreal.load_asset(v))
    mel.update_material_instance(mi)
    varlik.save_loaded_asset(mi, False)
    return mi


ten, el = ten_malzemesi(), el_malzemesi()
ornekler = {"Goz": goz_malzemesi(), "Kil": kil_malzemesi()}
for cins, kit, koyu in (("erkek", "HalkErkek/halk_erkek/Textures/T_Superhero_Male", "Dark"), ("kadin", "HalkKadin/halk_kadin/Textures/T_Superhero_Female", "Dark_BaseColor")):
    ornek(f"MI_TenEl_{cins}", el, {"Ten": f"/Game/Karakterler/{kit}_{koyu}", "Normal": f"/Game/Karakterler/{kit}_Normal"})
    for yas in ("cocuk", "genc", "olgun", "yasli"):
        ornekler[f"Ten_{cins}_{yas}"] = ornek(f"MI_Ten_{cins}_{yas}", ten, {"Ten": f"{KOK}/Dokular/T_Ten_{cins}_{yas}", "Yuzey": f"{KOK}/Dokular/T_Yuzey_{cins}_{yas}"})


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
    g.filename, g.destination_path, g.automated, g.replace_existing, g.save, g.options = os.path.join(KAYNAK, f"yuz_{cins}.glb"), f"{KOK}/Aktarim", True, True, False, secenek
    araclar.import_asset_tasks([g])
    for yol in sorted(varlik.list_assets(f"{KOK}/Aktarim", recursive=True)):
        model = unreal.load_asset(yol)
        if not isinstance(model, unreal.SkeletalMesh):
            unreal.log(f"Newroz: beklenmeyen {yol} {type(model).__name__}")
            continue
        malzemeler = []
        for s in model.materials:
            s.set_editor_property("material_interface", ornekler[str(s.material_slot_name).replace("Kiyafet_", "")])
            malzemeler.append(s)
        model.set_editor_property("materials", malzemeler)
        duzenle.regenerate_lod(model, 4)
        hedef = f"{KOK}/{model.get_name()}"
        varlik.rename_loaded_asset(model, hedef)
        varlik.save_loaded_asset(model, False)
        unreal.log(f"Newroz: {hedef} noktalar {[duzenle.get_num_verts(model, i) for i in range(duzenle.get_lod_count(model))]} malzemeler {[str(s.material_slot_name) for s in model.materials]}")
varlik.delete_directory(f"{KOK}/Aktarim")
unreal.log("Newroz: yüzler aktarıldı.")
