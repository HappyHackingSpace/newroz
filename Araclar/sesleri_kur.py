"""Ses ayarlarının bağlandığı varlıkları kurar (#140).

Content/Sesler/SC_Ortam, SC_Efekt: ses sınıfları. Yeni bir ses (SoundWave / SoundCue)
eklenince Sound Class'ı bunlardan biri seçilmeli; ortam = rüzgâr, kalabalık, ateş;
efekt = adım, çekiç, vuruş.
Content/Sesler/SM_Ayarlar: ayarlar menüsündeki kaydırıcıların seviyeleri yazdığı karışım.

Çalıştırma (editör kapalıyken):
  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/sesleri_kur.py -unattended -nosplash
"""
import unreal

KLASOR = "/Game/Sesler"
araclar = unreal.AssetToolsHelpers.get_asset_tools()


def kur(ad, sinif, fabrika):
    yol = f"{KLASOR}/{ad}"
    if unreal.EditorAssetLibrary.does_asset_exist(yol):
        return unreal.load_asset(yol)
    return araclar.create_asset(ad, KLASOR, sinif, fabrika)


ortam = kur("SC_Ortam", unreal.SoundClass, unreal.SoundClassFactory())
efekt = kur("SC_Efekt", unreal.SoundClass, unreal.SoundClassFactory())
karisim = kur("SM_Ayarlar", unreal.SoundMix, unreal.SoundMixFactory())

for varlik in (ortam, efekt, karisim):
    unreal.EditorAssetLibrary.save_loaded_asset(varlik, only_if_is_dirty=False)
unreal.log("Sesler kuruldu: SC_Ortam, SC_Efekt, SM_Ayarlar")
