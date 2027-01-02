"""yer_ortusu.py'nin ürettiği ot, çalı, çakıl ve kayayı Unreal'a aktarır, iki malzemelerini kurar.

    UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/yer_ortusu_aktar.py" -AllowCommandletRendering

Önce yer_ortusu.py çalışmalı: dokular Saved/PolyHaven'da, modeller Kaynaklar/Modeller/doga'da durur.
"""
import glob
import os

import unreal

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INDIRILEN = os.path.join(KOK, "Saved", "PolyHaven")
KAYNAK = os.path.join(KOK, "Kaynaklar", "Modeller", "doga")
HEDEF = "/Game/Modeller/Doga/Yer"
# Parça: (doku kaynağı, bitki mi)
PARCALAR = {"Ot1": "grass_bermuda_01", "Ot2": "grass_bermuda_01", "Tutam": "grass_bermuda_01", "OtUzun": "grass_medium_02", "Hindiba1": "dandelion_01", "Hindiba2": "dandelion_01",
            "Yabani": "weed_plant_02", "Cakil1": "namaqualand_stones_01", "Cakil2": "namaqualand_stones_01", "Kaya1": "namaqualand_rocks_01",
            "Kaya2": "namaqualand_rocks_01", "Cali1": "shrub_02", "Cali2": "shrub_02"}
# Kaynak: renk çarpanı, rüzgârda uç kaç cm oynar (taşta yok)
BITKILER = {"grass_bermuda_01": ((0.95, 1.0, 0.8), 3.0), "grass_medium_02": ((1.0, 1.0, 0.85), 2.5), "dandelion_01": ((1, 1, 1), 1.0),
            "weed_plant_02": ((1, 1, 1), 0.5), "shrub_02": ((1, 1, 1), 2.5)}
# Diyarbakır'ın taşı bazalttır: kumtaşı rengi sökülür, koyulaşır
TASLAR = {"namaqualand_stones_01": ((0.34, 0.33, 0.32), 0.3), "namaqualand_rocks_01": ((0.3, 0.295, 0.29), 0.25)}

# Parça ekranın bu kadarından küçülünce bir alt düzeye geçer
EKRAN = [1.0, 0.17, 0.065]

mel = unreal.MaterialEditingLibrary
kutup = unreal.EditorAssetLibrary
araclar = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
TUR = unreal.CustomMaterialOutputType


def varlik(ad, sinif, fabrika=None, klasor=HEDEF):
    yol = f"{klasor}/{ad}"
    return unreal.load_asset(yol) if kutup.does_asset_exist(yol) else araclar.create_asset(ad, klasor, sinif, fabrika)


def doku(ad, dosya, veri):
    yol = os.path.join(INDIRILEN, dosya)
    g = unreal.AssetImportTask()
    for k, v in {"filename": yol, "factory": unreal.TextureFactory(), "destination_path": HEDEF, "destination_name": ad,
                 "automated": True, "replace_existing": True, "save": False}.items():
        g.set_editor_property(k, v)
    araclar.import_asset_tasks([g])
    t = unreal.load_asset(f"{HEDEF}/{ad}")
    # Kaynağın tam yolu varlığa yazılmasın, yalnız dosya adı kalsın
    t.get_editor_property("asset_import_data").scripted_add_filename(os.path.basename(dosya), 0, "")
    if veri:
        t.set_editor_property("srgb", False)
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if veri == "nor" else unreal.TextureCompressionSettings.TC_MASKS)
    else:
        # İnce yaprak uzakta erimesin: küçük kopyalarda saydamlık payı korunur
        t.set_editor_property("do_scale_mips_for_alpha_coverage", dosya.endswith(".png"))
        t.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.4))
    kutup.save_loaded_asset(t, only_if_is_dirty=False)
    return t


def dugum(m, sinif, x, y, **ayar):
    d = mel.create_material_expression(m, sinif, x, y)
    for k, v in ayar.items():
        d.set_editor_property(k, v)
    return d


def ozel(m, kod, x, y, cikti, girdiler):
    c = dugum(m, unreal.MaterialExpressionCustom, x, y, code=kod, output_type=cikti)
    liste = []
    for ad in girdiler:
        g = unreal.CustomInput()
        g.set_editor_property("input_name", ad)
        liste.append(g)
    c.set_editor_property("inputs", liste)
    for ad, (d, cikis) in girdiler.items():
        if not mel.connect_material_expressions(d, cikis, c, ad):
            raise RuntimeError(f"{ad} bağlanamadı")
    return c


def bitki_malzemesi():
    m = varlik("M_YerBitki", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    for k, v in {"used_with_instanced_static_meshes": True, "two_sided": True, "blend_mode": unreal.BlendMode.BLEND_MASKED, "opacity_mask_clip_value": 0.4,
                 "shading_model": unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE, "tangent_space_normal": False}.items():
        m.set_editor_property(k, v)
    t = dugum(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, 0, parameter_name="Renk", texture=unreal.load_asset(f"{HEDEF}/T_Yer_grass_bermuda_01_renk"))
    boya = dugum(m, unreal.MaterialExpressionVectorParameter, -900, 250, parameter_name="Boya", default_value=unreal.LinearColor(1, 1, 1, 1))
    sans = dugum(m, unreal.MaterialExpressionPerInstanceRandom, -900, 450)
    yer = dugum(m, unreal.MaterialExpressionWorldPosition, -900, 550)
    # Kimi öbek taze, kimi kuru: öbekten öbeğe ve yöre yöre
    renk = ozel(m, """float yore = 0.5 + 0.5 * sin(WP.x * 0.0021 + sin(WP.y * 0.0017) * 2);
float kuru = saturate(Sans * 0.75 + yore * 0.35 - 0.25);
float parlak = dot(Doku, float3(0.3, 0.59, 0.11));
return lerp(Doku * Boya, parlak * float3(1.5, 1.22, 0.68), kuru * 0.7) * lerp(0.8, 1.15, frac(Sans * 7.3));""", -500, 0, TUR.CMOT_FLOAT3,
                {"Doku": (t, "RGB"), "Boya": (boya, ""), "Sans": (sans, ""), "WP": (yer, "")})
    mel.connect_material_property(renk, "", MP.MP_BASE_COLOR)
    gecen = dugum(m, unreal.MaterialExpressionMultiply, -250, 150, const_b=0.6)
    mel.connect_material_expressions(renk, "", gecen, "A")
    mel.connect_material_property(gecen, "", MP.MP_SUBSURFACE_COLOR)
    mel.connect_material_property(t, "A", MP.MP_OPACITY_MASK)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -250, 300, r=0.85), "", MP.MP_ROUGHNESS)
    mel.connect_material_property(dugum(m, unreal.MaterialExpressionConstant, -250, 350, r=0.25), "", MP.MP_SPECULAR)
    # Kendi yönüyle aydınlanan ince yaprak kararır; normali üstünde durduğu zemine yaklaşır
    dik = dugum(m, unreal.MaterialExpressionVertexNormalWS, -900, 800)
    mel.connect_material_property(ozel(m, "return normalize(N + float3(0, 0, 1.6));", -500, 450, TUR.CMOT_FLOAT3, {"N": (dik, "")}), "", MP.MP_NORMAL)
    ic = dugum(m, unreal.MaterialExpressionLocalPosition, -900, 950)
    saat = dugum(m, unreal.MaterialExpressionTime, -900, 1050)
    esme = dugum(m, unreal.MaterialExpressionScalarParameter, -900, 1150, parameter_name="Esme", default_value=2.0)
    mel.connect_material_property(ozel(m, """float boy = saturate(Ic.z / 35);
float faz = WP.x * 0.004 + WP.y * 0.0027 + Saat * 1.7;
return float3(1, 0.6, 0) * (sin(faz) + 0.4 * sin(faz * 2.7 + WP.x * 0.03)) * boy * boy * Esme;""", -500, 950, TUR.CMOT_FLOAT3,
                                       {"Ic": (ic, ""), "WP": (yer, ""), "Saat": (saat, ""), "Esme": (esme, "")}), "", MP.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(m)
    kutup.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def tas_malzemesi():
    m = varlik("M_YerTas", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(m)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    ilk = "namaqualand_stones_01"
    r, n, p = (dugum(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, y, parameter_name=ad, texture=unreal.load_asset(f"{HEDEF}/T_Yer_{ilk}_{k}"), sampler_type=tip)
               for ad, k, y, tip in (("Renk", "renk", 0, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR), ("Normal", "nor", 300, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
                                     ("Puruz", "puruz", 600, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)))
    boya = dugum(m, unreal.MaterialExpressionVectorParameter, -900, 900, parameter_name="Boya", default_value=unreal.LinearColor(0.6, 0.6, 0.6, 1))
    doy = dugum(m, unreal.MaterialExpressionScalarParameter, -900, 1100, parameter_name="Doygunluk", default_value=0.3)
    sans = dugum(m, unreal.MaterialExpressionPerInstanceRandom, -900, 1200)
    mel.connect_material_property(ozel(m, "return lerp(dot(Doku, float3(0.3, 0.59, 0.11)).xxx, Doku, Doy) * Boya * lerp(0.7, 1.25, Sans);", -500, 0, TUR.CMOT_FLOAT3,
                                       {"Doku": (r, "RGB"), "Boya": (boya, ""), "Doy": (doy, ""), "Sans": (sans, "")}), "", MP.MP_BASE_COLOR)
    mel.connect_material_property(n, "RGB", MP.MP_NORMAL)
    mel.connect_material_property(p, "R", MP.MP_ROUGHNESS)
    mel.recompile_material(m)
    kutup.save_loaded_asset(m, only_if_is_dirty=False)
    return m


def ornek(ana, kaynak, dokular, boya, sayilar):
    mi = varlik(f"MI_Yer_{kaynak}", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ana)
    for p, t in dokular.items():
        mel.set_material_instance_texture_parameter_value(mi, p, t)
    mel.set_material_instance_vector_parameter_value(mi, "Boya", unreal.LinearColor(*boya, 1))
    for p, s in sayilar.items():
        mel.set_material_instance_scalar_parameter_value(mi, p, s)
    mel.update_material_instance(mi)
    kutup.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi


def model(ad, malzeme):
    gecici = f"{HEDEF}/Gecici"
    tanimlar, yuva = [], None
    for dosya in sorted(glob.glob(os.path.join(KAYNAK, f"{ad}_[0-9].glb"))):
        g = unreal.AssetImportTask()
        alt = f"{gecici}/{os.path.splitext(os.path.basename(dosya))[0]}"
        for k, v in {"filename": dosya, "destination_path": alt, "automated": True, "replace_existing": True, "save": False}.items():
            g.set_editor_property(k, v)
        araclar.import_asset_tasks([g])
        ham = [a for a in (unreal.load_asset(y) for y in kutup.list_assets(alt, recursive=True)) if isinstance(a, unreal.StaticMesh)][0]
        yuva = yuva or str(ham.static_materials[0].material_slot_name)
        tanimlar.append(ham.get_static_mesh_description(0))
    # Tutam, surların eteğine dikilen eski üç yapraklı otun yerine geçer
    mesh = varlik("SM_GrassTuft", unreal.StaticMesh, klasor="/Game/Modeller/Doga") if ad == "Tutam" else varlik(f"SM_Yer{ad}", unreal.StaticMesh)
    s = unreal.StaticMaterial()
    s.set_editor_property("material_interface", malzeme)
    s.set_editor_property("material_slot_name", yuva)
    mesh.set_editor_property("static_materials", [s])
    mesh.build_from_static_mesh_descriptions(tanimlar, False, False)
    # Komut satırında alt sistem kurulmaz, EditorStaticMeshLibrary de ona gidip sessizce hiçbir şey yapmaz;
    # işlevler alt sistemin durumuna bakmadığı için varsayılan nesnesi yeter
    kitap = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.get_default_object(unreal.StaticMeshEditorSubsystem)
    # Düzeyler hazır geldi; motor üstüne bir daha azaltmasın. Ağ, aşağıdaki kurma ayarıyla yeniden kurulur
    for d in range(len(tanimlar)):
        azalt = kitap.get_lod_reduction_settings(mesh, d)
        azalt.set_editor_property("percent_triangles", 1.0)
        azalt.set_editor_property("percent_vertices", 1.0)
        kitap.set_lod_reduction_settings(mesh, d, azalt)
    for d in range(len(tanimlar)):
        ayar = kitap.get_lod_build_settings(mesh, d)
        ayar.set_editor_property("generate_lightmap_u_vs", False)
        ayar.set_editor_property("recompute_normals", False)
        ayar.set_editor_property("recompute_tangents", True)
        kitap.set_lod_build_settings(mesh, d, ayar)
    kitap.set_lod_screen_sizes(mesh, EKRAN)
    mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    kutup.save_loaded_asset(mesh, only_if_is_dirty=False)
    unreal.log(f"Yer: {ad} {[mesh.get_num_triangles(d) for d in range(mesh.get_num_lods())]} ekran {list(kitap.get_lod_screen_sizes(mesh))} {mesh.get_bounding_box().max}")
    kutup.delete_directory(gecici)


def main():
    dokular = {}
    for k in BITKILER:
        dokular[k] = {"Renk": doku(f"T_Yer_{k}_renk", f"{k}_renk.png", None)}
    for k in TASLAR:
        dokular[k] = {"Renk": doku(f"T_Yer_{k}_renk", f"{k}/textures/{k}_diff_1k.jpg", None), "Normal": doku(f"T_Yer_{k}_nor", f"{k}/nor_dx.jpg", "nor"),
                      "Puruz": doku(f"T_Yer_{k}_puruz", f"{k}/rough.jpg", "puruz")}
    bitki, tas = bitki_malzemesi(), tas_malzemesi()
    ornekler = {k: ornek(bitki, k, dokular[k], boya, {"Esme": esme}) for k, (boya, esme) in BITKILER.items()}
    ornekler.update({k: ornek(tas, k, dokular[k], boya, {"Doygunluk": doy}) for k, (boya, doy) in TASLAR.items()})
    for ad, kaynak in PARCALAR.items():
        model(ad, ornekler[kaynak])
    unreal.log("Yer: hazir")


main()
