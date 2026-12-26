"""
Haritadaki 3B yazılar (TextRender) için Türkçe ve Kurmancî harfleri içeren yazı tipini kurar.

Neden: Motorun hazır 3B yazı tipi (RobotoDistanceField) yalnızca temel Latin harflerini içeriyor;
"Hasan Paşa Hanı" gibi etiketlerde ş, ı, ê, î, û boş görünüyordu (#99).
TextRender bileşeni yalnızca "Offline" (dokuya çizilmiş) yazı tiplerini kullanabildiği için
yazı tipi Noto Sans'tan (OFL, Kaynaklar/Yazitipleri) mesafe alanlı (distance field) olarak üretilir.

Ne yapar:
1. /Game/Arayuz/Yazitipleri/Font_NotoSans_Etiket varlığını baştan üretir.
   Harf listesi: ASCII + Türkçe + Kurmancî + Veri/*.json içinde geçen bütün harfler.
2. /Game/Haritalar/SurIci haritasındaki bütün TextRender yazılarına bu yazı tipini verir ve kaydeder.

Gerekenler: Noto Sans bilgisayarda kurulu olmalı (Kaynaklar/Yazitipleri/NotoSans-Regular.ttf dosyasına
çift tıklayıp "Yükle"). Unreal yazı tipini Windows'un yazı tipi listesinden okur.
Yalnız Windows'ta denendi; macOS ve Linux'ta yazı tipini sistemden okuma yolu farklı.

Editörde: Tools → Execute Python Script → bu dosya.
Komut satırından (editör kapalıyken):
  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/yazitipi_kur.py" -unattended -nosplash
"""
import glob
import json
import os

import unreal

YAZITIPI = "/Game/Arayuz/Yazitipleri/Font_NotoSans_Etiket"
HARITA = "/Game/Haritalar/SurIci"

# Her zaman bulunması gereken harfler (Türkçe + Kurmancî + sık noktalama)
TEMEL = "ÇçĞğİıÖöŞşÜüÊêÎîÛûÂâ·–—…‘’“”«»°"


def veri_harfleri():
    """Veri/*.json içinde geçen ASCII dışı bütün harfleri toplar; yeni adlar eklenince yazı tipi eksik kalmasın."""
    proje = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
    harfler = set()
    for yol in glob.glob(os.path.join(proje, "Veri", "*.json")):
        with open(yol, encoding="utf-8") as f:
            for h in f.read():
                if ord(h) > 126 and h.isprintable():
                    harfler.add(h)
    return harfler


def yazitipi_uret():
    # Chars doluyken fabrika ASCII aralığını kendiliğinden eklemiyor; bu yüzden ASCII de listede.
    ascii_harfler = {chr(c) for c in range(32, 127)}
    harfler = "".join(sorted(ascii_harfler | set(TEMEL) | veri_harfleri()))
    unreal.log("Yazı tipi harfleri (%d): %s" % (len(harfler), harfler))

    if unreal.EditorAssetLibrary.does_asset_exist(YAZITIPI):
        unreal.EditorAssetLibrary.delete_asset(YAZITIPI)

    fabrika = unreal.TrueTypeFontFactory()
    ayar = unreal.FontImportOptions()
    v = ayar.get_editor_property("data")
    v.set_editor_property("font_name", "Noto Sans")
    v.set_editor_property("height", 42.0)
    v.set_editor_property("enable_antialiasing", True)
    v.set_editor_property("use_distance_field_alpha", True)
    v.set_editor_property("distance_field_scale_factor", 16)
    v.set_editor_property("distance_field_scan_radius_scale", 1.0)
    v.set_editor_property("include_ascii_range", True)
    v.set_editor_property("create_printable_only", True)
    v.set_editor_property("chars", harfler)
    v.set_editor_property("texture_page_width", 1024)
    v.set_editor_property("texture_page_max_height", 1024)
    v.set_editor_property("x_padding", 5)
    v.set_editor_property("y_padding", 5)
    ayar.set_editor_property("data", v)
    fabrika.set_editor_property("import_options", ayar)

    klasor, ad = YAZITIPI.rsplit("/", 1)
    yazitipi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ad, klasor, unreal.Font, fabrika)
    if not yazitipi:
        raise RuntimeError("Yazı tipi üretilemedi. Noto Sans bilgisayarda kurulu mu?")
    unreal.EditorAssetLibrary.save_loaded_asset(yazitipi)

    # Sistemde Noto Sans yoksa Windows sessizce başka bir yazı tipi verir; harf sayısıyla kontrol et.
    karakterler = yazitipi.get_editor_property("characters")
    unreal.log("Üretilen glif sayısı: %d" % len(karakterler))
    return yazitipi


def haritaya_uygula(yazitipi):
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(HARITA)
    sayi = 0
    for aktor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if isinstance(aktor, unreal.TextRenderActor):
            aktor.text_render.set_font(yazitipi)
            sayi += 1
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    unreal.log("%d 3B yazıya yeni yazı tipi verildi." % sayi)


haritaya_uygula(yazitipi_uret())
