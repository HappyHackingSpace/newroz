"""Sur dışındaki zeminin otu, çalısı, çakılı ve kayası: Poly Haven'ın CC0 modellerinden oyuna hafif parçalar yapar.

    blender -b --factory-startup --python Araclar/yer_ortusu.py

Modelleri Saved/PolyHaven'a indirir, her parçanın üç uzaklık düzeyini Kaynaklar/Modeller/doga/<ad>_<düzey>.glb olarak,
yaprakların saydamlığını rengiyle birleştirip Saved/PolyHaven/<kaynak>_renk.png olarak yazar. Unreal'a yer_ortusu_aktar.py aktarır.
"""
import json
import math
import os
import random
import urllib.request

import bpy
import numpy as np
from mathutils import Matrix, Vector

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INDIRILEN = os.path.join(KOK, "Saved", "PolyHaven")
CIKTI = os.path.join(KOK, "Kaynaklar", "Modeller", "doga")
KAYNAKLAR = ("grass_bermuda_01", "grass_medium_02", "dandelion_01", "weed_plant_02", "namaqualand_stones_01", "namaqualand_rocks_01", "shrub_02")


def ac(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "newroz-kit"}), timeout=120)


def indir(ad):
    klasor = os.path.join(INDIRILEN, ad)
    with ac(f"https://api.polyhaven.com/files/{ad}") as y:
        dosyalar = json.load(y)
    liste = dosyalar["blend"]["1k"]["blend"]
    # Unreal'ın okuduğu hâlleri: normal DirectX yönünde, EXR yerine JPG
    for harita in ("nor_dx", "Rough"):
        liste["include"][f"{harita.lower()}.jpg"] = dosyalar[harita]["1k"]["jpg"]
    for yol, url in [(ad + ".blend", liste["url"])] + [(k, v["url"]) for k, v in liste["include"].items()]:
        hedef = os.path.normpath(os.path.join(klasor, yol))
        if not hedef.startswith(klasor):
            raise RuntimeError(f"Beklenmeyen yol: {yol}")
        if not os.path.exists(hedef):
            os.makedirs(os.path.dirname(hedef), exist_ok=True)
            with ac(url) as y, open(hedef + ".part", "wb") as f:
                f.write(y.read())
            os.replace(hedef + ".part", hedef)
    return klasor


def modeller(ad):
    """Kaynaktaki ağları yerinden sökülmüş, kökü sıfırda döndürür."""
    with bpy.data.libraries.load(os.path.join(INDIRILEN, ad, ad + ".blend")) as (var, al):
        al.objects = [o for o in var.objects if "geometry" not in o and not o.endswith("_geo")]
    return {o.name.split(ad + "_", 1)[-1]: o.data for o in al.objects if o and o.type == "MESH"}


def birlestir(parcalar):
    """(ağ, dönüşüm) listesini tek ağ yapar."""
    nesneler = []
    for ag, yer in parcalar:
        o = bpy.data.objects.new("p", ag.copy())
        o.data.transform(yer)
        bpy.context.collection.objects.link(o)
        nesneler.append(o)
    o = nesneler[0]
    if len(nesneler) > 1:
        with bpy.context.temp_override(active_object=o, object=o, selected_objects=nesneler, selected_editable_objects=nesneler):
            bpy.ops.object.join()
    bpy.context.view_layer.update()
    o.data.materials.clear()
    for p in o.data.polygons:
        p.material_index = 0
    while len(o.data.uv_layers) > 1:
        o.data.uv_layers.remove(o.data.uv_layers[-1])
    return o


def azalt(o, oran):
    if oran < 1:
        m = o.modifiers.new("azalt", "DECIMATE")
        m.ratio = oran
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier=m.name)
    return o


def sac(rng, aglar, adet, yaricap, kucuk, buyuk, egim=0.15, gom=0.0):
    """Ağlardan adet tanesini dairenin içine serper; ortası sık, kıyısı seyrek."""
    liste = []
    for _ in range(adet):
        r, a, s = yaricap * rng.random() ** 0.7, rng.uniform(0, math.tau), rng.uniform(kucuk, buyuk)
        don = Matrix.Rotation(rng.uniform(-egim, egim), 4, "X") @ Matrix.Rotation(rng.uniform(0, math.tau), 4, "Z")
        liste.append((rng.choice(aglar), Matrix.Translation(Vector((r * math.cos(a), r * math.sin(a), -gom * s))) @ don @ Matrix.Scale(s, 4)))
    return liste


def parcalar():
    """ad -> üç düzeyin her biri için (parça listesi, azaltma oranı)."""
    b, g, h, y, t, k, c = (modeller(ad) for ad in KAYNAKLAR)
    # "single" parçaları bükülmemiş tek şerit, yakından çubuk gibi durur
    kisa = [v for n, v in b.items() if n.startswith(("medium", "small"))]
    basak = [v for n, v in b.items() if n.startswith("seedling")]
    sonuc = {}
    for ad, tohum, sik in (("Ot1", 1, 90), ("Ot2", 2, 60)):
        # Uzakta az sayıda iri yaprak aynı kalabalığı verir
        sonuc[ad] = [(sac(random.Random(tohum), kisa, int(sik * p), 0.45, 1.4 * b2, 2.4 * b2) + sac(random.Random(tohum + 9), basak, n, 0.4, 1.0, 1.5), 1.0)
                     for p, b2, n in ((1, 1, 4), (0.4, 1.35, 1), (0.14, 2.0, 0))]
    # Duvar dibinde, taş arasında biten küçük tutam
    sonuc["Tutam"] = [(sac(random.Random(3), kisa, n, 0.11, 1.6 * b2, 2.7 * b2, 0.3), 1.0) for n, b2 in ((22, 1), (9, 1.3), (4, 1.7))]
    tek = Matrix.Identity(4)
    uzun = [(g["d"], tek), (g["a"], Matrix.Translation((0.2, 0.13, 0)))]
    sonuc["OtUzun"] = [(uzun, 0.45), (uzun, 0.16), (uzun, 0.05)]
    for ad, harf in (("Hindiba1", "a"), ("Hindiba2", "c")):
        sonuc[ad] = [([(h[f"{harf}_LOD{d}"], Matrix.Scale(1.2, 4))], o) for d, o in ((2, 1), (3, 1), (3, 0.5))]
    sonuc["Yabani"] = [([(y[f"a_LOD{d}"], Matrix.Scale(1.3, 4))], 1) for d in (1, 2, 3)]
    tas = [t[f"{x}_LOD3"] for x in "ace"]
    for ad, tohum, n in (("Cakil1", 4, 15), ("Cakil2", 5, 9)):
        liste = sac(random.Random(tohum), tas, n, 0.7, 0.35, 1.3, 0.5, 0.008)
        sonuc[ad] = [(liste, 0.5), (liste, 0.16), (liste, 0.05)]
    for ad, harf in (("Kaya1", "a"), ("Kaya2", "d")):
        sonuc[ad] = [([(k[f"{harf}_LOD3"], Matrix.Translation((0, 0, -0.03)))], o) for o in (0.8, 0.25, 0.07)]
    for ad, harf in (("Cali1", "a"), ("Cali2", "b")):
        sonuc[ad] = [([(c[f"{harf}_LOD{d}"], tek)], o) for d, o in ((1, 1), (2, 0.8), (2, 0.3))]
    return sonuc


def renk(ad):
    """Yaprağın rengiyle saydamlığını tek resimde toplar."""
    d = os.path.join(INDIRILEN, ad, "textures", ad)
    if not os.path.exists(d + "_alpha_1k.png"):
        return
    r, a = bpy.data.images.load(d + "_diff_1k.jpg"), bpy.data.images.load(d + "_alpha_1k.png")
    p, q = np.empty(len(r.pixels), np.float32), np.empty(len(a.pixels), np.float32)
    r.pixels.foreach_get(p)
    a.pixels.foreach_get(q)
    p[3::4] = q[0::4]
    y = bpy.data.images.new(ad, *r.size, alpha=True)
    y.alpha_mode = "STRAIGHT"
    y.pixels.foreach_set(p)
    y.filepath_raw = os.path.join(INDIRILEN, ad + "_renk.png")
    y.file_format = "PNG"
    y.save()


bpy.ops.wm.read_factory_settings(use_empty=True)
for ad in KAYNAKLAR:
    indir(ad)
    renk(ad)
os.makedirs(CIKTI, exist_ok=True)
for ad, duzeyler in parcalar().items():
    for d, (liste, oran) in enumerate(duzeyler):
        o = azalt(birlestir(liste), oran)
        o.name = o.data.name = f"{ad}_{d}"
        o.data.calc_loop_triangles()
        print("YER", o.name, len(o.data.loop_triangles), [round(x, 2) for x in o.dimensions])
        bpy.ops.object.select_all(action="DESELECT")
        o.select_set(True)
        bpy.ops.export_scene.gltf(filepath=os.path.join(CIKTI, f"{ad}_{d}.glb"), use_selection=True, export_materials="NONE", export_yup=True)
        bpy.data.objects.remove(o)
