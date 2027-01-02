"""
Dicle'nin suyunu ve çakıl kıyısını /Game/Efektler/Su altına kurar (#136): M_Nehir, M_NehirKiyi ve dokuları.
Dalga ve köpük dokuları Araclar/su_dokusu.py'den, çakıl Poly Haven'dan (CC0).

Su opak bir malzemedir: telefonda saydamlık ve sahne derinliği okumak pahalı. Dibi görünen sığ su, derinliği köşe renginden
(DicleSuyu.cpp yazar) alıp çakılı kırılmış yerinden okuyarak çizilir.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/nehir_kur.py -AllowCommandletRendering
"""
import json
import os
import urllib.request

import unreal

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KAYNAK = os.path.join(KOK, "Kaynaklar", "Dokular", "su")
INDIRILEN = os.path.join(KOK, "Saved", "PolyHaven")
KLASOR = "/Game/Efektler/Su"
DOKULAR = "/Game/Malzemeler/Dokular"
CAKIL = "ganges_river_pebbles"
mel = unreal.MaterialEditingLibrary
kutup = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty
TUR = unreal.CustomMaterialOutputType
ORNEK = unreal.MaterialSamplerType
SIKISMA = unreal.TextureCompressionSettings

# Köşe rengi R = (derinlik + 1) / 5 metre; kıyıda eksiye iner. UV metre: x nehrin ortasından yana, y akış boyunca.
# Zaman 600 saniyede bir başa sarar; hızlar o sürede tam sayıda karo ilerletir ki su sıçramasın.
NEHIR = """
float t = fmod(Zaman, 600.0);
float derin = Kose.r * 5 - 1;
// Rüzgârın kırıştırdığı ve dümdüz kalan yerler: kilimin tekrarını da bozar
float yama = Kopuk.SampleLevel(KopukSampler, UV / float2(61, 173) + float2(0, -t * 6 / 600.0), 5).r
  + Kopuk.SampleLevel(KopukSampler, UV.yx / float2(97, 53) + float2(-t * 3 / 600.0, 0.37), 5).r;
yama = smoothstep(0.42, 0.68, yama);
float2 a = UnpackNormalMap(Dalga.Sample(DalgaSampler, UV / 6.0 + float2(0, -t * 62 / 600.0))).xy;
float2 b = UnpackNormalMap(Dalga.Sample(DalgaSampler, float2(-UV.x * 0.94 + UV.y * 0.34, UV.y * 0.94 + UV.x * 0.34) / 15.7 + float2(-t * 7 / 600.0, -t * 20 / 600.0))).xy;
b.x = -b.x;
float uzak = saturate(Uzaklik / 32000.0);
float guc = Guc * lerp(0.35, 1.25, yama) * lerp(0.45, 1, saturate(derin * 1.5)) * (1 - 0.75 * uzak);
float3 n = normalize(float3((a * 0.65 + b * 0.75) * guc, 1));
float3 dn = TransformTangentVectorToWorld(Parameters.TangentToWorld, n);

// Kıyıda su usulca çekilip kabarır
float nefes = 0.035 * sin(t * 1.3090 + UV.y * 0.55) + 0.02 * sin(t * 2.1991 - UV.y * 1.3);
float kose = derin + nefes;

// Bakışın suda kırılıp dibe değdiği yer
float3 isin = refract(-Bakis, dn, 0.75);
float yol = max(derin, 0) / max(-isin.z, 0.35);
float2 dipte = Yer.xy / 100 + isin.xy * yol;
float3 cakil = Cakil.Sample(CakilSampler, dipte / 2.16).rgb;
// Islak taş koyulaşır; sığda ışık ağı oynar
cakil = pow(cakil, 1.35) * 0.62;
float ag = Kopuk.Sample(KopukSampler, dipte / 2.7 + float2(t * 9 / 600.0, -t * 14 / 600.0)).r;
cakil *= 1 + 1.3 * ag * saturate(derin * 2.5) * exp(-max(derin, 0) * 1.1);
float3 gecen = exp(-Sogurma.rgb * (yol + max(derin, 0)));
float3 c = lerp(Sacilim.rgb * lerp(0.85, 1.15, yama), cakil, gecen);

// Köpük: kıyı çizgisinde sık, kırışık yerde tek tük
float k = Kopuk.Sample(KopukSampler, UV / 3.0 + float2(0, -t * 75 / 600.0)).r;
// Eğim ekranda ölçülür: yayvan kıyıda da köpük ince bir çizgi kalır
float egim = length(float2(ddx(derin), ddy(derin))) / max(length(float2(length(ddx(UV)), length(ddy(UV)))), 0.0001);
float kiyi = 1 - smoothstep(0, clamp(egim * 0.5, 0.01, 0.12), kose);
float esik = lerp(0.97 - 0.2 * yama, 0.34, kiyi);
float beyaz = smoothstep(esik, esik + 0.5, k) * lerp(0.4, 0.34, kiyi) * (1 - 0.6 * uzak);
c = lerp(c, float3(0.62, 0.64, 0.62), beyaz);

Normali = normalize(lerp(n, float3(0, 0, 1), beyaz * 0.5));
// Uzakta dalgalar kaynaşır: kaybolan eğim pürüze eklenir
Puruz = lerp(lerp(0.045, 0.24, sqrt(uzak)) + 0.05 * yama, 0.75, beyaz);
return c;
"""

KIYI_ORTAK = """
float2 yuv = Yer.xy / 216;
"""

KIYI_RENK = KIYI_ORTAK + """
float3 c = Cakil.Sample(CakilSampler, yuv).rgb;
// Büyük ölçekte kum ile çakıl birbirine karışır
float leke = dot(Cakil.SampleLevel(CakilSampler, yuv / 9.3, 5).rgb, 0.333) / max(dot(Cakil.SampleLevel(CakilSampler, yuv, 9).rgb, 0.333), 0.01);
c *= lerp(0.8, 1.2, saturate(leke - 0.5));
float islak = smoothstep(0.1, 0.75, Kose.g + (leke - 1) * 0.35);
c = lerp(c * Boya.rgb, pow(c, 1.35) * 0.62, islak);
Puruz = lerp(0.86, 0.22, islak);
return c;
"""

KIYI_KENAR = KIYI_ORTAK + """
// Dış kenarda önce iri taşlar kalır: taşın parlaklığı eşiği oynatır
float l = dot(Cakil.Sample(CakilSampler, yuv).rgb, 0.333);
float genis = dot(Cakil.SampleLevel(CakilSampler, yuv / 4.7, 5).rgb, 0.333);
return Kose.r + ((l - 0.16) * 1.6 + (genis - 0.16) * 2.5) * (1 - Kose.r) * 1.2 - 0.12;
"""


def al(adres):
    return urllib.request.urlopen(urllib.request.Request(adres, headers={"User-Agent": "newroz-kit"}), timeout=120)


def aktar(dosya, klasor, ad, tur):
    """tur: renk, normal ya da maske"""
    g = unreal.AssetImportTask()
    # Varsayılan içe aktarma kaynağın tam yolunu varlığa yazar; bu fabrika yalnız dosya adını bırakır
    for k, v in {"filename": dosya, "factory": unreal.TextureFactory(), "destination_path": klasor, "destination_name": ad, "automated": True,
                 "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([g])
    t = unreal.load_asset(f"{klasor}/{ad}")
    t.get_editor_property("asset_import_data").scripted_add_filename(os.path.basename(dosya), 0, "")
    t.set_editor_property("srgb", tur == "renk")
    t.set_editor_property("compression_settings", {"renk": SIKISMA.TC_DEFAULT, "normal": SIKISMA.TC_NORMALMAP, "maske": SIKISMA.TC_MASKS}[tur])
    t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    kutup.save_loaded_asset(t, only_if_is_dirty=False)
    return t


def cakil(kisa, uzun):
    ad = f"T_{CAKIL}_{kisa}"
    if kutup.does_asset_exist(f"{DOKULAR}/{ad}"):
        return unreal.load_asset(f"{DOKULAR}/{ad}")
    yol = os.path.join(INDIRILEN, f"{CAKIL}_{kisa}_1k.jpg")
    if not os.path.exists(yol):
        os.makedirs(INDIRILEN, exist_ok=True)
        with al(f"https://api.polyhaven.com/files/{CAKIL}") as y:
            adres = json.load(y)[uzun]["1k"]["jpg"]["url"]
        with al(adres) as y, open(yol + ".part", "wb") as f:
            f.write(y.read())
        os.replace(yol + ".part", yol)
    return aktar(yol, DOKULAR, ad, "renk" if kisa == "diff" else "normal")


def yeni_malzeme(ad):
    yol = f"{KLASOR}/{ad}"
    m = unreal.load_asset(yol) if kutup.does_asset_exist(yol) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        ad, KLASOR, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    return m


def dugum(m, sinif, x, y, **ayar):
    d = mel.create_material_expression(m, sinif, x, y)
    for k, v in ayar.items():
        d.set_editor_property(k, v)
    return d


def ozel(m, kod, y, girdiler, tur=TUR.CMOT_FLOAT3, ek=()):
    c = dugum(m, unreal.MaterialExpressionCustom, -400, y, code=kod, output_type=tur)
    liste = []
    for ad in girdiler:
        g = unreal.CustomInput()
        g.set_editor_property("input_name", ad)
        liste.append(g)
    c.set_editor_property("inputs", liste)
    cikislar = []
    for ad, t in ek:
        o = unreal.CustomOutput()
        o.set_editor_property("output_name", ad)
        o.set_editor_property("output_type", t)
        cikislar.append(o)
    c.set_editor_property("additional_outputs", cikislar)
    for ad, d in girdiler.items():
        if not mel.connect_material_expressions(d, "", c, ad):
            raise RuntimeError(f"{ad} baglanamadi")
    return c


def cik(d, ad, yer):
    if not mel.connect_material_property(d, ad, yer):
        raise RuntimeError(f"{ad} {yer} cikisa baglanamadi")


def bitir(m):
    mel.recompile_material(m)
    if not kutup.save_loaded_asset(m, only_if_is_dirty=False):
        raise RuntimeError(f"{m.get_name()} kaydedilemedi; dosya salt okunur olabilir")


def doku_girdisi(m, ad, doku, tur, y):
    return dugum(m, unreal.MaterialExpressionTextureObjectParameter, -900, y, parameter_name=ad, texture=doku, sampler_type=tur)


def nehir(dalga, kopuk, renk):
    m = yeni_malzeme("M_Nehir")
    v = lambda ad, deger, y: dugum(m, unreal.MaterialExpressionVectorParameter, -900, y, parameter_name=ad, default_value=unreal.LinearColor(*deger, 1))
    c = ozel(m, NEHIR, 0, {
        "UV": dugum(m, unreal.MaterialExpressionTextureCoordinate, -900, 0),
        "Zaman": dugum(m, unreal.MaterialExpressionTime, -900, 100),
        "Kose": dugum(m, unreal.MaterialExpressionVertexColor, -900, 200),
        "Yer": dugum(m, unreal.MaterialExpressionWorldPosition, -900, 300),
        "Bakis": dugum(m, unreal.MaterialExpressionCameraVectorWS, -900, 400),
        "Uzaklik": dugum(m, unreal.MaterialExpressionPixelDepth, -900, 500),
        "Dalga": doku_girdisi(m, "Dalga", dalga, ORNEK.SAMPLERTYPE_NORMAL, 600),
        "Kopuk": doku_girdisi(m, "Kopuk", kopuk, ORNEK.SAMPLERTYPE_MASKS, 800),
        "Cakil": doku_girdisi(m, "Cakil", renk, ORNEK.SAMPLERTYPE_COLOR, 1000),
        "Guc": dugum(m, unreal.MaterialExpressionScalarParameter, -900, 1200, parameter_name="Guc", default_value=0.55),
        # Bahar suyu: kırmızı ilk iki metrede söner, geriye bulanık yeşil kalır
        "Sogurma": v("Sogurma", (0.95, 0.52, 0.72), 1300),
        "Sacilim": v("Sacilim", (0.019, 0.029, 0.020), 1500),
    }, ek=(("Normali", TUR.CMOT_FLOAT3), ("Puruz", TUR.CMOT_FLOAT1)))
    cik(c, "return", MP.MP_BASE_COLOR)
    cik(c, "Normali", MP.MP_NORMAL)
    cik(c, "Puruz", MP.MP_ROUGHNESS)
    cik(dugum(m, unreal.MaterialExpressionConstant, -200, 700, r=0.26), "", MP.MP_SPECULAR)
    bitir(m)


def kiyi(renk, kabartma):
    m = yeni_malzeme("M_NehirKiyi")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    yer = dugum(m, unreal.MaterialExpressionWorldPosition, -900, 0)
    kose = dugum(m, unreal.MaterialExpressionVertexColor, -900, 100)
    tas = doku_girdisi(m, "Cakil", renk, ORNEK.SAMPLERTYPE_COLOR, 200)
    c = ozel(m, KIYI_RENK, 0, {"Yer": yer, "Kose": kose, "Cakil": tas, "Boya": dugum(
        m, unreal.MaterialExpressionVectorParameter, -900, 400, parameter_name="Boya", default_value=unreal.LinearColor(0.74, 0.71, 0.66, 1))},
        ek=(("Puruz", TUR.CMOT_FLOAT1),))
    cik(c, "return", MP.MP_BASE_COLOR)
    cik(c, "Puruz", MP.MP_ROUGHNESS)
    cik(ozel(m, KIYI_ORTAK + "return UnpackNormalMap(Kabartma.Sample(KabartmaSampler, yuv)).xyz;", 300,
             {"Yer": yer, "Kabartma": doku_girdisi(m, "Kabartma", kabartma, ORNEK.SAMPLERTYPE_NORMAL, 600)}), "", MP.MP_NORMAL)
    maske = ozel(m, KIYI_KENAR, 600, {"Yer": yer, "Kose": kose, "Cakil": tas}, TUR.CMOT_FLOAT1)
    titret = dugum(m, unreal.MaterialExpressionMaterialFunctionCall, -200, 600,
                   material_function=unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA"))
    if not mel.connect_material_expressions(maske, "", titret, "Alpha Threshold"):
        raise RuntimeError("maske baglanamadi")
    cik(titret, "", MP.MP_OPACITY_MASK)
    bitir(m)


dalga = aktar(os.path.join(KAYNAK, "su_dalga.png"), KLASOR, "T_SuDalga", "normal")
kopuk = aktar(os.path.join(KAYNAK, "su_kopuk.png"), KLASOR, "T_SuKopuk", "maske")
renk, kabartma = cakil("diff", "Diffuse"), cakil("nor", "nor_dx")
nehir(dalga, kopuk, renk)
kiyi(renk, kabartma)
unreal.log("Nehir: hazir")
