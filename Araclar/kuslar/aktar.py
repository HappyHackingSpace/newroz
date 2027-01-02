"""Kuşların modellerini ve dokularını /Game/Hayvanlar/Kuslar altına aktarır, malzemelerini kurar.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/kuslar/aktar.py" -unattended -nosplash -AllowCommandletRendering

Önce doku.py ve model.py çalışmış, çıktıları Kaynaklar/Modeller/kuslar içinde olmalı.
Bütün kuşlar tek ana malzemeyle (M_Kus) çizilir. Kanat çırpma, yem yeme ve adım köşe kaydırmayla (World Position Offset)
yapılır, bu yüzden sürüler örneklemeyle (instancing) tek seferde çizilebilir. Örnek başına sekiz sayı:
  0 çırpışın yeri (0-1)   1 uçarken çırpma gücü, dururken eğilme (-1 baş geride, 1 gaga yerde)   2 adım (radyan)
  3 başın ileri kayması (cm)   4-6 tüy rengi   7 rengin payı
"""

import math
import os
import sys

import unreal

sys.dont_write_bytecode = True
PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
sys.path.insert(0, os.path.join(PROJE, "Araclar", "kuslar"))
import olcu

KAYNAK = os.path.join(PROJE, "Kaynaklar", "Modeller", "kuslar")
KLASOR = "/Game/Hayvanlar/Kuslar"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
araclar = unreal.AssetToolsHelpers.get_asset_tools()

# Uçuş: saniyede çırpış, kol ve el açısı, süzülürken kanadın kalkıklığı (derece). Duruş: gövde ve boynun eğilmesi, başın geri atılması
HAREKET = {
    "guvercin": dict(Hiz=6.0, Kol=48, El=30, Kalkik=14, Salinim=0.8, Egilme=34, Boyun=78, Geri=10),
    "leylek": dict(Hiz=2.3, Kol=30, El=22, Kalkik=4, Salinim=3.5, Egilme=30, Boyun=95, Geri=115, Ton=0.75),
    "akbalikcil": dict(Hiz=2.8, Kol=36, El=24, Kalkik=2, Salinim=2.5, Egilme=32, Boyun=92, Geri=12, Ton=0.85),
    "camurcun": dict(Hiz=0, Kol=0, El=0, Kalkik=0, Salinim=0, Egilme=4, Boyun=72, Geri=10),
    "ebabil": dict(Hiz=8.0, Kol=34, El=20, Kalkik=-6, Salinim=0.4, Egilme=0, Boyun=0, Geri=0),
}

KOD = """
const float PI2 = 6.2831853;
float3 q = P;
if (Kanat > 0.5)
{
    float yan = P.y < 0 ? -1 : 1;
    float s = max(abs(P.y) - Omuz.x, 0);
    float d = Zaman * Hiz + Veri.x;
    float a = Acilar.z + Veri.y * Acilar.x * sin(PI2 * d);
    float b = Veri.y * Acilar.y * sin(PI2 * d - 1.3) - Acilar.z * 0.8;
    float ic = min(s, Omuz.z);
    float dis = s - ic;
    // Bilekten sonrası yumuşak bükülsün
    float c = a + b * saturate(dis / (Omuz.z * 0.6));
    float h = P.z - Omuz.y;
    q.y = yan * (Omuz.x + ic * cos(a) + dis * cos(c) - h * sin(a));
    q.z = Omuz.y + ic * sin(a) + dis * sin(c) + h * cos(a);
    // Kanat kalkarken el geriye toplanır
    q.x -= dis * 0.28 * Veri.y * saturate(cos(PI2 * d));
}
if (Bas > 0.001)
{
    float a = Bas * (Veri.y > 0 ? Veri.y * Durus.y : Veri.y * Durus.z);
    float2 v = P.xz - Boyun;
    q.x = Boyun.x + v.x * cos(a) + v.y * sin(a) + Bas * Veri.w;
    q.z = Boyun.y - v.x * sin(a) + v.y * cos(a);
}
if (abs(Bacak) > 0.5)
{
    // Ayak yerde kayar gibi olmasın: bacak kalçadan döner, öne giderken biraz kalkar
    float pay = saturate((Kalca.y - P.z) / Kalca.y);
    float a = Bacak * 0.42 * sin(Veri.z);
    q.x += (Kalca.y - P.z) * sin(a);
    q.z += pay * Kalca.y * 0.16 * saturate(Bacak * cos(Veri.z)) * (abs(Veri.z) > 0.0001 ? 1 : 0);
}
else if (Hiz <= 0 || Kanat < -1 || Durus.x > 0)
{
    float a = saturate(Veri.y) * Durus.x * Ayakta;
    float2 v = q.xz - Kalca;
    q.x = Kalca.x + v.x * cos(a) + v.y * sin(a);
    q.z = Kalca.y - v.x * sin(a) + v.y * cos(a);
}
q.z -= Salinim * (1 - Ayakta) * Veri.y * sin(PI2 * (Zaman * Hiz + Veri.x));
return q - P;
"""


def dugum(mat, sinif, x, y, **ozellik):
    d = mel.create_material_expression(mat, sinif, x, y)
    for ad, deger in ozellik.items():
        d.set_editor_property(ad, deger)
    return d


def girisler(*adlar):
    sonuc = []
    for ad in adlar:
        g = unreal.CustomInput()
        g.set_editor_property("input_name", ad)
        sonuc.append(g)
    return sonuc


def bagla(a, b, uc="", cikis=""):
    if not mel.connect_material_expressions(a, cikis, b, uc):
        raise RuntimeError(f"{a.get_name()}.{cikis} -> {b.get_name()}.{uc} bağlanamadı")


def ana_malzeme(dokular):
    mat = araclar.create_asset("M_Kus", KLASOR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.4)
    renk = dugum(
        mat, unreal.MaterialExpressionTextureSampleParameter2D, -1500, -400, parameter_name="Renk", texture=dokular["T_guvercin"]
    )
    yuz = dugum(
        mat,
        unreal.MaterialExpressionTextureSampleParameter2D,
        -1500,
        0,
        parameter_name="Yuzey",
        texture=dokular["T_guvercin_N"],
        sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
    )
    mel.connect_material_property(renk, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.connect_material_property(yuz, "RGB", unreal.MaterialProperty.MP_NORMAL)

    # Sürüde her kuşun tüyü başka: dokunun açıklığı kalır, rengi örneğin rengine kayar. Gaga, göz ve bacak değişmez
    boya = dugum(
        mat,
        unreal.MaterialExpressionPerInstanceCustomData3Vector,
        -1500,
        -900,
        data_index=4,
        const_default_value=unreal.LinearColor(1, 1, 1, 1),
    )
    pay = dugum(mat, unreal.MaterialExpressionPerInstanceCustomData, -1500, -700, data_index=7, const_default_value=0.0)
    uv = dugum(mat, unreal.MaterialExpressionTextureCoordinate, -1500, -560)
    tuy = dugum(
        mat,
        unreal.MaterialExpressionCustom,
        -1000,
        -600,
        description="Tuy",
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        code="float l = dot(Renk, float3(0.30, 0.59, 0.11)); return Ton * lerp(Renk, Boya * (0.35 + 2.6 * l), Pay * step(UV.y, 0.9));",
        inputs=girisler("Renk", "Boya", "Pay", "UV", "Ton"),
    )
    bagla(renk, tuy, "Renk", "RGB")
    bagla(boya, tuy, "Boya")
    bagla(pay, tuy, "Pay")
    bagla(uv, tuy, "UV")
    # Gerçek tüy, dokunun ham renginden koyudur; tam verilince açık tüyler güneşte ayrıntısını yitirir
    ton = dugum(mat, unreal.MaterialExpressionScalarParameter, -1500, -1000, parameter_name="Ton", default_value=0.6)
    bagla(ton, tuy, "Ton")
    mel.connect_material_property(tuy, "", unreal.MaterialProperty.MP_BASE_COLOR)
    puruz = dugum(mat, unreal.MaterialExpressionScalarParameter, -600, -100, parameter_name="Puruz", default_value=0.72)
    mel.connect_material_property(puruz, "", unreal.MaterialProperty.MP_ROUGHNESS)
    parlak = dugum(mat, unreal.MaterialExpressionConstant, -600, 0, r=0.3)
    mel.connect_material_property(parlak, "", unreal.MaterialProperty.MP_SPECULAR)

    girdiler = {}
    girdiler["P"] = (
        dugum(
            mat,
            unreal.MaterialExpressionLocalPosition,
            -1500,
            400,
            local_origin=unreal.LocalPositionOrigin.INSTANCE_PRE_SKINNING,
            included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS,
        ),
        "",
    )
    uv1 = dugum(mat, unreal.MaterialExpressionTextureCoordinate, -1700, 550, coordinate_index=1)
    uv2 = dugum(mat, unreal.MaterialExpressionTextureCoordinate, -1700, 700, coordinate_index=2)
    for ad, kaynak, r in (("Kanat", uv1, True), ("Bas", uv1, False), ("Bacak", uv2, True)):
        m = dugum(mat, unreal.MaterialExpressionComponentMask, -1500, 550, r=r, g=not r, b=False, a=False)
        bagla(kaynak, m)
        girdiler[ad] = (m, "")
    veri = [
        dugum(mat, unreal.MaterialExpressionPerInstanceCustomData, -1700, 900 + 100 * i, data_index=i, const_default_value=0.0)
        for i in range(4)
    ]
    a = veri[0]
    for i in range(1, 4):
        b = dugum(mat, unreal.MaterialExpressionAppendVector, -1500 + 60 * i, 950 + 60 * i)
        bagla(a, b, "A")
        bagla(veri[i], b, "B")
        a = b
    girdiler["Veri"] = (a, "")
    girdiler["Zaman"] = (dugum(mat, unreal.MaterialExpressionTime, -1500, 1400), "")
    for i, ad in enumerate(("Hiz", "Salinim", "Ayakta")):
        girdiler[ad] = (
            dugum(mat, unreal.MaterialExpressionScalarParameter, -1500, 1500 + 90 * i, parameter_name=ad, default_value=0.0),
            "",
        )
    for i, (ad, uc) in enumerate((("Omuz", 3), ("Acilar", 3), ("Durus", 3), ("Boyun", 2), ("Kalca", 2))):
        v = dugum(mat, unreal.MaterialExpressionVectorParameter, -1750, 1800 + 180 * i, parameter_name=ad)
        m = dugum(mat, unreal.MaterialExpressionComponentMask, -1500, 1800 + 180 * i, r=True, g=True, b=uc == 3, a=False)
        bagla(v, m)
        girdiler[ad] = (m, "")
    hareket = dugum(
        mat,
        unreal.MaterialExpressionCustom,
        -900,
        700,
        description="KusHareketi",
        output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3,
        code=KOD,
        inputs=girisler(*girdiler),
    )
    for ad, (d, cikis) in girdiler.items():
        bagla(d, hareket, ad, cikis)
    dunya = dugum(
        mat,
        unreal.MaterialExpressionTransform,
        -600,
        700,
        transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE,
        transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD,
    )
    bagla(hareket, dunya)
    mel.connect_material_property(dunya, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.layout_material_expressions(mat)
    mel.recompile_material(mat)
    return mat


def ornek(ad, ana, doku, tur=None, durus=None):
    mi = araclar.create_asset(ad, KLASOR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ana)
    mel.set_material_instance_texture_parameter_value(mi, "Renk", doku)
    if tur:
        mel.set_material_instance_texture_parameter_value(mi, "Yuzey", DOKU[ad.replace("MI_", "T_").rsplit("_", 1)[0] + "_N"])
        h, poz, k = HAREKET[tur], olcu.KUSLAR[tur][durus], olcu.KUSLAR[tur]["kanat"]
        r = math.radians
        ucuyor = durus == "ucan"
        sayi = dict(
            Hiz=h["Hiz"] if ucuyor else 0, Salinim=h["Salinim"] if ucuyor else 0, Ayakta=0 if ucuyor else 1, Ton=h.get("Ton", 0.6)
        )
        o, b, c = poz.get("kanat", (0, 0, 0)), poz.get("boyun", (0, 0)), poz.get("kalca", (0, 0))
        vek = dict(
            Omuz=(o[1] * 100, o[2] * 100, k["acik"] * k["bilek"] * 100),
            Acilar=(r(h["Kol"]), r(h["El"]), r(h["Kalkik"])),
            Durus=(r(h["Egilme"]), r(h["Boyun"]), r(h["Geri"])),
            Boyun=(b[0] * 100, b[1] * 100, 0),
            Kalca=(c[0] * 100, c[1] * 100, 0),
        )
        for a, v in sayi.items():
            mel.set_material_instance_scalar_parameter_value(mi, a, v)
        for a, v in vek.items():
            mel.set_material_instance_vector_parameter_value(mi, a, unreal.LinearColor(*v, 0))
    else:
        mel.set_material_instance_texture_parameter_value(mi, "Yuzey", unreal.load_asset("/Engine/EngineMaterials/DefaultNormal"))
    mel.update_material_instance(mi)
    return mi


def aktar(dosya, hedef):
    g = unreal.AssetImportTask()
    g.filename, g.destination_path, g.automated, g.replace_existing, g.save = dosya, hedef, True, True, False
    araclar.import_asset_tasks([g])


if eal.does_directory_exist(KLASOR):
    eal.delete_directory(KLASOR)
DOKU = {}
for d in sorted(os.listdir(KAYNAK)):
    if d.endswith(".png"):
        aktar(os.path.join(KAYNAK, d), KLASOR)
        t = DOKU[d[:-4]] = unreal.load_asset(f"{KLASOR}/{d[:-4]}")
        if d.endswith("_N.png"):
            t.set_editor_property("srgb", False)
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        elif d != "T_dal.png":
            # Uzaktaki küçük kuşun tüyleri erimesin
            t.set_editor_property("do_scale_mips_for_alpha_coverage", True)
            t.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.4))
        t.set_editor_property(
            "lod_group",
            (
                unreal.TextureGroup.TEXTUREGROUP_CHARACTER_NORMAL_MAP
                if d.endswith("_N.png")
                else unreal.TextureGroup.TEXTUREGROUP_CHARACTER
            ),
        )

ANA = ana_malzeme(DOKU)
MI = {"SM_LeylekYuvasi": ornek("MI_LeylekYuvasi", ANA, DOKU["T_dal"])}
for tur, kus in olcu.KUSLAR.items():
    for durus, ek in (("duran", "Duran"), ("ucan", "Ucan")):
        if durus in kus:
            MI[f"SM_{tur.capitalize()}_{ek}"] = ornek(f"MI_{tur}_{ek}", ANA, DOKU[f"T_{tur}"], tur, durus)
ornek("MI_camurcun_disi_Duran", ANA, DOKU["T_camurcun_disi"], "camurcun", "duran")

GECICI = KLASOR + "/Gecici"
for ad, mi in MI.items():
    aktar(os.path.join(KAYNAK, ad + ".glb"), GECICI)
    agi = [v for v in (unreal.load_asset(y) for y in eal.list_assets(GECICI, recursive=True)) if isinstance(v, unreal.StaticMesh)]
    if len(agi) != 1:
        raise RuntimeError(f"{ad}: {len(agi)} model çıktı")
    yol = f"{KLASOR}/{ad}"
    if not eal.rename_loaded_asset(agi[0], yol):
        raise RuntimeError(f"{yol} taşınamadı")
    sm = unreal.load_asset(yol)
    sm.set_material(0, mi)
    nanite = sm.get_editor_property("nanite_settings")
    nanite.enabled = False
    sm.set_editor_property("nanite_settings", nanite)
    ayar = unreal.EditorStaticMeshLibrary.get_lod_build_settings(sm, 0)
    ayar.use_full_precision_u_vs = True
    ayar.generate_lightmap_u_vs = False
    ayar.recompute_normals = False
    unreal.EditorStaticMeshLibrary.set_lod_build_settings(sm, 0, ayar)
    # Çırpan kanat modelin kutusundan taşar
    b = sm.get_bounding_box()
    pay = 0.0 if "Yuva" in ad else 0.5 * (b.max.y - b.min.y)
    sm.set_editor_property("positive_bounds_extension", unreal.Vector(pay * 0.3, 0, pay))
    sm.set_editor_property("negative_bounds_extension", unreal.Vector(pay * 0.3, 0, pay))
    unreal.log(
        f"Newroz: {ad} {sm.get_num_triangles(0)} üçgen, uv {unreal.EditorStaticMeshLibrary.get_num_uv_channels(sm, 0)}, kutu {b.min.x:.1f}..{b.max.x:.1f} {b.min.y:.1f}..{b.max.y:.1f} {b.min.z:.1f}..{b.max.z:.1f}"
    )
    eal.delete_directory(GECICI)
eal.save_directory(KLASOR, only_if_is_dirty=False)
unreal.log("Newroz: kuşlar aktarıldı.")
