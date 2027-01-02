"""
Yapı parçalarını ve taş, sıva, toprak yüzeylerini içeri aktarır (#301).
Kaynak: Kaynaklar/Modeller/yapi/*.glb (Araclar/yapi_parcalari.py üretir). Çıktı: Content/Modeller/Yapi, Content/Malzemeler/Yapi.

  UnrealEditor-Cmd.exe <Modules'suz Newroz.uproject kopyası> -run=pythonscript -script="Araclar/yapi_kur.py" -unattended

Dokular Poly Haven'dan (CC0) Saved/Downloads içine iner; künyeleri Kaynaklar/Dokular/KAYNAK.md'de.
Duvarlar build_kit.py'nin M_Surface malzemesinin kopyasını kullanır (M_YapiDuvar): üstüne yılların izi biner.
M_Surface ve eski örnekleri değişmez.
"""
import json
import os
import urllib.request

import unreal

KOK = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
KAYNAK = os.path.join(KOK, "Kaynaklar", "Modeller", "yapi")
INDIRILEN = os.path.join(KOK, "Saved", "Downloads")
MODELLER, MALZEMELER = "/Game/Modeller/Yapi", "/Game/Malzemeler/Yapi"
KIT = "/Game/Malzemeler"
DOKULAR = "/Game/Malzemeler/Dokular"
HARITALAR = {"diff": "Diffuse", "nor": "nor_dx", "arm": "arm", "height": "Displacement"}

kutup = unreal.EditorAssetLibrary
araclar = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
TUR = unreal.CustomMaterialOutputType

# Duvar yüzeyleri (M_Surface): doku, boya, doygunluk, bir tekrarın metresi, kabartma, geniş leke, derz derinliği (cm)
DUVARLAR = {
    # Yıllanmış Diyarbakır bazaltı: simsiyah değil, gri kahve; sıraları düzgün
    "CutBasalt": ("stone_wall_05", (1.25, 1.24, 1.24), 0.45, 2.055, 0.85, 0.7, 2.5),
    "CutLimestone": ("sandstone_blocks_08", (1.26, 1.24, 1.26), 0.6, 3.0, 0.9, 0.5, 2.5),
    "Render": ("clay_plaster", (3.1, 3.5, 4.2), 0.45, 2.0, 0.8, 0.5, 0.0),
    "Earth": ("brown_mud_dry", (1.35, 1.5, 1.9), 0.75, 2.6, 1.0, 0.6, 0.0),
    # Alaturka kiremit; dokuda dünyanın Y'si boyunca akar
    "RoofTile": ("clay_roof_tiles_02", (0.62, 0.66, 0.7), 0.75, 2.5, 1.0, 0.6, 0.0),
}
# Ablak: kesme taşın bir sırası siyah, bir sırası beyaz (ak sıranın boyası, bir sıranın metresi)
SERITLER = {"CutAblak": ("stone_wall_05", (1.25, 1.24, 1.24), 0.35, 2.055, 0.85, 0.6, 2.5, (6.2, 5.9, 5.3), 2.055 / 8)}
# Kurşun levha: kubbe, külah, çatı
KURSUN = (1.35, 1.45, 1.62), 0.25
# Yontulmuş parçalar, dünya eksenli: bazaltın ve kireçtaşının (boya, doygunluk)u; hangisi olduğunu köşe renginin mavisi söyler
TAS = ((0.50, 0.505, 0.53), 0.35), ((2.75, 2.95, 3.3), 0.6)
# Kendi dokusunu taşıyan parçalar: doku, boya, mavi köşelerdeki boya, doygunluk, en az pürüz
GIYDIRME = {
    "Ahsap": ("rough_wood", (0.80, 0.64, 0.50), (1.15, 0.95, 0.76), 0.9, 0.55),
    "Toprak": ("brown_mud_dry", (1.35, 1.5, 1.9), None, 0.75, 0.8),
    "Kerpic": ("clay_plaster", (1.7, 1.75, 1.9), None, 0.8, 0.85),
    "Bez": ("hessian_230", (1.5, 1.45, 1.35), None, 0.8, 0.8),
    "Tahil": ("brown_mud_dry", (3.2, 3.0, 2.2), None, 1.0, 0.7),
}
HAZIR = {"Kilim": "MI_Kilim", "Tente": "MI_Awning0", "Su": "MI_Water", "Fener": "MI_Lamp"}
# Dokusuz yüzeyler tek malzemede: sırayla cam, demir, çömlek, bakır. (renk, pürüz, metal)
DUZ = ((0.018, 0.022, 0.026), 0.12, 0.0), ((0.05, 0.05, 0.055), 0.5, 1.0), ((0.36, 0.15, 0.08), 0.75, 0.0), ((0.95, 0.5, 0.34), 0.35, 1.0)

# Yüzün baktığı eksende tek örnek: parça hangi boya gerilirse gerilsin taşın dokusu gerçek ölçüde kalır
EKSEN = """
float3 a = abs(N); float3 p = WP / (Metre * 100); float3 px = ddx(p), py = ddy(p);
float2 uv = a.z >= max(a.x, a.y) ? p.xy : a.x >= a.y ? p.yz : p.xz;
float2 gx = a.z >= max(a.x, a.y) ? px.xy : a.x >= a.y ? px.yz : px.xz;
float2 gy = a.z >= max(a.x, a.y) ? py.xy : a.x >= a.y ? py.yz : py.xz;
"""
ORNEK = EKSEN + "return Tex.SampleGrad(TexSampler, uv, gx, gy);"
NORMAL = EKSEN + """
float3 t = Tex.SampleGrad(TexSampler, uv, gx, gy).xyz * 2 - 1;
t.xy *= Guc;
if (a.z >= max(a.x, a.y)) return normalize(float3(t.xy + N.xy, abs(t.z) * N.z));
if (a.x >= a.y) return normalize(float3(t.xy + N.yz, abs(t.z) * N.x).zxy);
return normalize(float3(t.xy + N.xz, abs(t.z) * N.y).xzy);
"""
# Yılların izi: taştan taşa ton farkı, yağmurun indirdiği kara izler, liken, üstte ve dipte toprak. Gürültü dünya konumundan gelir.
IZ = """
struct Gurultu {
  float k(float3 p) { p = frac(p * 0.1031); p += dot(p, p.zyx + 31.32); return frac((p.x + p.y) * p.z); }
  float e(float2 p) {
    float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(k(i.xyx), k((i + float2(1, 0)).xyx), f.x), lerp(k((i + float2(0, 1)).xyx), k((i + float2(1, 1)).xyx), f.x), f.y);
  }
  float d(float3 p) {
    float3 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(k(i), k(i + float3(1, 0, 0)), f.x), lerp(k(i + float3(0, 1, 0)), k(i + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(k(i + float3(0, 0, 1)), k(i + float3(1, 0, 1)), f.x), lerp(k(i + float3(0, 1, 1)), k(i + float3(1, 1, 1)), f.x), f.y), f.z);
  }
} g;
float3 w = WP / 100; float3 c = Renk;
%s
float yan = 1 - abs(N.z);
float ince = %s;
float iz = %s;
c *= 1 + (buyuk - 0.5) * 0.5 + (orta - 0.5) * 0.25;
c *= lerp(float3(1, 1, 1), float3(1.03, 1.0, 0.95), smoothstep(0.4, 0.75, orta));
c *= 1 - 0.5 * Kir * yan * smoothstep(0.5, 0.82, iz);
c = lerp(c, c * 0.55 + float3(0.075, 0.072, 0.056), Liken * smoothstep(0.66, 0.78, ince + (buyuk - 0.5) * 0.3));
float3 toprak = float3(0.2, 0.17, 0.135);
c = lerp(c, toprak, 0.35 * Toz * smoothstep(0.5, 0.9, N.z) * smoothstep(0.1, 0.9, orta * 0.6 + buyuk * 0.4));
c = lerp(c, toprak, 0.6 * Toz * yan * (1 - smoothstep(0, 0.45 + 0.9 * orta, w.z)));
return c;
"""
# Telefon 3 boyutlu gürültünün ağırlığını kaldırmaz: düzlemde iki gürültü; liken yok, kara iz tek katman
# Benekler ve ince izler bir pikselden küçükken hesaplanmaz
IZ_TAM = IZ % ("""float buyuk = g.d(w * 0.28), orta = g.d(w * 1.3 + 7), benek = 0.5, incelik = 0.5;
float yakin = 1 - smoothstep(0.03, 0.06, max(length(ddx(w)), length(ddy(w))));
[branch] if (yakin > 0)
{
  benek = lerp(0.5, g.d(w * 7 + 3) * 0.55 + g.d(w * 19 + 5) * 0.45, yakin);
  incelik = lerp(0.5, g.d(float3(w.xy * 7, w.z * 0.35)), yakin);
}""", "benek", "g.d(float3(w.xy * 2.6, w.z * 0.16)) * 0.62 + incelik * 0.38")
IZ_TELEFON = IZ % ("float2 duz = abs(N.z) > 0.7 ? w.xy : float2(w.x + 0.55 * w.y, w.z); float buyuk = g.e(duz * 0.5), orta = buyuk;",
                   "0", "g.e(duz * float2(2.6, 0.16))")
# Yüzeye göre: kara iz, liken, toprak
ESKIME = {"CutBasalt": (0.6, 0.6, 0.7), "CutLimestone": (0.9, 0.25, 0.7), "CutAblak": (0.7, 0.35, 0.7), "Render": (0.8, 0.0, 0.9),
          "Earth": (0.0, 0.0, 0.0), "RoofTile": (0.5, 0.7, 0.0)}

# Burç gövdesi: doku silindirin çevresine Adet kez sarılır, taş sıraları dünyanın yüksekliğinde kalır; üstü düzdür
SARGI = """
float3 p = WP / (Metre * 100); float3 px = ddx(p), py = ddy(p);
bool ust = abs(N.z) > 0.7; float tur = Adet / 6.2831853; float r2 = max(dot(Yer.xy, Yer.xy), 1e-4);
float3 nx = ddx(Yer), ny = ddy(Yer);
float2 uv = ust ? p.xy : float2(atan2(Yer.y, Yer.x) * tur, p.z);
float2 gx = ust ? px.xy : float2((Yer.x * nx.y - Yer.y * nx.x) / r2 * tur, px.z);
float2 gy = ust ? py.xy : float2((Yer.x * ny.y - Yer.y * ny.x) / r2 * tur, py.z);
"""
SARGI_NORMAL = SARGI + """
float3 t = Tex.SampleGrad(TexSampler, uv, gx, gy).xyz * 2 - 1;
t.xy *= Guc;
if (ust) return normalize(float3(t.xy + N.xy, abs(t.z) * N.z));
return normalize(float3(-Yer.y, Yer.x, 0) / sqrt(r2) * t.x + float3(0, 0, t.y) + N * abs(t.z));
"""
# Dokunun bir burcu kaç kez sardığı; SurWalls yarıçapa en yakınını seçer
SARGILAR = 13, 18, 24, 32

# Köşe rengi: r ortam gölgesi, g taşın ya da tahtanın kendi tonu
RENK = """
float3 c = Doku.rgb;
c = lerp(dot(c, float3(0.3, 0.59, 0.11)).xxx, c, lerp(Doygunluk, Doygunluk2, Kose.b)) * lerp(Boya, Boya2, Kose.b);
return c * lerp(0.80, 1.18, Kose.g) * lerp(0.5, 1.0, Kose.r);
"""


def indir(ad, kisa):
    yol = os.path.join(INDIRILEN, f"{ad}_{kisa}_1k.jpg")
    if not os.path.exists(yol):
        def ac(url):
            return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "newroz-kit"}))
        with ac(f"https://api.polyhaven.com/files/{ad}") as y:
            liste = json.load(y)
        with ac(liste[HARITALAR[kisa]]["1k"]["jpg"]["url"]) as y:
            veri = y.read()
        os.makedirs(INDIRILEN, exist_ok=True)
        with open(yol + ".part", "wb") as f:
            f.write(veri)
        os.replace(yol + ".part", yol)
    return yol


def doku(ad, kisa):
    varlik_adi = f"T_{ad}_{kisa}"
    if kutup.does_asset_exist(f"{DOKULAR}/{varlik_adi}"):
        return unreal.load_asset(f"{DOKULAR}/{varlik_adi}")
    kaynak = indir(ad, kisa)
    g = unreal.AssetImportTask()
    # Varsayılan içe aktarma kaynağın tam yolunu varlığa yazar; bu fabrika yalnız dosya adını bırakır
    for k, v in {"filename": kaynak, "factory": unreal.TextureFactory(), "destination_path": DOKULAR, "destination_name": varlik_adi,
                 "automated": True, "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    araclar.import_asset_tasks([g])
    t = unreal.load_asset(f"{DOKULAR}/{varlik_adi}")
    t.get_editor_property("asset_import_data").scripted_add_filename(os.path.basename(kaynak), 0, "")
    if kisa != "diff":
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    kutup.save_loaded_asset(t)
    return t


def varlik(klasor, ad, sinif, fabrika):
    yol = f"{klasor}/{ad}"
    return unreal.load_asset(yol) if kutup.does_asset_exist(yol) else araclar.create_asset(ad, klasor, sinif, fabrika)


def dugum(m, sinif, x, y, **ayar):
    d = mel.create_material_expression(m, sinif, x, y)
    for k, v in ayar.items():
        d.set_editor_property(k, v)
    return d


def bagla(a, b, uc, cikis=""):
    if not mel.connect_material_expressions(a, cikis, b, uc):
        unreal.log_error(f"Yapi: {uc} baglanamadi")


def ozel(m, kod, x, y, cikti, girdiler):
    c = dugum(m, unreal.MaterialExpressionCustom, x, y, code=kod, output_type=cikti)
    liste = []
    for ad in girdiler:
        g = unreal.CustomInput()
        g.set_editor_property("input_name", ad)
        liste.append(g)
    c.set_editor_property("inputs", liste)
    for ad, d in girdiler.items():
        bagla(d[0], c, ad, d[1]) if isinstance(d, tuple) else bagla(d, c, ad)
    return c


def sayi(m, ad, deger, y):
    return dugum(m, unreal.MaterialExpressionScalarParameter, -1300, y, parameter_name=ad, default_value=deger)


def eskit(m, renk, wp=None, n=None):
    """renk düğümünün üstüne yılların izini bindirir, taban renge bağlar."""
    wp = wp or dugum(m, unreal.MaterialExpressionWorldPosition, 100, 500)
    n = n or dugum(m, unreal.MaterialExpressionVertexNormalWS, 100, 620)
    girdi = {"Renk": renk, "WP": wp, "N": n}
    for i, ad in enumerate(("Kir", "Liken", "Toz")):
        girdi[ad] = dugum(m, unreal.MaterialExpressionScalarParameter, 100, 740 + 100 * i, parameter_name=ad, default_value=0.5)
    sec = dugum(m, unreal.MaterialExpressionFeatureLevelSwitch, 700, 300, desc="Eskime")
    bagla(ozel(m, IZ_TAM, 400, 300, TUR.CMOT_FLOAT3, girdi), sec, "Default")
    bagla(ozel(m, IZ_TELEFON, 400, 500, TUR.CMOT_FLOAT3, girdi), sec, "ES3_1")
    mel.connect_material_property(sec, "", MP.MP_BASE_COLOR)


def duvar_malzemesi():
    """M_Surface'in kopyası, üstünde yılların izi."""
    yol = f"{MALZEMELER}/M_YapiDuvar"
    if kutup.does_asset_exist(yol):
        m = unreal.load_asset(yol)
        # İzin üstüne iz binmesin: kurulu olanın yalnız kodu yenilenir
        for d in mel.get_inputs_for_material_expression(m, mel.get_material_property_input_node(m, MP.MP_BASE_COLOR)):
            if d:
                d.set_editor_property("code", IZ_TAM if "w.xy * 7" in d.get_editor_property("code") else IZ_TELEFON)
        mel.recompile_material(m)
        kutup.save_loaded_asset(m, only_if_is_dirty=False)
        return m
    m = kutup.duplicate_asset(f"{KIT}/M_Surface", yol)
    eskit(m, mel.get_material_property_input_node(m, MP.MP_BASE_COLOR))
    mel.recompile_material(m)
    kutup.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def ana_malzeme(ad, dunya, varsayilan, sargi=False):
    """Parçaların ana malzemesi. dunya: doku dünya eksenlerinden gelir; değilse parçanın kendi dokusundan. sargi: silindire sarılır."""
    m = varlik(MALZEMELER, ad, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("tangent_space_normal", not dunya)
    kose = dugum(m, unreal.MaterialExpressionVertexColor, -900, -300)
    guc = sayi(m, "Guc", 1.0, 900)
    okunan = {}
    if dunya:
        wp = dugum(m, unreal.MaterialExpressionWorldPosition, -1300, 0)
        n = dugum(m, unreal.MaterialExpressionVertexNormalWS, -1300, 120)
        metre = sayi(m, "Metre", 1.6, 240)
        adet = sayi(m, "Adet", 13.0, 320) if sargi else None
        # Çevredeki yer yüzeyin yönünden değil konumundan okunur: silindirin kenarında yön dönüyor, taş sırası eğri akıyordu
        if sargi:
            yer = dugum(m, unreal.MaterialExpressionVertexInterpolator, -1150, 400)
            mel.connect_material_expressions(dugum(m, unreal.MaterialExpressionPreSkinnedPosition, -1300, 400), "", yer, "")
        ornekle, egim = (SARGI + "return Tex.SampleGrad(TexSampler, uv, gx, gy);", SARGI_NORMAL) if sargi else (ORNEK, NORMAL)
        for ad2, kisa, y in (("Renk", "diff", 0), ("ARM", "arm", 300), ("Normal", "nor", 600)):
            t = dugum(m, unreal.MaterialExpressionTextureObjectParameter, -1100, y, parameter_name=ad2, texture=doku(varsayilan, kisa),
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if kisa == "diff" else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
            girdi = {"Tex": t, "WP": wp, "N": n, "Metre": metre}
            if sargi:
                girdi["Adet"], girdi["Yer"] = adet, yer
            if ad2 == "Normal":
                girdi["Guc"] = guc
            okunan[ad2] = ozel(m, egim if ad2 == "Normal" else ornekle, -800, y, TUR.CMOT_FLOAT3 if ad2 == "Normal" else TUR.CMOT_FLOAT4, girdi)
    else:
        for ad2, kisa, y in (("Renk", "diff", 0), ("ARM", "arm", 300), ("Normal", "nor", 600)):
            t = dugum(m, unreal.MaterialExpressionTextureSampleParameter2D, -800, y, parameter_name=ad2, texture=doku(varsayilan, kisa),
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if kisa == "diff" else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
            okunan[ad2] = (t, "RGB")
        okunan["Normal"] = ozel(m, "float3 n = N * 2 - 1; return normalize(float3(n.xy * Guc, n.z));", -500, 600, TUR.CMOT_FLOAT3, {"N": okunan["Normal"], "Guc": guc})
    boya, boya2 = (dugum(m, unreal.MaterialExpressionVectorParameter, -900, y, parameter_name=p, default_value=unreal.LinearColor(1, 1, 1, 1)) for p, y in (("Boya", -700), ("Boya2", -500)))
    renk = (ozel(m, RENK, -300, 0, TUR.CMOT_FLOAT3, {"Doku": okunan["Renk"], "Boya": boya, "Boya2": boya2, "Kose": kose,
                                                                      "Doygunluk": sayi(m, "Doygunluk", 1.0, -200), "Doygunluk2": sayi(m, "Doygunluk2", 1.0, -100)}))
    if dunya:
        eskit(m, renk, wp, n)
    else:
        mel.connect_material_property(renk, "", MP.MP_BASE_COLOR)
    mel.connect_material_property(ozel(m, "return max(A.g, EnAz);", -300, 300, TUR.CMOT_FLOAT1, {"A": okunan["ARM"], "EnAz": sayi(m, "PuruzEnAz", 0.6, 400)}), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(ozel(m, "return A.r * lerp(0.6, 1.0, Kose.r);", -300, 450, TUR.CMOT_FLOAT1, {"A": okunan["ARM"], "Kose": kose}), "", MP.MP_AMBIENT_OCCLUSION)
    mel.connect_material_property(okunan["Normal"], "", MP.MP_NORMAL)
    mel.recompile_material(m)
    kutup.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def duz_malzeme():
    """Cam, demir, çömlek ve bakır: köşe renginin mavisi hangisi olduğunu söyler."""
    m = varlik(MALZEMELER, "M_YapiDuz", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    kose = dugum(m, unreal.MaterialExpressionVertexColor, -900, 0)
    def sec(yaz):
        return "float k = Kose.b * 3; return k < 0.5 ? %s : k < 1.5 ? %s : k < 2.5 ? %s : %s;" % tuple(yaz(d) for d in DUZ)
    renk = ozel(m, sec(lambda d: "float3(%g, %g, %g) * lerp(0.5, 1.0, Kose.r)" % d[0]), -500, 0, TUR.CMOT_FLOAT3, {"Kose": kose})
    mel.connect_material_property(renk, "", MP.MP_BASE_COLOR)
    mel.connect_material_property(ozel(m, sec(lambda d: "%g" % d[1]), -500, 200, TUR.CMOT_FLOAT1, {"Kose": kose}), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(ozel(m, sec(lambda d: "%.1f" % d[2]), -500, 400, TUR.CMOT_FLOAT1, {"Kose": kose}), "", MP.MP_METALLIC)
    mel.recompile_material(m)
    kutup.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def ornek(ana, ad, dokular=(), renkler=(), sayilar=()):
    mi = varlik(MALZEMELER, f"MI_{ad}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ana)
    for p, t in dict(dokular).items():
        mel.set_material_instance_texture_parameter_value(mi, p, t)
    for p, c in dict(renkler).items():
        mel.set_material_instance_vector_parameter_value(mi, p, unreal.LinearColor(*c, 1))
    for p, s in dict(sayilar).items():
        mel.set_material_instance_scalar_parameter_value(mi, p, s)
    mel.update_material_instance(mi)
    kutup.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


def duvar(ana, ad, kaynak, boya, doygunluk, metre, guc, leke, derin):
    d = {"BaseColor": doku(kaynak, "diff"), "Normal": doku(kaynak, "nor"), "ARM": doku(kaynak, "arm")}
    if derin:
        d["Height"] = doku(kaynak, "height")
    kir, liken, toz = ESKIME[ad]
    return ornek(ana, ad, d, {"Tint": boya}, {"Kir": kir, "Liken": liken, "Toz": toz, "Saturation": doygunluk, "TileMeters": metre, "NormalStrength": guc, "MacroAmount": leke, "DepthCm": derin})


def model(dosya, malzemeler):
    ad = os.path.splitext(dosya)[0]
    gecici = f"{MODELLER}/Gecici"
    g = unreal.AssetImportTask()
    for k, v in {"filename": os.path.join(KAYNAK, dosya), "destination_path": gecici, "automated": True, "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    araclar.import_asset_tasks([g])
    ham = [a for a in (unreal.load_asset(y) for y in kutup.list_assets(gecici, recursive=True)) if isinstance(a, unreal.StaticMesh)][0]
    # Yalnız ağın kendisi alınır; içe aktarmanın eklediği kaynak yolu ve yedek malzemeler geride kalır
    mesh = varlik(MODELLER, f"SM_{ad}", unreal.StaticMesh, None)
    adlar = [str(s.material_slot_name) for s in ham.static_materials]
    tanim = ham.get_static_mesh_description(0)
    yuvalar = []
    for a in adlar:
        s = unreal.StaticMaterial()
        s.set_editor_property("material_interface", malzemeler[a])
        s.set_editor_property("material_slot_name", a)
        yuvalar.append(s)
    mesh.set_editor_property("static_materials", yuvalar)
    mesh.build_from_static_mesh_descriptions([tanim], False, False)
    ayar = unreal.EditorStaticMeshLibrary.get_lod_build_settings(mesh, 0)
    ayar.set_editor_property("generate_lightmap_u_vs", False)
    ayar.set_editor_property("recompute_normals", False)
    ayar.set_editor_property("recompute_tangents", True)
    unreal.EditorStaticMeshLibrary.set_lod_build_settings(mesh, 0, ayar)
    ucgen = mesh.get_num_triangles(0)
    # Uzak modeli yok: üçgenleri az, her basamak ise telefonda ayrı bir çizim çağrısı
    mesh.set_editor_property("lod_group", "None")
    # Çarpışmayı SurCity görünmez kutularla kendi koyar
    mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    kutup.save_loaded_asset(mesh, only_if_is_dirty=False)
    k = mesh.get_bounding_box()
    unreal.log(f"Yapi: {ad} {ucgen} ucgen, LOD {mesh.get_num_lods()}, yuva {adlar}, {k.min} {k.max}")
    kutup.delete_directory(gecici)


def main():
    yuzey = duvar_malzemesi()
    for ad, ayar in DUVARLAR.items():
        duvar(yuzey, ad, *ayar)
    for ad, (*ayar, ak, sira) in SERITLER.items():
        mi = duvar(yuzey, ad, *ayar)
        mel.set_material_instance_vector_parameter_value(mi, "BandTint", unreal.LinearColor(*ak, 1))
        for p, d in (("Banding", 1.0), ("BandMeters", sira)):
            mel.set_material_instance_scalar_parameter_value(mi, p, d)
        mel.update_material_instance(mi)
        kutup.save_loaded_asset(mi, only_if_is_dirty=False)
    tas = ana_malzeme("M_YapiTas", True, "rock_surface")
    sarili = ana_malzeme("M_YapiBurc", True, "stone_wall_05", True)
    for adet in SARGILAR:
        ornek(sarili, f"RoundBasalt{adet}", (), {"Boya": (0.86, 0.855, 0.86), "Boya2": (0.86, 0.855, 0.86)},
              {"Doygunluk": 0.45, "Doygunluk2": 0.45, "PuruzEnAz": 0.65, "Guc": 0.65, "Metre": 2.055, "Adet": adet, "Kir": 0.6, "Liken": 0.6, "Toz": 0.7})
    giyim = ana_malzeme("M_YapiParca", False, "rough_wood")
    (boya, doy), (boya2, doy2) = TAS
    malzemeler = {"Tas": ornek(tas, "YapiTas", (), {"Boya": boya, "Boya2": boya2}, {"Doygunluk": doy, "Doygunluk2": doy2, "PuruzEnAz": 0.65}), "Duz": duz_malzeme()}
    # Sütun gövdesi perdahlıdır: aynı taş, daha sakin yüzey
    ornek(tas, "YapiSutun", (), {"Boya": boya2, "Boya2": boya2}, {"Doygunluk": doy2, "Doygunluk2": doy2, "PuruzEnAz": 0.6, "Guc": 0.3, "Liken": 0.1})
    boya, doy = KURSUN
    malzemeler["Kursun"] = ornek(tas, "YapiKursun", (), {"Boya": boya, "Boya2": boya}, {"Doygunluk": doy, "Doygunluk2": doy, "PuruzEnAz": 0.45, "Guc": 0.35, "Metre": 2.4, "Kir": 0.7, "Liken": 0.1, "Toz": 0.3})
    for ad, (kaynak, boya, boya2, doy, puruz) in GIYDIRME.items():
        malzemeler[ad] = ornek(giyim, f"Yapi{ad}", {"Renk": doku(kaynak, "diff"), "ARM": doku(kaynak, "arm"), "Normal": doku(kaynak, "nor")},
                               {"Boya": boya, "Boya2": boya2 or boya}, {"Doygunluk": doy, "Doygunluk2": doy, "PuruzEnAz": puruz})
    for ad, mi in HAZIR.items():
        malzemeler[ad] = unreal.load_asset(f"{KIT}/{mi}")
    # YAPI_PARCA yalnız adı geçen parçaları aktarır; "-" hiçbirini
    secim = os.environ.get("YAPI_PARCA", "").split()
    for dosya in sorted(os.listdir(KAYNAK)):
        if dosya.endswith(".glb") and (not secim or dosya[:-4] in secim):
            model(dosya, malzemeler)
    unreal.log("Yapi: hazir")


if __name__ == "__main__":
    main()
