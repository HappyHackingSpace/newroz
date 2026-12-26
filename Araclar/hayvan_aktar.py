"""
Kaynaklar/Modeller altındaki kediyi ve yük eşeğini Unreal'a aktarır: iskeletli model, malzemeler ve dokular
/Game/Hayvanlar/<Ad> altına gelir. Kedinin öteki tüy ve göz renkleri için malzemenin dokusu değişmiş kopyaları kurulur.

Komut satırından:
  UnrealEditor-Cmd.exe Newroz.uproject -ExecutePythonScript="Araclar/hayvan_aktar.py" -unattended -nosplash
"""
import os

import unreal

PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
MODELLER = os.path.join(PROJE, "Kaynaklar", "Modeller")
VARLIK = unreal.EditorAssetLibrary
RENKLER = [
    ("MI_Kedi_Gri", "KediTuy", "T_Kedi_Gri"),
    ("MI_Kedi_Kara", "KediTuy", "T_Kedi_Kara"),
    ("MI_Kedi_Sari", "KediTuy", "T_Kedi_Sari"),
    ("MI_Kedi_GozKehribar", "KediGoz", "T_Kedi_GozKehribar"),
]


def aktar(dosya, hedef):
    gorev = unreal.AssetImportTask()
    gorev.filename = dosya
    gorev.destination_path = hedef
    gorev.automated = True
    gorev.replace_existing = True
    gorev.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([gorev])


def bul(klasor, tur, ad=None):
    for yol in sorted(VARLIK.list_assets(klasor, recursive=True)):
        varlik = unreal.load_asset(yol)
        if isinstance(varlik, tur) and (ad is None or varlik.get_name() == ad):
            return varlik
    raise RuntimeError(f"{klasor} altında {ad or tur.__name__} yok")


for ad in ("Kedi", "Esek"):
    klasor = f"/Game/Hayvanlar/{ad}"
    if VARLIK.does_directory_exist(klasor):
        VARLIK.delete_directory(klasor)
    aktar(os.path.join(MODELLER, f"{ad.lower()}.glb"), klasor)
    model = bul(klasor, unreal.SkeletalMesh)
    # Kedi uzaktan bakınca hafiflesin. Eşekte sadeleştirme yeleyi ve kuyruğu siliyor, o tek ayrıntıyla kalır.
    if ad == "Kedi":
        unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).regenerate_lod(model, 3, False, False)

RENK_KLASORU = "/Game/Hayvanlar/Kedi/Renkler"
for ad, asil, doku in RENKLER:
    aktar(os.path.join(MODELLER, "kedi_renkleri", f"{doku}.png"), RENK_KLASORU)
    yeni = VARLIK.duplicate_asset(bul("/Game/Hayvanlar/Kedi", unreal.MaterialInstanceConstant, asil).get_path_name(), f"{RENK_KLASORU}/{ad}")
    kitap = unreal.MaterialEditingLibrary
    if not kitap.set_material_instance_texture_parameter_value(yeni, "BaseColorTexture", unreal.load_asset(f"{RENK_KLASORU}/{doku}")):
        raise RuntimeError(f"{ad}: BaseColorTexture değiştirilemedi")
    kitap.update_material_instance(yeni)

for yol in sorted(VARLIK.list_assets("/Game/Hayvanlar", recursive=True)):
    varlik = unreal.load_asset(yol)
    unreal.log(f"Newroz: {type(varlik).__name__} {yol}")
    if isinstance(varlik, unreal.SkeletalMesh):
        unreal.log(f"Newroz: {[str(m.material_slot_name) for m in varlik.materials]} sınır {varlik.get_bounds()}")
for klasor in ("Kedi", "Esek"):
    VARLIK.save_directory(f"/Game/Hayvanlar/{klasor}")
unreal.log("Newroz: hayvanlar aktarıldı.")
