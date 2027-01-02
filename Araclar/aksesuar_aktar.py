"""
Araclar/aksesuar_parcalari.py'nin kurduğu takıları ve elde taşınanları /Game/Karakterler/Aksesuarlar altına aktarır (#91).
Malzemeler kıyafetlerin ana malzemesinden (M_Kiyafet) türer; renkleri yine parçanın kendisine yazılır.
Önce Araclar/kiyafet_aktar.py çalışmış olmalı.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/aksesuar_aktar.py" -unattended -nosplash -AllowCommandletRendering
"""
import glob
import os

import unreal

PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
KAYNAK = os.path.join(PROJE, "Kaynaklar", "Modeller")
KOK = "/Game/Karakterler/Aksesuarlar"
KIYAFET = "/Game/Karakterler/Kiyafetler"
mel = unreal.MaterialEditingLibrary
varlik = unreal.EditorAssetLibrary
araclar = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty

METAL = {"Metal": 1.0, "Koyu": 1.0, "Yansima": 0.5}
# Desen: (doku, yüzey dokusu, bir desende kaç tekrar, öbür ayarlar). Tekrar 0: yüzey düz kalır
DESENLER = {
    "Telkari": ("Telkari", "Telkari", 1, {**METAL, "Puruz": 0.34}),
    "Hasir": ("Hasir", "Hasir", 1, {**METAL, "Puruz": 0.30}),
    "Metal": (None, None, 0, {**METAL, "Puruz": 0.26, "TekRenk": 1.0, "NormalGucu": 0.0}),
    "Tas": (None, None, 0, {"Astar": 1.0, "Koyu": 1.0, "Yansima": 0.5, "Puruz": 0.14, "NormalGucu": 0.0}),
    "Kilim": ("Kilim", "Kilim", 1, {"Puruz": 0.92}),
    "Ahsap": ("Ahsap", "Ahsap", 1, {"Puruz": 0.52, "Yansima": 0.35, "Koyu": 0.85}),
    "Demir": ("Demir", "Demir", 1, {**METAL, "Puruz": 0.42}),
}

ana = unreal.load_asset(f"{KIYAFET}/M_Kiyafet")
assert ana, "Önce Araclar/kiyafet_aktar.py"
if varlik.does_directory_exist(KOK):
    varlik.delete_directory(KOK)

gorevler = []
for yol in sorted(glob.glob(os.path.join(KAYNAK, "aksesuar", "T_*.png"))):
    g = unreal.AssetImportTask()
    g.filename, g.destination_path, g.automated, g.replace_existing, g.save = yol, KOK + "/Dokular", True, True, False
    gorevler.append(g)
araclar.import_asset_tasks(gorevler)
for yol in varlik.list_assets(KOK + "/Dokular"):
    d = unreal.load_asset(yol)
    d.set_editor_property("srgb", False)
    d.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7 if "Yuzey" in yol else unreal.TextureCompressionSettings.TC_DEFAULT)
    varlik.save_loaded_asset(d, False)

ornekler = {ad: unreal.load_asset(f"{KIYAFET}/Malzemeler/MI_{ad}") for ad in ("Duz", "Kosele")}
for ad, (desen, yuzey, tekrar, ayar) in DESENLER.items():
    mi = araclar.create_asset(f"MI_{ad}", KOK + "/Malzemeler", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, ana)
    mel.set_material_instance_texture_parameter_value(mi, "Desen", unreal.load_asset(f"{KOK}/Dokular/T_Desen_{desen}" if desen else f"{KIYAFET}/Dokular/T_Desen_Duz"))
    mel.set_material_instance_texture_parameter_value(mi, "Yuzey", unreal.load_asset(f"{KOK}/Dokular/T_Yuzey_{yuzey}" if yuzey else f"{KIYAFET}/Dokular/T_Yuzey_Kumas"))
    mel.set_material_instance_scalar_parameter_value(mi, "DokuTekrar", tekrar)
    for k, v in ayar.items():
        mel.set_material_instance_scalar_parameter_value(mi, k, v)
    mel.update_material_instance(mi)
    varlik.save_loaded_asset(mi, False)
    ornekler[ad] = mi

# Tespihin taneleri tek seferde çizilir; kıyafetin ana malzemesi buna açık değil
tane = araclar.create_asset("M_Tane", KOK, unreal.Material, unreal.MaterialFactoryNew())
tane.set_editor_property("used_with_instanced_static_meshes", True)
renk = mel.create_material_expression(tane, unreal.MaterialExpressionVectorParameter, -400, 0)
for k, v in (("parameter_name", "Renk3"), ("default_value", unreal.LinearColor(0.35, 0.10, 0.02, 1)), ("use_custom_primitive_data", True), ("primitive_data_index", 8)):
    renk.set_editor_property(k, v)
mel.connect_material_property(renk, "", MP.MP_BASE_COLOR)
puruz = mel.create_material_expression(tane, unreal.MaterialExpressionConstant, -400, 300)
puruz.set_editor_property("r", 0.14)
mel.connect_material_property(puruz, "", MP.MP_ROUGHNESS)
mel.recompile_material(tane)
varlik.save_loaded_asset(tane, False)


def aktar(dosya, iskelet):
    """glb'yi açar, içindeki modelleri döndürür."""
    hat = unreal.InterchangeGenericAssetsPipeline()
    hat.common_meshes_properties.set_editor_property("recompute_normals", False)
    if iskelet:
        hat.common_skeletal_meshes_and_animations_properties.set_editor_property("skeleton", unreal.load_asset(iskelet))
        hat.mesh_pipeline.set_editor_property("combine_skeletal_meshes_behavior", unreal.InterchangeCombineSkeletalMeshesBehavior.DO_NOT_COMBINE)
        hat.mesh_pipeline.set_editor_property("create_physics_asset", False)
        hat.mesh_pipeline.set_editor_property("import_static_meshes", False)
    else:
        hat.mesh_pipeline.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.DO_NOT_COMBINE)
        hat.mesh_pipeline.set_editor_property("import_skeletal_meshes", False)
        hat.mesh_pipeline.set_editor_property("collision", False)
        hat.mesh_pipeline.set_editor_property("build_nanite", False)
    hat.material_pipeline.set_editor_property("import_materials", False)
    hat.animation_pipeline.set_editor_property("import_animations", False)
    secenek = unreal.InterchangePipelineStackOverride()
    secenek.add_pipeline(hat)
    g = unreal.AssetImportTask()
    g.filename, g.destination_path, g.automated, g.replace_existing, g.save, g.options = os.path.join(KAYNAK, dosya), f"{KOK}/Aktarim", True, True, False, secenek
    araclar.import_asset_tasks([g])
    return [unreal.load_asset(y) for y in sorted(varlik.list_assets(f"{KOK}/Aktarim", recursive=True))]


def yerlestir(model, ad=None):
    hedef = f"{KOK}/{ad or model.get_name()}"
    varlik.rename_loaded_asset(model, hedef)
    varlik.save_loaded_asset(model, False)
    unreal.log(f"Newroz: {hedef} kutu {model.get_bounds().origin} {model.get_bounds().box_extent}")


iskeletli = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
duragan = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorStaticMeshLibrary
for cins, iskelet in (("erkek", "/Game/Karakterler/HalkErkek/halk_erkek/SkeletalMeshes/root_Skeleton"), ("kadin", "/Game/Karakterler/HalkKadin/halk_kadin/SkeletalMeshes/root_Skeleton")):
    for model in aktar(f"aksesuar_{cins}.glb", iskelet):
        if not isinstance(model, unreal.SkeletalMesh):
            continue
        malzemeler = []
        for s in model.materials:
            s.set_editor_property("material_interface", ornekler[str(s.material_slot_name).replace("Kiyafet_", "")])
            malzemeler.append(s)
        model.set_editor_property("materials", malzemeler)
        iskeletli.regenerate_lod(model, 4)
        unreal.log(f"Newroz: {model.get_name()} noktalar {[iskeletli.get_num_verts(model, i) for i in range(iskeletli.get_lod_count(model))]}")
        # Dosyada tek parça varsa Unreal ona dosyanın adını verir
        yerlestir(model, "heybe" if model.get_name() == "aksesuar_erkek" else None)
for model in aktar("aksesuar_elde.glb", None):
    if not isinstance(model, unreal.StaticMesh):
        continue
    for i, s in enumerate(model.static_materials):
        model.set_material(i, tane if model.get_name() == "tespih_tane" else ornekler[str(s.material_slot_name).replace("Kiyafet_", "")])
    if model.get_name() in ("baston", "coban_degnegi", "demirci_cekici_sapi", "demirci_cekici_basi"):
        azalt = unreal.StaticMeshReductionOptions()
        azalt.set_editor_property("auto_compute_lod_screen_size", False)
        azalt.set_editor_property("reduction_settings", [unreal.StaticMeshReductionSettings(oran, ekran) for oran, ekran in ((1.0, 1.0), (0.4, 0.25), (0.15, 0.10))])
        duragan.set_lods(model, azalt)
    yerlestir(model)
varlik.delete_directory(f"{KOK}/Aktarim")
unreal.log("Newroz: aksesuarlar aktarıldı.")
