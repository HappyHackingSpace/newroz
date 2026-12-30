"""
Günlük hayat sahnelerini Unreal'a aktarır: Araclar/hayat_canlandirma.py'nin hesapladığı hareketler karakterlerin
yanına, Kaynaklar/Modeller/hayat_esyalari.glb'deki eşyalar /Game/Modeller/Hayat altına gelir. Alet tutan hareketlerin
elde duruşu Veri/hayat_aletler.json'a yazılır.

  python Araclar/hayat_canlandirma.py
  UnrealEditor-Cmd.exe Newroz.uproject -ExecutePythonScript=Araclar/hayat_aktar.py -unattended -nosplash

Yalnız birini aktarmak için: set HAYAT=hareket ya da HAYAT=esya
"""
import glob
import json
import os
import re

import unreal

PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
MODELLER = os.path.join(PROJE, "Kaynaklar", "Modeller")
VARLIK = unreal.EditorAssetLibrary
KITAP = unreal.MaterialEditingLibrary
ALET = unreal.AssetToolsHelpers.get_asset_tools()
ISKELETLER = {"halk_erkek": "HalkErkek", "halk_kadin": "HalkKadin", "halk_ranger": "HalkRanger", "kawa": "Kawa"}
HAYAT = "/Game/Modeller/Hayat"
YALNIZ = os.environ.get("HAYAT", "")

# Ad: (doğrusal renk, pürüz, metal, ışıma); hayat_esyalari.py ile aynı renkler
MALZEME = {
    "Ahsap": ((0.16, 0.085, 0.042), 0.72, 0, 0),
    "AcikAhsap": ((0.40, 0.25, 0.13), 0.68, 0, 0),
    "Bakir": ((0.80, 0.36, 0.20), 0.36, 1, 0),
    "Kalay": ((0.55, 0.53, 0.50), 0.40, 1, 0),
    "Demir": ((0.13, 0.125, 0.12), 0.50, 1, 0),
    "Kor": ((1.0, 0.17, 0.02), 0.6, 0, 14),
    "Kil": ((0.42, 0.24, 0.14), 0.92, 0, 0),
    "Is": ((0.035, 0.028, 0.024), 0.95, 0, 0),
    "Hamur": ((0.80, 0.70, 0.52), 0.65, 0, 0),
    "Ekmek": ((0.62, 0.38, 0.17), 0.85, 0, 0),
    "Un": ((0.85, 0.80, 0.70), 0.95, 0, 0),
    "Yun": ((0.55, 0.05, 0.035), 0.95, 0, 0),
    "Cozgu": ((0.78, 0.72, 0.58), 0.9, 0, 0),
    "Hasir": ((0.50, 0.36, 0.17), 0.85, 0, 0),
    "Porselen": ((0.82, 0.80, 0.74), 0.22, 0, 0),
    "Kahve": ((0.035, 0.014, 0.006), 0.12, 0, 0),
    "Tas": ((0.075, 0.072, 0.07), 0.85, 0, 0),
    "Kemik": ((0.72, 0.63, 0.46), 0.5, 0, 0),
    "PulAcik": ((0.70, 0.52, 0.28), 0.35, 0, 0),
    "PulKoyu": ((0.06, 0.025, 0.012), 0.35, 0, 0),
    "Fener": ((1.0, 0.45, 0.12), 0.5, 0, 10),
    "Bez": ((0.72, 0.68, 0.58), 0.95, 0, 0),
}
# İnsanın içinden geçemeyeceği eşyalar
ELDE = ("cekic", "cekic_buyuk", "kiskac", "capa", "oklava", "hamur", "ekmek", "kirkit", "ibrik", "asik_el", "yumak", "kahve_akisi")
SEHIR = {"Ahsap": "MI_Wood", "AcikAhsap": "MI_LightWood", "Tas": "MI_DarkBasalt"}
KATI = ("tandir", "ors", "ocak", "tezgah", "tavla", "kahve_ocagi", "sergi", "sofra")


def yer(p):
    """glTF (y yukarı, metre) -> Unreal (z yukarı, cm)."""
    return unreal.Vector(p[0] * 100, p[2] * 100, p[1] * 100)


def donus(q):
    return unreal.Quat(-q[0], -q[2], -q[1], q[3])


def kemik_adlari(klasor, kit):
    """Aktarırken bazı kemiklerin adına özet eklenmiş (ör. hand_r_5f0c...): glb'deki addan Unreal'dakine."""
    poz = unreal.AnimPoseExtensions.get_anim_pose_at_time(unreal.load_asset(f"{klasor}/{kit}Walk_Loop"), 0, unreal.AnimPoseEvaluationOptions())
    return {re.sub("_[0-9a-f]{32}$", "", str(k)).lower(): str(k) for k in unreal.AnimPoseExtensions.get_bone_names(poz)}


def hareketler():
    aletler = {}
    adlar = {kit: kemik_adlari(f"/Game/Karakterler/{klasor}/{kit}/SkeletalMeshes", kit) for kit, klasor in ISKELETLER.items()}
    for dosya in sorted(glob.glob(os.path.join(PROJE, "Saved", "Hayat", "*.json"))):
        with open(dosya, encoding="utf-8") as f:
            d = json.load(f)
        kit, klip = d["kit"], d["klip"]
        klasor = f"/Game/Karakterler/{ISKELETLER[kit]}/{kit}/SkeletalMeshes"
        ad = f"{kit}{klip}"
        yol = f"{klasor}/{ad}"
        if VARLIK.does_asset_exist(yol):
            VARLIK.delete_asset(yol)
        fabrika = unreal.AnimSequenceFactory()
        fabrika.set_editor_property("target_skeleton", unreal.load_asset(f"{klasor}/root_Skeleton"))
        anim = ALET.create_asset(ad, klasor, unreal.AnimSequence, fabrika)
        k = anim.controller
        kare = len(d["yer"])
        k.open_bracket("Hayat", False)
        k.set_frame_rate(unreal.FrameRate(d["fps"], 1), False)
        k.set_number_of_frames(unreal.FrameNumber(kare - 1), False)
        for i, kemik in enumerate(d["kemik"]):
            olcek = d["olcek"].get(kemik, 1.0)
            kemik = adlar[kit][kemik.lower()]
            k.add_bone_curve(kemik, False)
            k.set_bone_track_keys(kemik, [yer(x[i]) for x in d["yer"]], [donus(x[i]) for x in d["q"]], [unreal.Vector(olcek, olcek, olcek)] * kare, False)
        k.close_bracket(False)
        VARLIK.save_loaded_asset(anim)
        unreal.log(f"Newroz: {yol} {kare} kare, {anim.get_play_length():.2f} sn")
        for a, b in d["aletler"].items():
            p, q = yer(b["yer"]), donus(b["q"])
            aletler.setdefault(klip, {})[a] = {"kemik": b["kemik"], "yer": [round(x, 3) for x in (p.x, p.y, p.z)], "q": [round(x, 5) for x in (q.x, q.y, q.z, q.w)]}
    with open(os.path.join(PROJE, "Veri", "hayat_aletler.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(aletler, f, indent=1)
        f.write("\n")


def malzemeler():
    MP = unreal.MaterialProperty
    m = ALET.create_asset("M_HayatEsya", HAYAT, unreal.Material, unreal.MaterialFactoryNew())

    def dugum(sinif, x, y, **ayar):
        d = KITAP.create_material_expression(m, sinif, x, y)
        for ad, deger in ayar.items():
            d.set_editor_property(ad, deger)
        return d

    renk = dugum(unreal.MaterialExpressionVectorParameter, -800, 0, parameter_name="Renk", default_value=unreal.LinearColor(1, 1, 1, 1))
    doku = dugum(unreal.MaterialExpressionTextureSampleParameter2D, -800, 250, parameter_name="Doku", texture=unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
    kose = dugum(unreal.MaterialExpressionVertexColor, -800, 500)
    c1 = dugum(unreal.MaterialExpressionMultiply, -500, 100)
    c2 = dugum(unreal.MaterialExpressionMultiply, -300, 200)
    KITAP.connect_material_expressions(renk, "", c1, "A")
    KITAP.connect_material_expressions(doku, "RGB", c1, "B")
    KITAP.connect_material_expressions(c1, "", c2, "A")
    KITAP.connect_material_expressions(kose, "", c2, "B")
    KITAP.connect_material_property(c2, "", MP.MP_BASE_COLOR)
    for ad, y, ozellik in (("Metal", 650, MP.MP_METALLIC), ("Puruz", 750, MP.MP_ROUGHNESS)):
        KITAP.connect_material_property(dugum(unreal.MaterialExpressionScalarParameter, -300, y, parameter_name=ad, default_value=0.8 if ad == "Puruz" else 0.0), "", ozellik)
    isima = dugum(unreal.MaterialExpressionScalarParameter, -500, 900, parameter_name="Isima", default_value=0.0)
    i = dugum(unreal.MaterialExpressionMultiply, -300, 900)
    KITAP.connect_material_expressions(c2, "", i, "A")
    KITAP.connect_material_expressions(isima, "", i, "B")
    KITAP.connect_material_property(i, "", MP.MP_EMISSIVE_COLOR)
    KITAP.recompile_material(m)
    VARLIK.save_loaded_asset(m)

    gorev = unreal.AssetImportTask()
    gorev.filename, gorev.destination_path, gorev.destination_name = os.path.join(MODELLER, "hayat_kilim.png"), HAYAT, "T_HayatKilim"
    gorev.automated = gorev.replace_existing = gorev.save = True
    ALET.import_asset_tasks([gorev])
    kilim = unreal.load_asset(f"{HAYAT}/T_HayatKilim")

    sonuc = {}
    for ad, (r, puruz, metal, isi) in {**MALZEME, "Kilim": ((1, 1, 1), 0.95, 0, 0)}.items():
        ornek = ALET.create_asset(f"MI_Hayat{ad}", HAYAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        KITAP.set_material_instance_parent(ornek, m)
        KITAP.set_material_instance_vector_parameter_value(ornek, "Renk", unreal.LinearColor(*r, 1))
        for p, deger in (("Puruz", puruz), ("Metal", metal), ("Isima", isi)):
            KITAP.set_material_instance_scalar_parameter_value(ornek, p, deger)
        if ad == "Kilim":
            KITAP.set_material_instance_texture_parameter_value(ornek, "Doku", kilim)
        KITAP.update_material_instance(ornek)
        VARLIK.save_loaded_asset(ornek)
        sonuc[ad] = ornek
    return sonuc


def esyalar():
    if VARLIK.does_directory_exist(HAYAT):
        # Editör açıkken silinince birbirine bağlı malzemeler kalıyor, klasör yarım yamalak yazılıyordu
        raise RuntimeError("önce editör kapalıyken Content/Modeller/Hayat klasörünü silin")
    mal = malzemeler()
    sehir = {ad: unreal.load_asset(f"/Game/Malzemeler/{yol}") for ad, yol in SEHIR.items()}
    ham = f"{HAYAT}/Ham"
    gorev = unreal.AssetImportTask()
    gorev.filename, gorev.destination_path = os.path.join(MODELLER, "hayat_esyalari.glb"), ham
    gorev.automated = gorev.replace_existing = True
    gorev.save = False
    ALET.import_asset_tasks([gorev])
    alt = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    n = 0
    for yol in sorted(VARLIK.list_assets(ham, recursive=True)):
        s = unreal.load_asset(yol)
        if not isinstance(s, unreal.StaticMesh):
            continue
        ad = s.get_name()
        # Nanite açık gelirse küçük eşyanın yedek ağı kabalaşıyor, fincanlar köşeli görünüyor
        nanite = s.get_editor_property("nanite_settings")
        nanite.enabled = False
        s.set_editor_property("nanite_settings", nanite)
        for i, slot in enumerate(s.static_materials):
            isim = str(slot.material_slot_name)
            if isim not in mal:
                raise RuntimeError(f"{ad}: {isim} malzemesi yok")
            # Yerinden oynamayanlar şehrin dokulu taşını ve ahşabını kullanır; onların dokusu dünyaya göre, elde kayar
            s.set_material(i, sehir[isim] if isim in sehir and ad not in ELDE else mal[isim])
        ucgen = s.get_num_triangles(0)
        if ucgen > 1500:
            ayar = unreal.StaticMeshReductionOptions(auto_compute_lod_screen_size=False, reduction_settings=[
                unreal.StaticMeshReductionSettings(1.0, 1.0), unreal.StaticMeshReductionSettings(0.4, 0.10), unreal.StaticMeshReductionSettings(0.12, 0.035)])
            alt.set_lods(s, ayar)
        alt.remove_collisions(s)
        if ad in KATI:
            alt.add_simple_collisions(s, unreal.ScriptCollisionShapeType.BOX)
        yeni = f"{HAYAT}/{ad}"
        VARLIK.rename_asset(s.get_path_name(), yeni)
        VARLIK.save_asset(yeni, only_if_is_dirty=False)
        b = s.get_bounds()
        unreal.log(f"Newroz: {ad} {ucgen} üçgen, {s.get_num_lods()} LOD, orta {b.origin}, yarı {b.box_extent}")
        n += 1
    VARLIK.delete_directory(ham)
    unreal.log(f"Newroz: {n} eşya")


def denetle():
    """Hazır yürüyüşle karşılaştırır: eksen dönüşümü Unreal'ın kendi aktarımıyla aynı olmalı."""
    dosya = os.path.join(PROJE, "Saved", "Hayat", "deneme", "halk_erkek_Walk_Loop.json")
    if not os.path.exists(dosya):
        return
    with open(dosya, encoding="utf-8") as f:
        d = json.load(f)
    anim = unreal.load_asset("/Game/Karakterler/HalkErkek/halk_erkek/SkeletalMeshes/halk_erkekWalk_Loop")
    en = 0.0
    for kare in (0, 10, 25):
        poz = unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, kare / d["fps"], unreal.AnimPoseEvaluationOptions())
        for i, kemik in enumerate(d["kemik"]):
            t = unreal.AnimPoseExtensions.get_bone_pose(poz, kemik, unreal.AnimPoseSpaces.LOCAL)
            p, q = yer(d["yer"][kare][i]), donus(d["q"][kare][i])
            fark = (t.translation - p).length()
            aci = 1 - abs(t.rotation.x * q.x + t.rotation.y * q.y + t.rotation.z * q.z + t.rotation.w * q.w)
            if fark > 0.3 or aci > 0.002:
                unreal.log_warning(f"Newroz: {kare} {kemik} fark {fark:.2f} cm, {aci:.4f}: {t.translation} / {p}; {t.rotation} / {q}")
            en = max(en, fark)
    unreal.log(f"Newroz: dönüşüm denetimi, en büyük fark {en:.2f} cm")


denetle()
if YALNIZ in ("", "hareket"):
    hareketler()
if YALNIZ in ("", "esya"):
    esyalar()
unreal.log("Newroz: günlük hayat aktarıldı.")
