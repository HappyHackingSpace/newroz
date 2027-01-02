"""
Köylerin, obaların ve sürülerin modellerini içeri aktarır (#105).
Kaynak: Kaynaklar/Modeller/koy (Araclar/koy_modelleri.py) ve Kaynaklar/Modeller/suru (Araclar/suru_modelleri.py).
Çıktı: Content/Modeller/Koy ve Content/Hayvanlar/Suru. Source/Newroz/Koyler.cpp ile Suruler.cpp kullanır.

  UnrealEditor-Cmd.exe <Modules'suz Newroz.uproject kopyası> -run=pythonscript -script="Araclar/koy_kur.py" -unattended

KOY_PARCA yalnız adı geçenleri aktarır: "koy" ya da "suru". Malzeme işlevleri Araclar/yapi_kur.py'den gelir.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Araclar"))
import yapi_kur as yk
from yapi_kur import MP, TUR, araclar, bagla, dugum, kutup, mel, ornek, ozel, varlik

KOY, SURU = "/Game/Modeller/Koy", "/Game/Hayvanlar/Suru"
MODELLER = os.path.join(yk.KOK, "Kaynaklar", "Modeller")
ag = unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
# Kendi dokusunu taşıyan yüzeyler: doku, boya, doygunluk, en az pürüz. Ötekiler şehrin yapılarıyla ortak.
GIYDIRME = {"KoyMoloz": ("broken_wall", (0.50, 0.50, 0.535), 0.55, 0.75), "KoyKil": ("hessian_230", (0.085, 0.072, 0.062), 0.6, 0.9),
            "KoyHasir": ("hessian_230", (0.92, 0.84, 0.64), 0.9, 0.85), "KoySaman": ("brown_mud_dry", (2.35, 2.1, 1.5), 0.8, 0.85), "KoyTezek": ("brown_mud_dry", (0.85, 0.78, 0.62), 1.0, 0.9)}
ORTAK = {"Kerpic": "MI_YapiKerpic", "Ahsap": "MI_YapiAhsap", "Toprak": "MI_YapiToprak", "Bez": "MI_YapiBez", "Tas": "MI_YapiTas", "Duz": "M_YapiDuz"}
# Uzaktaki ayrıntı basamakları: (kalan üçgen, ekrandaki boy). Çarpışma: ağın kendisi, kutu ya da yok
MODEL = {
    "KoyEvTek": (((0.5, 0.18),), "ag"), "KoyEvBazalt": (((0.5, 0.2),), "ag"), "KoyEvIki": (((0.5, 0.2),), "ag"), "KoyAhir": (((0.5, 0.18),), "ag"),
    "KoyKuruDuvar": (((0.4, 0.12), (0.12, 0.05)), "kutu"), "KilCadir": (((0.45, 0.2),), "yok"), "KoyTezek": (((0.35, 0.12), (0.12, 0.05)), "kutu"),
    "KoyOdun": (((0.4, 0.12),), "kutu"), "KoySaman": (((0.4, 0.12),), "kutu"), "KoyYalak": ((), "kutu"), "KoyYayik": ((), "yok"), "KoyOcak": (((0.4, 0.1),), "kutu"), "KoyKuyu": (((0.4, 0.15),), "kutu"),
}

KLIP = """
struct Oku {
  Texture2D t; SamplerState s; float u;
  float3 satir(float k) { return t.SampleLevel(s, float2(u, (k + 0.5) / 48), 0).xyz; }
  float3 klip(float bas, float evre) { float f = frac(evre) * 16, i = floor(f); return lerp(satir(bas + i), satir(bas + fmod(i + 1, 16)), f - i); }
} o;
o.t = Tex; o.s = TexSampler; o.u = UV.x;
float3 d = 0;
if (Yuru > 0.001) d += Yuru * o.klip(0, Evre);
if (Otla > 0.001) d += Otla * o.klip(16, Agir);
if (Yuru + Otla < 0.999) d += (1 - Yuru - Otla) * o.klip(32, Agir);
return d;
"""


def glb(dosya, hedef):
    g = unreal.AssetImportTask()
    for k, v in {"filename": dosya, "destination_path": hedef, "automated": True, "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    araclar.import_asset_tasks([g])
    return sorted((a for a in (unreal.load_asset(y) for y in kutup.list_assets(hedef, recursive=True)) if isinstance(a, unreal.StaticMesh)), key=lambda a: a.get_name())


def kur(ad, klasor, hamlar, malzemeler, gecici):
    """İçeri alınan ağları tek modelin ayrıntı basamakları yapar; içe aktarmanın öteki varlıkları atılır."""
    mesh = varlik(klasor, ad, unreal.StaticMesh, None)
    yuvalar = []
    for s in hamlar[0].static_materials:
        y = unreal.StaticMaterial()
        y.set_editor_property("material_interface", malzemeler[""] if "" in malzemeler else malzemeler[str(s.material_slot_name)])
        y.set_editor_property("material_slot_name", s.material_slot_name)
        yuvalar.append(y)
    mesh.set_editor_property("static_materials", yuvalar)
    mesh.build_from_static_mesh_descriptions([h.get_static_mesh_description(0) for h in hamlar], False, False)
    mesh.set_editor_property("lod_group", "None")
    for k in range(len(hamlar)):
        a = ag.get_lod_build_settings(mesh, k)
        for p, v in {"generate_lightmap_u_vs": False, "recompute_normals": False, "recompute_tangents": True, "use_full_precision_u_vs": len(hamlar) > 1}.items():
            a.set_editor_property(p, v)
        ag.set_lod_build_settings(mesh, k, a)
    return mesh


def bitir(mesh, ad, gecici):
    if not kutup.save_loaded_asset(mesh, only_if_is_dirty=False):
        raise RuntimeError(f"{ad} kaydedilemedi")
    k = mesh.get_bounding_box()
    unreal.log(f"Koy: {ad} ucgen {[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]} yuva {len(mesh.static_materials)} [{k.min.x:.0f} {k.min.y:.0f} {k.min.z:.0f}] [{k.max.x:.0f} {k.max.y:.0f} {k.max.z:.0f}]")
    kutup.delete_directory(gecici)


def koyler():
    ana = unreal.load_asset(f"{yk.MALZEMELER}/M_YapiParca")
    yk.MALZEMELER, eski = KOY, yk.MALZEMELER
    malzemeler = {}
    for ad, (kaynak, boya, doy, puruz) in GIYDIRME.items():
        malzemeler[ad[3:]] = ornek(ana, ad, {"Renk": yk.doku(kaynak, "diff"), "ARM": yk.doku(kaynak, "arm"), "Normal": yk.doku(kaynak, "nor")},
                                   {"Boya": boya, "Boya2": boya}, {"Doygunluk": doy, "Doygunluk2": doy, "PuruzEnAz": puruz})
    for ad, mi in ORTAK.items():
        malzemeler[ad] = unreal.load_asset(f"{eski}/{mi}")
    malzemeler["Kilim"], malzemeler["Su"] = unreal.load_asset(f"{yk.KIT}/MI_Kilim"), unreal.load_asset(f"{yk.KIT}/MI_Water")
    # Üstüne gerili kumaş iki yandan da görünür; model zaten çift yüzlü
    for ad, (basamak, carpisma) in MODEL.items():
        gecici = f"{KOY}/Gecici"
        mesh = kur(f"SM_{ad}", KOY, glb(os.path.join(MODELLER, "koy", ad + ".glb"), gecici)[:1], malzemeler, gecici)
        if basamak:
            o = unreal.StaticMeshReductionOptions()
            o.set_editor_property("auto_compute_lod_screen_size", False)
            liste = []
            for pay, ekran in ((1.0, 1.0),) + basamak:
                b = unreal.StaticMeshReductionSettings()
                b.set_editor_property("percent_triangles", pay)
                b.set_editor_property("screen_size", ekran)
                liste.append(b)
            o.set_editor_property("reduction_settings", liste)
            ag.set_lods(mesh, o)
        govde = mesh.get_editor_property("body_setup")
        ag.remove_collisions_with_notification(mesh, False)
        if carpisma == "kutu":
            ag.add_simple_collisions_with_notification(mesh, unreal.ScriptCollisionShapeType.BOX, False)
        govde.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE if carpisma == "ag" else unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        bitir(mesh, ad, gecici)


def suru_dokusu(ad, dosya, tur):
    g = unreal.AssetImportTask()
    for k, v in {"filename": os.path.join(MODELLER, "suru", dosya), "factory": unreal.TextureFactory(), "destination_path": SURU, "destination_name": ad,
                 "automated": True, "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    araclar.import_asset_tasks([g])
    t = unreal.load_asset(f"{SURU}/{ad}")
    t.get_editor_property("asset_import_data").scripted_add_filename(dosya, 0, "")
    C = unreal.TextureCompressionSettings
    ayar = {"renk": {"srgb": True, "compression_settings": C.TC_DEFAULT}, "kabartma": {"srgb": False, "compression_settings": C.TC_NORMALMAP}}.get(
        tur, {"srgb": False, "compression_settings": C.TC_HDR, "filter": unreal.TextureFilter.TF_NEAREST, "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
              "never_stream": True, "lod_group": unreal.TextureGroup.TEXTUREGROUP_16_BIT_DATA, "power_of_two_mode": unreal.TexturePowerOfTwoSetting.NONE})
    for k, v in ayar.items():
        t.set_editor_property(k, v)
    if not kutup.save_loaded_asset(t, only_if_is_dirty=False):
        raise RuntimeError(f"{ad} kaydedilemedi")
    return t


def suru_malzemesi(dokular):
    """Köşeler yerini dokudan alır. Sürüden gelen sayılar: yürüyüş evresi, yürüme ve otlama payı, ağır evre, tüyün boyası."""
    m = varlik(SURU, "M_Suru", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    m.set_editor_property("tangent_space_normal", False)
    S = unreal.MaterialSamplerType
    uv = dugum(m, unreal.MaterialExpressionTextureCoordinate, -1400, 500, coordinate_index=1)
    sayilar = {ad: dugum(m, unreal.MaterialExpressionPerInstanceCustomData, -1400, 600 + 90 * i, data_index=i, const_default_value=v)
               for i, (ad, v) in enumerate((("Evre", 0.0), ("Yuru", 0.0), ("Otla", 1.0), ("Agir", 0.0)))}

    def oyna(param, y):
        t = dugum(m, unreal.MaterialExpressionTextureObjectParameter, -1400, y, parameter_name=param, texture=dokular[param], sampler_type=S.SAMPLERTYPE_LINEAR_COLOR)
        c = ozel(m, KLIP, -1000, y, TUR.CMOT_FLOAT3, {"Tex": t, "UV": uv, **sayilar})
        d = dugum(m, unreal.MaterialExpressionTransform, -750, y, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE,
                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        bagla(c, d, "")
        return d
    mel.connect_material_property(oyna("Hareket", 1000), "", MP.MP_WORLD_POSITION_OFFSET)
    fark = dugum(m, unreal.MaterialExpressionVertexInterpolator, -550, 1200)
    bagla(oyna("Yon", 1200), fark, "")
    boya = dugum(m, unreal.MaterialExpressionVertexInterpolator, -900, -250)
    bagla(dugum(m, unreal.MaterialExpressionPerInstanceCustomData3Vector, -1200, -250, data_index=4, const_default_value=unreal.LinearColor(0.8, 0.74, 0.62, 1)), boya, "")
    renk = dugum(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, 0, parameter_name="Renk", texture=dokular["Renk"], sampler_type=S.SAMPLERTYPE_COLOR)
    mel.connect_material_property(ozel(m, "return Doku.rgb * lerp(float3(1, 1, 1), Boya, Doku.a);", -500, 0, TUR.CMOT_FLOAT3, {"Doku": (renk, "RGBA"), "Boya": boya}), "", MP.MP_BASE_COLOR)
    kab = dugum(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, 300, parameter_name="Kabartma", texture=dokular["Kabartma"], sampler_type=S.SAMPLERTYPE_NORMAL)
    dunya = dugum(m, unreal.MaterialExpressionTransform, -650, 300, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT,
                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    bagla(kab, dunya, "", "RGB")
    mel.connect_material_property(ozel(m, "return normalize(N + Fark);", -400, 300, TUR.CMOT_FLOAT3, {"N": dunya, "Fark": fark}), "", MP.MP_NORMAL)
    for deger, uc in ((0.92, MP.MP_ROUGHNESS), (0.15, MP.MP_SPECULAR)):
        mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -400, 150, r=deger), "", uc)
    mel.recompile_material(m)
    if not kutup.save_loaded_asset(m, only_if_is_dirty=False):
        raise RuntimeError("M_Suru kaydedilemedi")
    return m


def suruler():
    ana = None
    for ad in ("Koyun", "Koc", "Kuzu", "Keci"):
        d = {"Renk": suru_dokusu(f"T_{ad}Renk", f"{ad}_renk.png", "renk"), "Kabartma": suru_dokusu(f"T_{ad}Kabartma", f"{ad}_kabartma.png", "kabartma"),
             "Hareket": suru_dokusu(f"T_{ad}Hareket", f"{ad}_hareket.exr", "veri"), "Yon": suru_dokusu(f"T_{ad}Yon", f"{ad}_yon.exr", "veri")}
        ana = ana or suru_malzemesi(d)
        yk.MALZEMELER = SURU
        mi = ornek(ana, ad, d)
        gecici = f"{SURU}/Gecici"
        hamlar = glb(os.path.join(MODELLER, "suru", ad + ".glb"), gecici)
        mesh = kur(f"SM_{ad}", SURU, hamlar, {"": mi}, gecici)
        ag.set_lod_screen_sizes(mesh, [1.0, 0.09, 0.03])
        # Otlayan baş ve açılan bacak duran modelin kutusundan taşar
        mesh.set_editor_property("positive_bounds_extension", unreal.Vector(35, 15, 10))
        mesh.set_editor_property("negative_bounds_extension", unreal.Vector(35, 15, 10))
        ag.remove_collisions_with_notification(mesh, False)
        bitir(mesh, ad, gecici)


secim = os.environ.get("KOY_PARCA", "koy suru").split()
if "koy" in secim:
    koyler()
if "suru" in secim:
    suruler()
unreal.log("Koy: hazir")
