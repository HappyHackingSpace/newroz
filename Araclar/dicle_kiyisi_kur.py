"""
Dicle kıyısının (#103) dokularını, malzemelerini ve modellerini /Game/Modeller/Dicle altına kurar.
Modeller Araclar/dicle_modelleri.py çıktısı, dokular Poly Haven'dan (CC0; Kaynaklar/Dokular/KAYNAK.md).
Nereye ne konacağı Veri/dicleKiyisi.json'da; harita dosyasına dokunmaz.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/dicle_kiyisi_kur.py -AllowCommandletRendering
"""
import json
import os
import urllib.request

import unreal

KLASOR = "/Game/Modeller/Dicle"
DOKULAR = "/Game/Malzemeler/Dokular"
PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
KAYNAK = os.path.join(PROJE, "Kaynaklar", "Modeller", "dicle_kiyisi")
INDIRILEN = os.path.join(PROJE, "Saved", "Downloads")

mel = unreal.MaterialEditingLibrary
kutup = unreal.EditorAssetLibrary
araclar = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
TUR = unreal.CustomMaterialOutputType
HARITALAR = {"diff": "Diffuse", "nor": "nor_dx", "arm": "arm"}

# Yüzey: (Poly Haven dokusu, renk, doygunluk, normal gücü). Bazalt surlardakiyle aynı koyulukta
YUZEYLER = {
    "Kaya": ("rock_face_03", (0.155, 0.15, 0.147), 0.18, 1.2),
    "Tas": ("castle_wall_slates", (0.09, 0.087, 0.083), 0.12, 1.1),
    "Ahsap": ("rough_wood", (0.80, 0.70, 0.58), 1.0, 1.0),
    "Deri": ("brown_leather", (0.85, 0.72, 0.58), 0.8, 1.0),
    "Cakil": ("rocky_trail", (0.36, 0.33, 0.29), 0.75, 1.0),
    "Bez": ("hessian_230", (0.75, 0.68, 0.56), 0.8, 1.0),
    "Demir": ("rock_face_03", (0.08, 0.07, 0.065), 0.2, 0.4),
    "Karanlik": ("rock_face_03", (0.01, 0.01, 0.01), 0.0, 0.2),
}

RENK = """
float3 c = lerp(dot(Doku.rgb, float3(0.3, 0.59, 0.11)).xxx, Doku.rgb, Doygunluk) * Renk;
// Yosun dokunun girintilerine tutunur
float y = saturate(Kose.b * 1.6 - Doku.g * 0.9);
c = lerp(c, float3(0.020, 0.027, 0.009) * (0.5 + 2.0 * Doku.g), y * 0.75);
c *= lerp(1.0, 0.42, Kose.g);
// Köşeye pişirilmiş ortam gölgesi; ışık hesabı da kararttığı için yarı güçte
return c * lerp(0.6, 1.0, Kose.r);
"""

SELALE = """
// Akışla inen, boyuna uzamış köpük lifleri
struct FG {
  float h(float2 p) {
    uint2 q = uint2(int2(p) + 65536) * uint2(1597334673u, 3812015801u);
    uint k = (q.x ^ q.y) * 1597334673u;
    return float((k ^ (k >> 15)) & 65535u) / 65535.0;
  }
  float n(float2 p) {
    float2 i = floor(p), f = saturate(p - i), u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(h(i), h(i + float2(1, 0)), u.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), u.x), u.y);
  }
} g;
// Bütün hızlar tam sayı: gürültünün adresi 600 saniyede bir başa sarar, su sıçramaz
float t = fmod(Zaman, 600.0);
float a = g.n(float2(UV.x * 7.0, UV.y * 1.1 - t * 4.0)) * 0.45
  + g.n(float2(UV.x * 17.0 + 3.1, UV.y * 2.6 - t * 9.0)) * 0.33
  + g.n(float2(UV.x * 39.0 + 7.7, UV.y * 6.0 - t * 18.0)) * 0.22;
float opak = saturate((a - lerp(0.42, 0.22, Kose.g)) * lerp(3.0, 4.0, Kose.g)) * Kose.r;
return float2(opak, a);
"""

PATIKA = """
struct FG {
  float h(float2 p) {
    uint2 q = uint2(int2(floor(p)) + 65536) * uint2(1597334673u, 3812015801u);
    uint k = (q.x ^ q.y) * 1597334673u;
    return float((k ^ (k >> 15)) & 65535u) / 65535.0;
  }
  float n(float2 p) {
    float2 i = floor(p), f = p - i, u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(h(i), h(i + float2(1, 0)), u.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), u.x), u.y);
  }
} g;
// Kose.r yolun ortasında 1, kenarında 0
float k = Kose.r + (g.n(UV * 1.3) - 0.5) * 0.55 + (g.n(UV * 6.0) - 0.5) * 0.35 + (Doku.g - 0.2) * 0.5;
return smoothstep(0.22, 0.62, k);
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
    varlik = f"T_{ad}_{kisa}"
    if kutup.does_asset_exist(f"{DOKULAR}/{varlik}"):
        return unreal.load_asset(f"{DOKULAR}/{varlik}")
    kaynak = indir(ad, kisa)
    g = unreal.AssetImportTask()
    # Varsayılan içe aktarma kaynağın tam yolunu varlığa yazar; bu fabrika yalnız dosya adını bırakır
    for k, v in {"filename": kaynak, "factory": unreal.TextureFactory(), "destination_path": DOKULAR, "destination_name": varlik,
                 "automated": True, "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    araclar.import_asset_tasks([g])
    t = unreal.load_asset(f"{DOKULAR}/{varlik}")
    t.get_editor_property("asset_import_data").scripted_add_filename(os.path.basename(kaynak), 0, "")
    if kisa != "diff":
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    kutup.save_loaded_asset(t)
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
        unreal.log_error(f"Dicle kiyisi: {uc} baglanamadi")


def ozel(m, kod, y, cikti, girdiler):
    c = dugum(m, unreal.MaterialExpressionCustom, -400, y, code=kod, output_type=cikti)
    liste = []
    for ad in girdiler:
        g = unreal.CustomInput()
        g.set_editor_property("input_name", ad)
        liste.append(g)
    c.set_editor_property("inputs", liste)
    for ad, d in girdiler.items():
        bagla(d[0], c, ad, d[1]) if isinstance(d, tuple) else bagla(d, c, ad)
    return c


def ornek(m, ad, y, t):
    normal = ad != "Renk"
    return dugum(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, y, parameter_name=ad, texture=t,
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS if normal else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)


def yeni_malzeme(ad):
    m = varlik(ad, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    return m


def bitir(m):
    mel.recompile_material(m)
    kutup.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def sayi(m, ad, deger, y):
    return dugum(m, unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=ad, default_value=deger)


def yuzey_malzemesi():
    m = yeni_malzeme("M_DicleKiyi")
    m.set_editor_property("used_with_instanced_static_meshes", True)
    kose = dugum(m, unreal.MaterialExpressionVertexColor, -900, -300)
    renk, arm, nor = (ornek(m, a, y, doku("rock_face_03", k)) for a, y, k in (("Renk", 0, "diff"), ("ARM", 300, "arm"), ("Normal", 600, "nor")))
    c = ozel(m, RENK, 0, TUR.CMOT_FLOAT3, {
        "Doku": (renk, "RGB"), "Kose": kose, "Doygunluk": sayi(m, "Doygunluk", 1.0, -100),
        "Renk": dugum(m, unreal.MaterialExpressionVectorParameter, -900, -500, parameter_name="Boya", default_value=unreal.LinearColor(1, 1, 1, 1))})
    mel.connect_material_property(c, "", MP.MP_BASE_COLOR)
    p = ozel(m, "return lerp(max(A.g, 0.45), 0.16, Kose.g);", 300, TUR.CMOT_FLOAT1, {"A": (arm, "RGB"), "Kose": kose})
    mel.connect_material_property(p, "", MP.MP_ROUGHNESS)
    g = ozel(m, "return A.r;", 450, TUR.CMOT_FLOAT1, {"A": (arm, "RGB")})
    mel.connect_material_property(g, "", MP.MP_AMBIENT_OCCLUSION)
    n = ozel(m, "float3 n = N * 2 - 1; return normalize(float3(n.xy * Guc, n.z));", 600, TUR.CMOT_FLOAT3,
             {"N": (nor, "RGB"), "Guc": sayi(m, "Guc", 1.0, 900)})
    mel.connect_material_property(n, "", MP.MP_NORMAL)
    return bitir(m)


def yuzey(ana, ad, kaynak, boya, doygunluk, guc):
    mi = varlik(f"MI_Dicle{ad}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ana)
    for p, kisa in (("Renk", "diff"), ("ARM", "arm"), ("Normal", "nor")):
        mel.set_material_instance_texture_parameter_value(mi, p, doku(kaynak, kisa))
    mel.set_material_instance_vector_parameter_value(mi, "Boya", unreal.LinearColor(*boya, 1))
    mel.set_material_instance_scalar_parameter_value(mi, "Doygunluk", doygunluk)
    mel.set_material_instance_scalar_parameter_value(mi, "Guc", guc)
    mel.update_material_instance(mi)
    kutup.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


def selale_malzemesi():
    m = yeni_malzeme("M_Selale")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    a = ozel(m, SELALE, 0, TUR.CMOT_FLOAT2, {"UV": dugum(m, unreal.MaterialExpressionTextureCoordinate, -900, 0),
                                             "Zaman": dugum(m, unreal.MaterialExpressionTime, -900, 100),
                                             "Kose": dugum(m, unreal.MaterialExpressionVertexColor, -900, 200)})
    c = ozel(m, "return lerp(float3(0.30, 0.37, 0.37), float3(0.80, 0.84, 0.85), saturate(A.y * 1.5 - 0.3));", 0, TUR.CMOT_FLOAT3, {"A": a})
    o = ozel(m, "return A.x;", 300, TUR.CMOT_FLOAT1, {"A": a})
    mel.connect_material_property(c, "", MP.MP_BASE_COLOR)
    mel.connect_material_property(o, "", MP.MP_OPACITY)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 400, r=0.35), "", MP.MP_ROUGHNESS)
    return bitir(m)


def patika_malzemesi():
    m = yeni_malzeme("M_Patika")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("dithered_lod_transition", False)
    uv = dugum(m, unreal.MaterialExpressionTextureCoordinate, -1300, 0)
    olcek = dugum(m, unreal.MaterialExpressionMultiply, -1100, 0, const_b=0.5)
    bagla(uv, olcek, "A")
    renk, arm, nor = (ornek(m, a, y, doku("rocky_trail", k)) for a, y, k in (("Renk", 0, "diff"), ("ARM", 300, "arm"), ("Normal", 600, "nor")))
    for d in (renk, arm, nor):
        bagla(olcek, d, "UVs")
    kose = dugum(m, unreal.MaterialExpressionVertexColor, -900, -300)
    mel.connect_material_property(ozel(m, "return Doku.rgb * Boya * lerp(0.8, 1.1, Kose.r);", 0, TUR.CMOT_FLOAT3, {"Doku": (renk, "RGB"), "Kose": kose,
        "Boya": dugum(m, unreal.MaterialExpressionVectorParameter, -900, -500, parameter_name="Boya", default_value=unreal.LinearColor(0.36, 0.33, 0.29, 1))}), "", MP.MP_BASE_COLOR)
    # Alçak güneşte toprak parlayıp ağarmasın
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -200, 100, r=0.15), "", MP.MP_SPECULAR)
    maske = ozel(m, PATIKA, 200, TUR.CMOT_FLOAT1, {"UV": uv, "Kose": kose, "Doku": (renk, "RGB")})
    titret = dugum(m, unreal.MaterialExpressionMaterialFunctionCall, -200, 200,
                   material_function=unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA"))
    bagla(maske, titret, "Alpha Threshold")
    mel.connect_material_property(titret, "", MP.MP_OPACITY_MASK)
    mel.connect_material_property(ozel(m, "return max(A.g, 0.7) * Puruz;", 300, TUR.CMOT_FLOAT1, {"A": (arm, "RGB"), "Puruz": sayi(m, "Puruz", 1.0, 900)}), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(ozel(m, "return N * 2 - 1;", 600, TUR.CMOT_FLOAT3, {"N": (nor, "RGB")}), "", MP.MP_NORMAL)
    return bitir(m)


def camur_malzemesi(patika):
    """Derenin iki yanındaki ıslak toprak."""
    mi = varlik("MI_DereKiyisi", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, patika)
    mel.set_material_instance_vector_parameter_value(mi, "Boya", unreal.LinearColor(0.085, 0.073, 0.058, 1))
    mel.set_material_instance_scalar_parameter_value(mi, "Puruz", 0.95)
    mel.update_material_instance(mi)
    kutup.save_loaded_asset(mi, only_if_is_dirty=False)


def dere_malzemesi():
    mi = varlik("MI_Dere", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, unreal.load_asset("/Game/Efektler/Su/M_Dicle"))
    mel.set_material_instance_scalar_parameter_value(mi, "Dalga", 0.34)
    mel.set_material_instance_vector_parameter_value(mi, "Derin", unreal.LinearColor(0.022, 0.034, 0.026, 1))
    mel.update_material_instance(mi)
    kutup.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


def model(dosya, malzemeler):
    ad = os.path.splitext(dosya)[0]
    g = unreal.AssetImportTask()
    for k, v in {"filename": os.path.join(KAYNAK, dosya), "destination_path": f"{KLASOR}/Gecici", "automated": True, "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    araclar.import_asset_tasks([g])
    ham = [a for a in (unreal.load_asset(y) for y in kutup.list_assets(f"{KLASOR}/Gecici", recursive=True)) if isinstance(a, unreal.StaticMesh)][0]
    # Yalnız ağın kendisi alınır; içe aktarmanın eklediği kaynak yolu ve yedek malzemeler geride kalır
    mesh = varlik(ad, unreal.StaticMesh, None)
    adlar = [str(s.material_slot_name) for s in ham.static_materials]
    tanim = ham.get_static_mesh_description(0)
    yuvalar = []
    for a in adlar:
        s = unreal.StaticMaterial()
        s.set_editor_property("material_interface", malzemeler[a])
        s.set_editor_property("material_slot_name", a)
        yuvalar.append(s)
    mesh.set_editor_property("static_materials", yuvalar)
    ayar = unreal.EditorStaticMeshLibrary.get_lod_build_settings(ham, 0)
    mesh.build_from_static_mesh_descriptions([tanim], False, False)
    ayar.set_editor_property("generate_lightmap_u_vs", False)
    ayar.set_editor_property("recompute_normals", False)
    ayar.set_editor_property("recompute_tangents", True)
    unreal.EditorStaticMeshLibrary.set_lod_build_settings(mesh, 0, ayar)
    ucgen = mesh.get_num_triangles(0)
    if ucgen > 3000 and "Suyu" not in ad:
        # Uzaktan bakınca inceltilmiş hâli çizilsin; oranları motorun kendi grubu belirler
        # (değer değişmezse motor yeniden inceltmiyor, o yüzden önce boşaltılır)
        mesh.set_editor_property("lod_group", "None")
        mesh.set_editor_property("lod_group", "LargeProp")
    govde = mesh.get_editor_property("body_setup")
    govde.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    kutup.save_loaded_asset(mesh, only_if_is_dirty=False)
    k = mesh.get_bounding_box()
    unreal.log(f"Dicle kiyisi: {ad} {ucgen} ucgen, LOD {mesh.get_num_lods()}, yuva {adlar}, {k.min} {k.max}")
    kutup.delete_directory(f"{KLASOR}/Gecici")


def main():
    ana = yuzey_malzemesi()
    malzemeler = {ad: yuzey(ana, ad, *ayar) for ad, ayar in YUZEYLER.items()}
    malzemeler["Su"] = dere_malzemesi()
    malzemeler["Kopuk"] = selale_malzemesi()
    camur_malzemesi(patika_malzemesi())
    for dosya in sorted(os.listdir(KAYNAK)):
        if dosya.endswith(".glb"):
            model(dosya, malzemeler)
    unreal.log("Dicle kiyisi: hazir")


main()
