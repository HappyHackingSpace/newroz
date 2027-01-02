"""
Hevsel'in ve kırın (#287) dokularını, malzemelerini ve modellerini /Game/Modeller/Doga/Bahce altına kurar.
Önce Araclar/bahce_modelleri.py çalışır; öteki dokular Poly Haven'dan iner (CC0; Kaynaklar/Dokular/KAYNAK.md).
Nereye ne dikileceği Source/Newroz/HevselBahceleri.cpp ile Veri/hevsel.json'da; harita dosyasına dokunmaz.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/bahce_kur.py -AllowCommandletRendering
"""
import json
import os
import urllib.request

import unreal

KLASOR = "/Game/Modeller/Doga/Bahce"
DOKULAR = "/Game/Malzemeler/Dokular"
PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
KAYNAK = os.path.join(PROJE, "Saved", "Bahce")
INDIRILEN = os.path.join(PROJE, "Saved", "Downloads")

mel = unreal.MaterialEditingLibrary
kutup = unreal.EditorAssetLibrary
araclar = unreal.AssetToolsHelpers.get_asset_tools()
# Komut satırında alt sistem açılmıyor, işlevleri varsayılan nesnesinden de çalışıyor
DUZEN = unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
MP = unreal.MaterialProperty
TUR = unreal.CustomMaterialOutputType
HARITALAR = {"diff": "Diffuse", "nor": "nor_dx"}

# Ağaç ve otlar: her ağaç kendi tonunu iki renk arasından seçer; Salinim uçların rüzgârda gittiği yol (cm)
YAPRAKLAR = {
    "Kavak": ((1.05, 1.05, 0.95), (0.80, 0.92, 0.80), 15.0),
    "Sogut": ((1.05, 1.00, 0.85), (0.86, 0.95, 0.80), 16.0),
    "Cicek": ((1.05, 1.02, 1.02), (1.02, 0.88, 0.91), 6.0),
    "Dut": ((0.80, 0.76, 0.72), (0.62, 0.66, 0.60), 6.0),
    "Mese": ((1.0, 0.95, 0.85), (0.80, 0.88, 0.78), 4.0),
    "Cali": ((1.0, 1.0, 0.85), (0.72, 0.80, 0.70), 3.0),
    "Ot": ((0.80, 0.76, 0.62), (0.58, 0.68, 0.52), 9.0),
}
KABUKLAR = {"Acik": ("bark_willow", (0.235, 0.225, 0.185), 15.0), "Koyu": ("bark_willow", (0.115, 0.092, 0.075), 5.0)}
# model: (yaprak, kabuk, gövdenin çarpışma yarıçapı cm)
MODELLER = {
    "SM_Kavak1": ("Kavak", "Acik", 24), "SM_Kavak2": ("Kavak", "Acik", 24), "SM_Sogut": ("Sogut", "Koyu", 36),
    "SM_Meyve1": ("Cicek", "Koyu", 18), "SM_Meyve2": ("Cicek", "Koyu", 20), "SM_Dut": ("Dut", "Koyu", 30),
    "SM_Mese": ("Mese", "Koyu", 30), "SM_Alic": ("Cali", "Koyu", 16), "SM_Cali": ("Cali", "Koyu", 0), "SM_Geven": ("Cali", "Koyu", 0),
    "SM_Kamis": ("Ot", None, 0), "SM_UzunOt": ("Ot", None, 0), "SM_Marul": ("Ot", None, 0), "SM_Sogan": ("Ot", None, 0),
    "SM_Yesillik": ("Ot", None, 0), "SM_Kaya1": (None, None, 0), "SM_Kaya2": (None, None, 0),
}
# Örtüler: toprak boyası, bitki boyası, bitkinin örttüğü pay, sıra aralığı (m), karık derinliği
ORTULER = {
    "Surulu": ((0.110, 0.078, 0.053), (0.05, 0.07, 0.025), 0.05, 0.5, 0.9),
    "Sebze": ((0.088, 0.064, 0.045), (0.050, 0.075, 0.022), 0.34, 0.75, 0.7),
    "Ekin": ((0.105, 0.080, 0.055), (0.046, 0.070, 0.020), 0.82, 0.22, 0.25),
    "Cimen": ((0.115, 0.092, 0.063), (0.052, 0.065, 0.024), 0.62, 0.0, 0.0),
    "Taslik": ((0.090, 0.078, 0.066), (0.062, 0.064, 0.030), 0.36, 0.0, 0.0),
    "Yol": ((0.165, 0.128, 0.090), (0.070, 0.075, 0.030), 0.08, 0.0, 0.0),
    "Ark": ((0.075, 0.055, 0.040), (0.045, 0.068, 0.020), 0.56, 0.0, 0.0),
}

SALINIM = """
// Gövde ağır ağır eğilir, yapraklar ayrıca titrer
float evre = Rasgele * 6.283 + dot(Yer.xy, float2(0.0011, 0.0007));
float esinti = sin(Zaman * 0.9 + evre) * 0.6 + sin(Zaman * 2.3 + evre * 2.7) * 0.25 + 0.35;
float3 kay = float3(0.85, 0.5, 0) * esinti * Kose.r * Salinim;
#if YAPRAK
float uc = 1 - frac(UV.y * 4);
kay += float3(sin(Zaman * 5.1 + Kose.g * 40), cos(Zaman * 4.3 + Kose.g * 31), sin(Zaman * 6.2 + Kose.g * 23)) * uc * 1.6;
#endif
return kay;
"""

ORTU_ORTAK = """
float2 yuv = Yer.xy / 260;
float3 toprak = Toprak.Sample(ToprakSampler, yuv).rgb;
float3 iri = Toprak.SampleLevel(ToprakSampler, yuv / 13, 4).rgb;
// Bölenler dokuların ortalaması ile saçılımı: benek ile yama 0,5 çevresinde gezinir
float benek = 0.5 + (dot(Cimen.Sample(CimenSampler, yuv * 0.8).rgb, 0.333) - 0.0435) * 12;
// Uzakta sıra ekrandan ince kalır: orada ortalamasına döner ki kaynaşmasın
float x = SiraAralik > 0 ? UV.x / SiraAralik : 0;
if (SiraAralik > 0 && SiraYonu > 0.5) x = UV.y / SiraAralik;
float silik = SiraAralik > 0 ? saturate(fwidth(x) * 1.6 - 0.15) : 1;
float sirt = lerp(0.5 - 0.5 * cos(x * 6.2832), 0.5, silik);
float yama = saturate(0.5 + (dot(iri, 0.333) - 0.054) * 40);
float ort = saturate(BitkiPayi + (sirt - 0.5) * 0.9 * step(0.01, SiraAralik) + (benek - 0.5) * 0.7 + (yama - 0.5) * 0.5);
float bitki = smoothstep(0.38, 0.62, ort);
"""

ORTU_RENK = ORTU_ORTAK + """
float isik = dot(toprak, 0.333) / 0.054;
float3 yer = ToprakBoya * isik * lerp(1, lerp(0.62, 1.12, sirt), Karik);
float3 yesil = BitkiBoya * lerp(0.55, 1.45, saturate(benek)) * lerp(float3(1.2, 1.0, 0.7), float3(0.85, 1, 1), Kose.g);
return lerp(yer, yesil, bitki) * lerp(0.82, 1.18, Kose.g) * lerp(0.8, 1.15, saturate(yama));
"""

ORTU_NORMAL = ORTU_ORTAK + """
float3 n = Normali.Sample(NormaliSampler, yuv).rgb * 2 - 1;
float egim = sin(x * 6.2832) * (1 - silik) * Karik * 0.55 * step(0.01, SiraAralik);
n.xy = n.xy * lerp(1.0, 0.45, bitki) - (SiraYonu > 0.5 ? float2(0, egim) : float2(egim, 0));
return normalize(n);
"""

ORTU_KENAR = ORTU_ORTAK + """
return Kose.r + ((benek - 0.55) * 0.8 + (yama - 0.5) * 0.7) * (1 - Kose.r) * Tirtik - 0.1;
"""

SU_NORMAL = """
// Dar arkta akan suyun ince kırışığı
float2 p = Yer.xy * 0.045;
float2 d = float2(0, Zaman * 2.2);
float2 e = float2(cos(p.x * 3.1 + p.y * 1.7 - d.y) + 0.6 * cos(p.x * 7.3 - p.y * 5.1 - d.y * 1.6), cos(p.y * 3.7 - p.x * 2.1 - d.y * 1.2) + 0.6 * cos(p.y * 8.1 + p.x * 4.4 - d.y * 2.1));
return normalize(float3(e * 0.035, 1));
"""


def al(adres):
    # Poly Haven, Python'un kendi kullanıcı adını geri çeviriyor
    return urllib.request.urlopen(urllib.request.Request(adres, headers={"User-Agent": "newroz-kit"}))


def doku_aktar(kaynak, klasor, ad, renkli):
    g = unreal.AssetImportTask()
    # Varsayılan içe aktarma, kaynağın tam yolunu varlığa yazıyor; eski fabrika yalnız dosya adını tutar
    for k, v in {"filename": kaynak, "factory": unreal.TextureFactory(), "destination_path": klasor, "destination_name": ad, "automated": True,
                 "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    araclar.import_asset_tasks([g])
    t = unreal.load_asset(f"{klasor}/{ad}")
    t.get_editor_property("asset_import_data").scripted_add_filename(os.path.basename(kaynak), 0, "")
    if not renkli:
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    return t


def doku(ad, kisa):
    varlik_adi = f"T_{ad}_{kisa}"
    if kutup.does_asset_exist(f"{DOKULAR}/{varlik_adi}"):
        return unreal.load_asset(f"{DOKULAR}/{varlik_adi}")
    yol = os.path.join(INDIRILEN, f"{ad}_{kisa}_1k.jpg")
    if not os.path.exists(yol):
        os.makedirs(INDIRILEN, exist_ok=True)
        with al(f"https://api.polyhaven.com/files/{ad}") as y:
            adres = json.load(y)[HARITALAR[kisa]]["1k"]["jpg"]["url"]
        with al(adres) as y:
            veri = y.read()
        with open(yol + ".part", "wb") as f:
            f.write(veri)
        os.replace(yol + ".part", yol)
    t = doku_aktar(yol, DOKULAR, varlik_adi, kisa == "diff")
    kutup.save_loaded_asset(t)
    return t


def yaprak_dokusu():
    t = doku_aktar(os.path.join(KAYNAK, "T_BahceYaprak.png"), KLASOR, "T_BahceYaprak", True)
    # Küçük boylarda yapraklar seyrelip kaybolmasın: alfa her boyda aynı alanı kaplar
    t.set_editor_property("do_scale_mips_for_alpha_coverage", True)
    t.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.4))
    t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    kutup.save_loaded_asset(t, only_if_is_dirty=False)
    return t


def varlik(ad, sinif, fabrika):
    yol = f"{KLASOR}/{ad}"
    return unreal.load_asset(yol) if kutup.does_asset_exist(yol) else araclar.create_asset(ad, KLASOR, sinif, fabrika)


def dugum(m, sinif, x, y, **ayar):
    d = mel.create_material_expression(m, sinif, x, y)
    for k, v in ayar.items():
        d.set_editor_property(k, v)
    return d


def bagla(a, b, uc, cikis=""):
    if not mel.connect_material_expressions(a, cikis, b, uc):
        unreal.log_error(f"Hevsel: {uc} baglanamadi")


def ozel(m, kod, y, cikti, girdiler):
    c = dugum(m, unreal.MaterialExpressionCustom, -400, y, code=kod, output_type=cikti)
    liste = []
    for ad in girdiler:
        g = unreal.CustomInput()
        g.set_editor_property("input_name", ad)
        liste.append(g)
    c.set_editor_property("inputs", liste)
    for ad, d in girdiler.items():
        if isinstance(d, tuple):
            bagla(d[0], c, ad, d[1])
        else:
            bagla(d, c, ad)
    return c


def ornek(m, ad, y, t, renkli):
    return dugum(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, y, parameter_name=ad, texture=t,
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if renkli else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)


def nesne(m, ad, y, t, renkli):
    return dugum(m, unreal.MaterialExpressionTextureObjectParameter, -900, y, parameter_name=ad, texture=t,
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if renkli else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)


def sayi(m, ad, deger, y):
    return dugum(m, unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=ad, default_value=deger)


def renk(m, ad, deger, y):
    return dugum(m, unreal.MaterialExpressionVectorParameter, -900, y, parameter_name=ad, default_value=unreal.LinearColor(*deger, 1))


def yeni_malzeme(ad, orneklenir=True):
    m = varlik(ad, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    m.set_editor_property("used_with_instanced_static_meshes", orneklenir)
    return m


def bitir(m):
    mel.recompile_material(m)
    kutup.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def ornek_malzeme(ad, ana, renkler, sayilar, dokular=None):
    mi = varlik(ad, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ana)
    for k, v in renkler.items():
        mel.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*v, 1))
    for k, v in sayilar.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    for k, v in (dokular or {}).items():
        mel.set_material_instance_texture_parameter_value(mi, k, v)
    mel.update_material_instance(mi)
    kutup.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


def ruzgar(m, kose, uv, yaprak):
    kay = ozel(m, SALINIM.replace("YAPRAK", "1" if yaprak else "0"), 900, TUR.CMOT_FLOAT3, {
        "Rasgele": dugum(m, unreal.MaterialExpressionPerInstanceRandom, -900, 900), "Yer": dugum(m, unreal.MaterialExpressionWorldPosition, -900, 1000),
        "Zaman": dugum(m, unreal.MaterialExpressionTime, -900, 1100), "Kose": kose, "UV": uv, "Salinim": sayi(m, "Salinim", 8.0, 1200)})
    mel.connect_material_property(kay, "", MP.MP_WORLD_POSITION_OFFSET)


def yaprak_malzemesi(t):
    m = yeni_malzeme("M_BahceYaprak")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("tangent_space_normal", False)
    m.set_editor_property("opacity_mask_clip_value", 0.4)
    kose, uv = dugum(m, unreal.MaterialExpressionVertexColor, -900, -300), dugum(m, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    d = ornek(m, "Doku", 0, t, True)
    c = ozel(m, "return Doku * lerp(TonA, TonB, Rasgele) * lerp(0.82, 1.18, Kose.g) * lerp(0.35, 1.0, Kose.b);", 0, TUR.CMOT_FLOAT3, {
        "Doku": (d, "RGB"), "Kose": kose, "Rasgele": dugum(m, unreal.MaterialExpressionPerInstanceRandom, -900, 500),
        "TonA": renk(m, "TonA", (1, 1, 1), -500), "TonB": renk(m, "TonB", (1, 1, 1), -700)})
    mel.connect_material_property(c, "", MP.MP_BASE_COLOR)
    gecen = ozel(m, "return Renk * Gecirgen;", 200, TUR.CMOT_FLOAT3, {"Renk": c, "Gecirgen": sayi(m, "Gecirgen", 0.42, 300)})
    mel.connect_material_property(gecen, "", MP.MP_SUBSURFACE_COLOR)
    mel.connect_material_property(d, "A", MP.MP_OPACITY_MASK)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 400, r=0.72), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 450, r=0.22), "", MP.MP_SPECULAR)
    # Normal tacın dışına bakar; kartın arkası çizilirken motor onu ters çevirmesin
    n = ozel(m, "return normalize(N) * Yuz;", 600, TUR.CMOT_FLOAT3, {
        "N": dugum(m, unreal.MaterialExpressionVertexNormalWS, -900, 600), "Yuz": dugum(m, unreal.MaterialExpressionTwoSidedSign, -900, 700)})
    mel.connect_material_property(n, "", MP.MP_NORMAL)
    ruzgar(m, kose, uv, True)
    return bitir(m)


def kabuk_malzemesi():
    m = yeni_malzeme("M_BahceKabuk")
    kose, uv = dugum(m, unreal.MaterialExpressionVertexColor, -900, -300), dugum(m, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    d, n = ornek(m, "Renk", 0, doku("bark_willow", "diff"), True), ornek(m, "Normal", 300, doku("bark_willow", "nor"), False)
    mel.connect_material_property(ozel(m, "return Boya * dot(Doku, 0.333) / 0.036 * lerp(0.8, 1.15, Rasgele);", 0, TUR.CMOT_FLOAT3, {
        "Doku": (d, "RGB"), "Boya": renk(m, "Boya", (1, 1, 1), -500), "Rasgele": dugum(m, unreal.MaterialExpressionPerInstanceRandom, -900, 500)}), "", MP.MP_BASE_COLOR)
    mel.connect_material_property(ozel(m, "return normalize(N * 2 - 1);", 300, TUR.CMOT_FLOAT3, {"N": (n, "RGB")}), "", MP.MP_NORMAL)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 400, r=0.9), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 450, r=0.2), "", MP.MP_SPECULAR)
    ruzgar(m, kose, uv, False)
    return bitir(m)


def kaya_malzemesi():
    m = yeni_malzeme("M_BahceKaya")
    kose = dugum(m, unreal.MaterialExpressionVertexColor, -900, -300)
    d, n = ornek(m, "Renk", 0, doku("rock_surface", "diff"), True), ornek(m, "Normal", 300, doku("rock_surface", "nor"), False)
    # Bazalt: koyu gri; açık yüzlerinde sarımsı liken
    mel.connect_material_property(ozel(m, """
float l = dot(Doku, 0.333) * 4.1;
float3 tas = lerp(float3(0.060, 0.057, 0.055), float3(0.135, 0.128, 0.12), saturate(l)) * lerp(0.75, 1.3, Rasgele);
float liken = smoothstep(0.55, 0.8, l * (0.4 + 0.6 * N.z)) * 0.35;
return lerp(tas, float3(0.20, 0.185, 0.115), liken) * Kose.b;
""", 0, TUR.CMOT_FLOAT3, {"Doku": (d, "RGB"), "Kose": kose, "N": dugum(m, unreal.MaterialExpressionVertexNormalWS, -900, 600),
                          "Rasgele": dugum(m, unreal.MaterialExpressionPerInstanceRandom, -900, 500)}), "", MP.MP_BASE_COLOR)
    mel.connect_material_property(ozel(m, "return normalize(N * 2 - 1);", 300, TUR.CMOT_FLOAT3, {"N": (n, "RGB")}), "", MP.MP_NORMAL)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 400, r=0.85), "", MP.MP_ROUGHNESS)
    return bitir(m)


def ortu_malzemesi():
    m = yeni_malzeme("M_BahceOrtu", False)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    ortak = {
        "Yer": dugum(m, unreal.MaterialExpressionWorldPosition, -1200, 0), "UV": dugum(m, unreal.MaterialExpressionTextureCoordinate, -1200, 100),
        "Kose": dugum(m, unreal.MaterialExpressionVertexColor, -1200, 200),
        "Toprak": nesne(m, "Toprak", 0, doku("farm_soil", "diff"), True), "Cimen": nesne(m, "Cimen", 200, doku("sparse_grass", "diff"), True),
        "BitkiPayi": sayi(m, "BitkiPayi", 0.5, 400), "SiraAralik": sayi(m, "SiraAralik", 0.0, 500), "SiraYonu": sayi(m, "SiraYonu", 1.0, 600),
        "Karik": sayi(m, "Karik", 0.0, 700)}
    mel.connect_material_property(ozel(m, ORTU_RENK, 0, TUR.CMOT_FLOAT3, dict(
        ortak, ToprakBoya=renk(m, "ToprakBoya", (0.3, 0.2, 0.1), -300), BitkiBoya=renk(m, "BitkiBoya", (0.1, 0.2, 0.05), -500))), "", MP.MP_BASE_COLOR)
    mel.connect_material_property(ozel(m, ORTU_NORMAL, 300, TUR.CMOT_FLOAT3, dict(ortak, Normali=nesne(m, "Normali", 800, doku("farm_soil", "nor"), False))), "", MP.MP_NORMAL)
    mel.connect_material_property(ozel(m, ORTU_KENAR, 600, TUR.CMOT_FLOAT1, dict(ortak, Tirtik=sayi(m, "Tirtik", 1.0, 900))), "", MP.MP_OPACITY_MASK)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 400, r=0.95), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 450, r=0.12), "", MP.MP_SPECULAR)
    goze_cek(m, ortak["Yer"])
    return bitir(m)


def goze_cek(m, yer):
    """Arazi uzakta kabalaşınca örtünün üstüne çıkmasın: köşeler bakan göze doğru azıcık çekilir, ekranda yerleri değişmez."""
    mel.connect_material_property(ozel(m, "return (Goz - Yer) * 0.006;", 900, TUR.CMOT_FLOAT3, {
        "Goz": dugum(m, unreal.MaterialExpressionCameraPositionWS, -900, 1000), "Yer": yer}), "", MP.MP_WORLD_POSITION_OFFSET)


def su_malzemesi():
    m = yeni_malzeme("M_ArkSuyu", False)
    yer = dugum(m, unreal.MaterialExpressionWorldPosition, -900, 0)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant3Vector, -200, 0, constant=unreal.LinearColor(0.035, 0.045, 0.032, 1)), "", MP.MP_BASE_COLOR)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 200, r=0.08), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(ozel(m, SU_NORMAL, 300, TUR.CMOT_FLOAT3, {"Yer": yer, "Zaman": dugum(m, unreal.MaterialExpressionTime, -900, 200)}), "", MP.MP_NORMAL)
    goze_cek(m, yer)
    return bitir(m)


def model(ad, malzemeler, yaricap):
    basamaklar = sorted(d for d in os.listdir(KAYNAK) if d.startswith(ad + "_") and d.endswith(".glb"))
    tanimlar, adlar = [], []
    for dosya in basamaklar:
        g = unreal.AssetImportTask()
        for k, v in {"filename": os.path.join(KAYNAK, dosya), "destination_path": f"{KLASOR}/Gecici/{dosya[:-4]}", "automated": True, "replace_existing": True, "save": False}.items():
            g.set_editor_property(k, v)
        araclar.import_asset_tasks([g])
        ham = [a for a in (unreal.load_asset(y) for y in kutup.list_assets(f"{KLASOR}/Gecici/{dosya[:-4]}", recursive=True)) if isinstance(a, unreal.StaticMesh)][0]
        tanimlar.append(ham.get_static_mesh_description(0))
        adlar += [a for a in (str(s.material_slot_name) for s in ham.static_materials) if a not in adlar]
    # Yalnız ağın kendisi alınır; içe aktarmanın eklediği kaynak yolu ve yedek malzemeler geride kalır
    mesh = varlik(ad, unreal.StaticMesh, None)
    yuvalar = []
    for a in adlar:
        s = unreal.StaticMaterial()
        s.set_editor_property("material_interface", malzemeler[a])
        s.set_editor_property("material_slot_name", a)
        yuvalar.append(s)
    mesh.set_editor_property("static_materials", yuvalar)
    mesh.build_from_static_mesh_descriptions(tanimlar, False, False)
    for no in range(len(tanimlar)):
        ayar = DUZEN.get_lod_build_settings(mesh, no)
        ayar.set_editor_property("generate_lightmap_u_vs", False)
        ayar.set_editor_property("recompute_normals", False)
        ayar.set_editor_property("recompute_tangents", True)
        ayar.set_editor_property("use_full_precision_u_vs", False)
        DUZEN.set_lod_build_settings(mesh, no, ayar)
        # Motor her basamağı kendiliğinden yarıya inceltmek ister; uzak hâller elle modellendi, olduğu gibi kalsın
        incelt = DUZEN.get_lod_reduction_settings(mesh, no)
        incelt.set_editor_property("percent_triangles", 1.0)
        incelt.set_editor_property("base_lod_model", no)
        DUZEN.set_lod_reduction_settings(mesh, no, incelt)
    ekran = {4: [1.0, 0.85, 0.42, 0.18], 3: [1.0, 0.22, 0.07], 2: [1.0, 0.10]}[len(tanimlar)]
    if not DUZEN.set_lod_screen_sizes(mesh, ekran):
        unreal.log_error(f"Hevsel: {ad} basamak esikleri yazilamadi")
    govde = mesh.get_editor_property("body_setup")
    govde.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    if yaricap:
        kapsul = unreal.KSphylElem()
        kapsul.set_editor_property("center", unreal.Vector(0, 0, 110))
        kapsul.set_editor_property("radius", float(yaricap))
        kapsul.set_editor_property("length", 220.0)
        toplam = govde.get_editor_property("agg_geom")
        toplam.set_editor_property("sphyl_elems", [kapsul])
        govde.set_editor_property("agg_geom", toplam)
    kutup.save_loaded_asset(mesh, only_if_is_dirty=False)
    k = mesh.get_bounding_box()
    unreal.log(f"Hevsel: {ad} ucgen {[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]} yuva {adlar} {k.min.to_tuple()} {k.max.to_tuple()} "
               f"esik {DUZEN.get_lod_screen_sizes(mesh)} carpisma {DUZEN.get_simple_collision_count(mesh)}")
    kutup.delete_directory(f"{KLASOR}/Gecici")


def main():
    if os.environ.get("BAHCE_PARCA") == "doku":  # yalnız yaprak dokusu yenilenir
        yaprak_dokusu()
        unreal.log("Hevsel: hazir")
        return
    ana_yaprak, ana_kabuk, kaya = yaprak_malzemesi(yaprak_dokusu()), kabuk_malzemesi(), kaya_malzemesi()
    yapraklar = {ad: ornek_malzeme(f"MI_Yaprak{ad}", ana_yaprak, {"TonA": a, "TonB": b}, {"Salinim": s}) for ad, (a, b, s) in YAPRAKLAR.items()}
    kabuklar = {ad: ornek_malzeme(f"MI_Kabuk{ad}", ana_kabuk, {"Boya": b}, {"Salinim": s}, {"Renk": doku(t, "diff"), "Normal": doku(t, "nor")})
                for ad, (t, b, s) in KABUKLAR.items()}
    ortu = ortu_malzemesi()
    for ad, (toprak, bitki, pay, sira, karik) in ORTULER.items():
        ornek_malzeme(f"MI_Bahce{ad}", ortu, {"ToprakBoya": toprak, "BitkiBoya": bitki}, {"BitkiPayi": pay, "SiraAralik": sira, "Karik": karik, "Tirtik": 0.4 if ad == "Yol" else 1.0})
    su_malzemesi()
    for ad, (yaprak, kabuk, yaricap) in MODELLER.items():
        model(ad, {"Yaprak": yapraklar.get(yaprak), "Kabuk": kabuklar.get(kabuk), "Kaya": kaya}, yaricap)
    unreal.log("Hevsel: hazir")


main()
