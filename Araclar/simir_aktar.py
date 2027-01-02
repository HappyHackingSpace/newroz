"""
Kaynaklar/Modeller/simir.glb'yi Unreal'a aktarır: iskeletli model, malzeme ve dokular /Game/Hayvanlar/Simir altına gelir.
Modelin kendisini Araclar/simir_modeli.py kurar.

Komut satırından:
  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/simir_aktar.py" -unattended -nosplash
"""
import os

import unreal

PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
VARLIK = unreal.EditorAssetLibrary
KLASOR = "/Game/Hayvanlar/Simir"

if VARLIK.does_directory_exist(KLASOR):
    VARLIK.delete_directory(KLASOR)
gorev = unreal.AssetImportTask()
gorev.filename = os.path.join(PROJE, "Kaynaklar", "Modeller", "simir.glb")
gorev.destination_path = KLASOR
gorev.automated = True
gorev.replace_existing = True
gorev.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([gorev])

model = None
for yol in sorted(VARLIK.list_assets(KLASOR, recursive=True)):
    varlik = unreal.load_asset(yol)
    unreal.log(f"Newroz: {type(varlik).__name__} {yol}")
    if isinstance(varlik, unreal.SkeletalMesh):
        model = varlik
if not model:
    raise RuntimeError("simir.glb'den iskeletli model çıkmadı")
unreal.log(f"Newroz: {[str(m.material_slot_name) for m in model.materials]} sınır {model.get_bounds()}")
VARLIK.save_directory(KLASOR)
unreal.log("Newroz: Sîmir aktarıldı.")
