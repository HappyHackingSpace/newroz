"""
Araclar/hikaye_karakterleri.py'nin kurduğu karakterleri Unreal'a aktarır: modeller, malzemeler ve animasyonlar
/Game/Karakterler altına gelir, her gövdeye uzaktan ve telefonda kullanılacak daha az üçgenli hâlleri (LOD) eklenir.

Komut satırından:
  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/hikaye_aktar.py" -unattended -nosplash
"""
import os

import unreal

PROJE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
VARLIK = unreal.EditorAssetLibrary
KARAKTERLER = [
    ("dehak.glb", "/Game/Karakterler/Dehak"),
    ("dehak_yilani.glb", "/Game/Karakterler/DehakYilani"),
    ("dew.glb", "/Game/Karakterler/Dew"),
    ("sahmaran.glb", "/Game/Karakterler/Sahmaran"),
    ("sahmaran_kuyrugu.glb", "/Game/Karakterler/SahmaranKuyrugu"),
    ("deri_ustasi.glb", "/Game/Karakterler/DeriUstasi"),
]

gorevler = []
for dosya, hedef in KARAKTERLER:
    if VARLIK.does_directory_exist(hedef):
        VARLIK.delete_directory(hedef)
    gorev = unreal.AssetImportTask()
    gorev.filename = os.path.join(PROJE, "Kaynaklar", "Modeller", dosya)
    gorev.destination_path = hedef
    gorev.automated = True
    gorev.replace_existing = True
    gorev.save = True
    gorevler.append(gorev)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(gorevler)

duzenle = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
for _, hedef in KARAKTERLER:
    for yol in sorted(VARLIK.list_assets(hedef, recursive=True)):
        varlik = unreal.load_asset(yol)
        if isinstance(varlik, unreal.SkeletalMesh):
            if duzenle.get_num_verts(varlik, 0) > 6000:
                duzenle.regenerate_lod(varlik, 4)
            unreal.log(f"Newroz: {yol} noktalar {[duzenle.get_num_verts(varlik, i) for i in range(duzenle.get_lod_count(varlik))]} "
                       f"malzemeler {[str(m.material_slot_name) for m in varlik.materials]}")
        elif isinstance(varlik, unreal.AnimSequence):
            unreal.log(f"Newroz: {yol}")
    VARLIK.save_directory(hedef)
unreal.log("Newroz: hikâye karakterleri aktarıldı.")
