"""
Hevsel'in ağaçlarını, çalılarını, sebzelerini ve kayalarını (#287) üretir. Yaprak ve çiçekler önce dal dal
modellenip tek bir dokuya çizilir, ağaçlar o dokudan kesilmiş kartlarla giydirilir. Her model dört ayrıntı basamağıyla çıkar.
Çıktı Saved/Bahce altına yazılır; Araclar/bahce_kur.py onu Unreal'a alır.

  blender -b --factory-startup -P Araclar/bahce_modelleri.py [-- doku | model]

Mevsim Newroz, yani mart sonu: badem, erik ve kayısı yapraktan önce çiçekte; kavak ile söğüt yeni yapraklanmış,
dut ve meşe daha tomurcukta, alıç yapraklı. Türlerin kaynağı Kaynaklar/Modeller/KAYNAK.md'de.
"""
import math
import json
import os
import random
import sys
import urllib.request

import bpy
import numpy as np

CIKTI = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved", "Bahce")
HUCRE = 512  # dokudaki bir karenin kenarı
SIRA = 4
KARELER = ["kavak1", "kavak2", "sogut1", "sogut2", "cicek1", "cicek2", "cicek3", "dut1",
           "dut2", "mese1", "mese2", "alic1", "ot", "marul", "sogan", "kamis"]


# --- Yaprak dokusu -------------------------------------------------------------
# Taranmış gerçek yapraklar (Poly Haven, CC0). Üç resim yan yana durur, dördüncü sütun beyazdır: fotoğrafı olmayan her şey oradan okur.
FOTOLAR = ("shrub_02", "shrub_03", "shrub_04")
FOTO = 1024
BEYAZ = (3.5 / 4, 0.5)
# Tür: resim numarası, yaprağın resimdeki kutusu (x, y, en, boy); sap altta, uç üstte
TARANMIS = {
    "kavak": [(1, 326, 125, 195, 231), (1, 33, 320, 284, 343), (1, 474, 391, 129, 199), (1, 490, 620, 276, 334)],
    "korpe": [(1, 55, 44, 215, 258), (1, 307, 644, 103, 138), (1, 52, 692, 196, 230)],
    "sogut": [(0, 852, 415, 112, 421), (0, 700, 421, 112, 419)],
    "mese": [(2, 543, 82, 82, 290), (2, 135, 104, 94, 223), (2, 242, 658, 93, 279), (2, 385, 718, 105, 230)],
    "kuru": [(2, 443, 413, 104, 229), (2, 55, 741, 94, 222)],
    "alic": [(2, 565, 702, 86, 198), (2, 623, 397, 86, 198), (2, 385, 718, 105, 230)],
}
TARANMIS["dut"] = TARANMIS["kavak"]
SERIT = {}  # kutu -> (sol, sağ, ortalama renk)


def fotolari_ac():
    """Taranmış yaprakları indirip tek resimde toplar, her birinin kenarını satır satır bulur."""
    hepsi = np.ones((FOTO, FOTO * 4, 4), np.float32)
    alfa = []
    for no, ad in enumerate(FOTOLAR):
        with urllib.request.urlopen(urllib.request.Request(f"https://api.polyhaven.com/files/{ad}", headers={"User-Agent": "newroz-kit"}), timeout=120) as y:
            liste = json.load(y)
        for harita in ("Diffuse", "Alpha"):
            yol = os.path.join(CIKTI, f"{ad}_{harita}.png")
            if not os.path.exists(yol):
                with urllib.request.urlopen(urllib.request.Request(liste[harita]["1k"]["png"]["url"], headers={"User-Agent": "newroz-kit"}), timeout=120) as y, open(yol, "wb") as f:
                    f.write(y.read())
            resim = bpy.data.images.load(yol)
            px = np.empty(len(resim.pixels), np.float32)
            resim.pixels.foreach_get(px)
            px = px.reshape(FOTO, FOTO, -1)[::-1]  # Blender alttan başlar
            if harita == "Diffuse":
                renkli = px[..., :3]
                hepsi[:, no * FOTO:(no + 1) * FOTO, :3] = np.where(renkli <= 0.04045, renkli / 12.92, ((renkli + 0.055) / 1.055) ** 2.4)
            else:
                alfa.append(px[..., 0] > 0.4)
            bpy.data.images.remove(resim)
    for kutu in {k for liste in TARANMIS.values() for k in liste}:
        no, x, y, en, boy = kutu
        sol, sag = [], []
        for satir in alfa[no][y:y + boy, x:x + en]:
            # Satırdaki en uzun dolu parça: yanından geçen ince saplar yaprak sayılmaz
            kenar = np.flatnonzero(np.diff(np.concatenate([[0], satir.astype(np.int8), [0]])))
            bas, son = kenar[::2], kenar[1::2]
            k = int(np.argmax(son - bas)) if len(bas) else -1
            sol.append(bas[k] if len(bas) else (sol[-1] if sol else en // 2))
            sag.append(son[k] if len(bas) else (sag[-1] if sag else en // 2))
        parca = hepsi[y:y + boy, no * FOTO + x:no * FOTO + x + en, :3][alfa[no][y:y + boy, x:x + en]]
        SERIT[kutu] = (np.array(sol[::-1]), np.array(sag[::-1]), parca.mean(0))
    resim = bpy.data.images.new("Fotolar", FOTO * 4, FOTO, alpha=False, float_buffer=True)
    resim.colorspace_settings.name = "Non-Color"  # zaten doğrusal
    resim.pixels.foreach_set(hepsi[::-1].ravel())
    return resim


def taranmis_yaprak(c, yer, aci, boy, tur, renk, z, sans, kivrim):
    """Taranmış bir yaprağı kendi kenarından kesip dala takar."""
    kutu = sans.choice(TARANMIS[tur])
    no, x0, y0, _en, uzun = kutu
    sol, sag, ortalama = SERIT[kutu]
    n, yan, egri, ters = 18, sans.uniform(0.6, 1.0), sans.uniform(-kivrim, kivrim), sans.choice((-1, 1))
    # Tarama türün rengine çekilir ama damarı, lekesi ve kenarı kendi kalır
    ton = (np.array(renk) / ortalama) ** 0.65 * sans.uniform(0.56, 0.95)
    dip, uc = (sol[1] + sag[1]) / 2, (sol[-2] + sag[-2]) / 2
    koseler, uvler = [], []
    for i in range(n + 1):
        t = i / n
        satir = min(uzun - 1, int(t * (uzun - 1)))
        orta = dip + (uc - dip) * t
        for kenar in (sol[satir] + 0.5, (sol[satir] + sag[satir]) / 2, sag[satir] - 0.5):
            p = np.array([(kenar - orta) / uzun * yan * ters + egri * t * t, t]) * boy
            q = don(p, aci) + yer
            koseler.append((q[0], q[1], z + 0.03 * abs(kenar - orta) / uzun * boy))
            uvler.append(((no * FOTO + x0 + kenar) / (FOTO * 4), 1 - (y0 + uzun - 1 - satir + 0.5) / FOTO))
    # İki yarı ışığı ayrı alır
    for k, isik in ((0, 1.1), (1, 0.84)):
        c.ekle(koseler, [(3 * i + k, 3 * i + k + 1, 3 * i + k + 4, 3 * i + k + 3) for i in range(n)], tuple(ton * isik), uvler)


class Cizim:
    """Renkli üçgenler toplayan basit bir ağ."""

    def __init__(self):
        self.kose, self.yuz, self.renk, self.uv = [], [], [], []

    def ekle(self, koseler, yuzler, renk, uvler=None):
        n = len(self.kose)
        self.kose += [tuple(k) for k in koseler]
        self.uv += uvler or [BEYAZ] * len(koseler)
        for y in yuzler:
            self.yuz.append(tuple(i + n for i in y))
            self.renk.append(renk if not callable(renk) else renk(y))


def don(v, aci):
    c, s = math.cos(aci), math.sin(aci)
    return np.array([v[0] * c - v[1] * s, v[0] * s + v[1] * c])


# Yaprağın boyunca (0-1) yarı genişliği
BICIM = {
    "genis": lambda t: 0.33 * math.sin(math.pi * min(1, t ** 1.35)) ** 0.65 * (1 + 0.07 * math.sin(t * 45)),
}


def yaprak(c, yer, aci, boy, bicim, renk, z, sans, kivrim=0.25):
    """Orta damarından hafif katlanmış bir yaprak; iki yarısı ayrı ışık alır."""
    if bicim in TARANMIS:
        return taranmis_yaprak(c, yer, aci, boy, bicim, renk, z, sans, kivrim)
    n = 30
    yan = sans.uniform(0.55, 1.0)  # yandan görünen yaprak dar durur
    egri = sans.uniform(-kivrim, kivrim)
    orta, sol, sag, ic1, ic2 = [], [], [], [], []
    for i in range(n + 1):
        t = i / n
        g = max(0.0, BICIM[bicim](t)) * boy * yan
        p = np.array([egri * t * t * boy, t * boy])
        for liste, x in ((orta, 0), (sol, -g), (sag, g), (ic1, -0.03 * boy * (1 - t)), (ic2, 0.03 * boy * (1 - t))):
            q = don(p + np.array([x, 0]), aci) + yer
            liste.append((q[0], q[1], z + 0.02 * abs(x) + (0.004 if x == 0 or liste in (ic1, ic2) else 0)))
    ton = sans.uniform(0.82, 1.15)
    sari = sans.uniform(-0.08, 0.10)
    taban = np.array(renk) * ton * np.array([1 + sari, 1, 1 - sari])
    for kenar, isik in ((sol, 1.10), (sag, 0.86)):
        c.ekle(orta + kenar, [(i, i + 1, n + 2 + i, n + 1 + i) for i in range(n)],
               lambda y, b=isik, N=n: tuple(taban * b * (0.90 + 0.16 * min(y) / N)))
    for i in range(4, n - 2, 3):  # yan damarlar
        for kenar in (sol, sag):
            a, b = np.array(orta[i]), np.array(kenar[min(i + 5, n - 1)])
            u = np.array([0, 0.006 * boy, 0.0])
            c.ekle([tuple(a + (0, 0, 0.02)), tuple(a + u + (0, 0, 0.02)), tuple(b * 0.96 + a * 0.04 + (0, 0, 0.02))], [(0, 1, 2)], tuple(taban * 1.3 + 0.01))
    c.ekle(ic1 + ic2, [(i, i + 1, n + 2 + i, n + 1 + i) for i in range(n)], tuple(np.minimum(taban * 1.35 + 0.015, 1)))


def cicek(c, yer, cap, z, sans, pembe):
    """Beş taçyapraklı erik, badem ve kayısı çiçeği."""
    egim, basla = sans.uniform(0.6, 1.0), sans.uniform(0, 6.3)
    eksen = sans.uniform(0, 3.14)
    beyaz = np.array([0.86, 0.80, 0.80]) * sans.uniform(0.86, 1.04)
    dip = np.array([0.80, 0.42, 0.50]) if pembe else np.array([0.82, 0.70, 0.62])

    def yatik(p):
        q = don(p, -eksen)
        return don(np.array([q[0], q[1] * egim]), eksen) + yer

    for k in range(5):
        a = basla + k * math.tau / 5
        halka = []
        for i in range(9):
            t = i / 8 * math.tau
            r = np.array([0.30 * math.cos(t) * cap * 0.52, (0.29 + 0.24 * math.sin(t)) * cap])
            halka.append(yatik(don(r, a)))
        orta = yatik(don(np.array([0, 0.30 * cap]), a))
        isik = 0.92 + 0.10 * math.sin(a + 0.8)
        n = [(p[0], p[1], z + 0.004 * k) for p in halka] + [(orta[0], orta[1], z + 0.004 * k + 0.003)]
        for i in range(8):
            ic = (halka[i][0] - yer[0]) ** 2 + (halka[i][1] - yer[1]) ** 2 < (0.25 * cap) ** 2
            renk = beyaz * isik * (0.7 if ic else 1) + dip * (0.3 if ic else 0)
            c.ekle([n[i], n[i + 1], n[9]], [(0, 1, 2)], tuple(np.minimum(renk, 0.92)))
    for _ in range(9):  # erkek organlar
        a, r = sans.uniform(0, 6.3), sans.uniform(0.05, 0.2) * cap
        p = yatik(np.array([math.cos(a) * r, math.sin(a) * r]))
        s = cap * 0.028
        c.ekle([(p[0] - s, p[1] - s, z + 0.04), (p[0] + s, p[1] - s, z + 0.04), (p[0], p[1] + s, z + 0.04)], [(0, 1, 2)], (0.72, 0.50, 0.10))


def cubuk(c, noktalar, kalin, ince, renk, z):
    n = len(noktalar)
    a, b, o = [], [], []
    for i, p in enumerate(noktalar):
        d = np.array(noktalar[min(i + 1, n - 1)]) - np.array(noktalar[max(i - 1, 0)])
        d = d / (np.linalg.norm(d) + 1e-9)
        w = (kalin + (ince - kalin) * i / (n - 1)) / 2
        a.append((p[0] - d[1] * w, p[1] + d[0] * w, z))
        b.append((p[0] + d[1] * w, p[1] - d[0] * w, z))
        o.append((p[0], p[1], z + w))
    c.ekle(a + o, [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)], tuple(np.array(renk) * 1.25))
    c.ekle(o + b, [(i, i + 1, n + i + 1, n + i) for i in range(n - 1)], tuple(np.array(renk) * 0.7))


def dallar(sans, sayi, yayil, boy=0.9, egim=0.06):
    """Karenin altından çıkan ana sap ve yan sürgünler."""
    def cizgi(p, a, uz, bukum):
        liste = [np.array(p)]
        for _ in range(12):
            a += bukum / 12 + sans.uniform(-0.05, 0.05)
            liste.append(liste[-1] + np.array([math.sin(a), math.cos(a)]) * uz / 12)
        return liste
    ana = cizgi((0.5, 0.0), sans.uniform(-egim, egim), boy, sans.uniform(-0.25, 0.25))
    hepsi = [ana]
    for i in range(sayi):
        t = 0.12 + 0.72 * i / max(1, sayi - 1)
        yon = 1 if i % 2 else -1
        hepsi.append(cizgi(ana[int(t * 12)], yon * yayil * sans.uniform(0.75, 1.2), (0.62 - 0.36 * t) * sans.uniform(0.85, 1.15), -yon * 0.35))
    return hepsi


def boyunca(liste, sayi, sans, bas=0.1):
    for i in range(sayi):
        t = (bas + (1 - bas) * (i + sans.random() * 0.6) / sayi) * (len(liste) - 1)
        k = min(int(t), len(liste) - 2)
        p = liste[k] + (liste[k + 1] - liste[k]) * (t - k)
        d = liste[k + 1] - liste[k]
        yield p, math.atan2(d[1], d[0]) - math.pi / 2, t / (len(liste) - 1)


def kare(ad):
    c, sans = Cizim(), random.Random(ad)
    derin = lambda: sans.uniform(0.0, 0.25)
    if ad.startswith("kavak"):
        for j, d in enumerate(dallar(sans, 14, 0.72)):
            cubuk(c, d, 0.013 if j == 0 else 0.008, 0.003, (0.16, 0.13, 0.08), 0.1)
            for p, a, t in boyunca(d, 16 if j == 0 else 11, sans):
                renk = (0.20, 0.27, 0.05) if t < 0.75 else (0.30, 0.29, 0.07)  # uçtaki körpe yaprak bakıra çalar
                yaprak(c, p, a + sans.choice((-1, 1)) * sans.uniform(0.5, 1.7), sans.uniform(0.055, 0.095) * (1.1 - 0.35 * t), "kavak" if t < 0.75 else "korpe", renk, derin(), sans)
    elif ad.startswith("sogut"):
        for j, d in enumerate(dallar(sans, 15, 0.52)):
            cubuk(c, d, 0.010 if j == 0 else 0.006, 0.002, (0.33, 0.27, 0.07), 0.1)
            for p, a, t in boyunca(d, 30 if j == 0 else 20, sans):
                yaprak(c, p, a + sans.choice((-1, 1)) * sans.uniform(0.25, 0.9), sans.uniform(0.07, 0.13) * (1.05 - 0.4 * t), "sogut", (0.27, 0.36, 0.09), derin(), sans)
    elif ad.startswith("cicek"):
        seyrek = ad == "cicek3"
        for j, d in enumerate(dallar(sans, 12, 0.78)):
            cubuk(c, d, 0.018 if j == 0 else 0.010, 0.004, (0.10, 0.065, 0.05), 0.1)
            for p, a, t in boyunca(d, (15 if j == 0 else 11) if not seyrek else 7, sans, 0.04):
                p = p + np.array([sans.uniform(-1, 1), sans.uniform(-1, 1)]) * 0.022
                if sans.random() < 0.12:
                    s = 0.011
                    c.ekle([(p[0] + math.cos(k) * s, p[1] + math.sin(k) * s, 0.28) for k in range(6)], [(0, 1, 2, 3, 4, 5)], (0.72, 0.34, 0.42))
                else:
                    cicek(c, p, sans.uniform(0.058, 0.078), derin(), sans, sans.random() < 0.6)
            if seyrek or t > 0.8:
                for p, a, t in boyunca(d, 6 if seyrek else 1, sans, 0.6):
                    yaprak(c, p, a + sans.uniform(-0.8, 0.8), sans.uniform(0.035, 0.055), "sogut", (0.26, 0.33, 0.08), 0.26, sans)
    elif ad.startswith("dut"):
        for j, d in enumerate(dallar(sans, 11, 0.72)):
            cubuk(c, d, 0.016 if j == 0 else 0.009, 0.003, (0.20, 0.15, 0.10), 0.1)
            for p, a, t in boyunca(d, 11 if j == 0 else 7, sans, 0.2):
                yaprak(c, p, a + sans.choice((-1, 1)) * sans.uniform(0.4, 1.4), sans.uniform(0.07, 0.13) * (1.1 - 0.4 * t), "dut", (0.19, 0.31, 0.05), derin(), sans)
    elif ad.startswith("mese"):
        for j, d in enumerate(dallar(sans, 12, 0.80)):
            cubuk(c, d, 0.018 if j == 0 else 0.011, 0.004, (0.15, 0.12, 0.09), 0.1)
            kuru = ad == "mese2"
            for p, a, t in boyunca(d, 9 if kuru else 13, sans, 0.25):
                solgun = kuru or sans.random() < 0.18
                renk = (0.23, 0.15, 0.07) if solgun else (0.20, 0.23, 0.07)
                yaprak(c, p, a + sans.choice((-1, 1)) * sans.uniform(0.3, 1.4), sans.uniform(0.06, 0.11), "kuru" if solgun else "mese", renk, derin(), sans)
    elif ad.startswith("alic"):
        for j, d in enumerate(dallar(sans, 13, 0.85)):
            cubuk(c, d, 0.015 if j == 0 else 0.009, 0.003, (0.17, 0.14, 0.11), 0.1)
            for p, a, t in boyunca(d, 17 if j == 0 else 12, sans, 0.05):
                yaprak(c, p, a + sans.choice((-1, 1)) * sans.uniform(0.3, 1.6), sans.uniform(0.045, 0.08), "alic", (0.13, 0.22, 0.045), derin(), sans)
    elif ad in ("ot", "kamis", "sogan"):
        sayi = {"ot": 75, "kamis": 26, "sogan": 22}[ad]
        for _ in range(sayi):
            x, a = 0.5 + sans.gauss(0, 0.16 if ad == "ot" else 0.2), sans.gauss(0, 0.20 if ad != "kamis" else 0.07)
            uz = sans.uniform(0.35, 0.95) if ad != "sogan" else sans.uniform(0.55, 0.92)
            p, d = [np.array([x, 0.0])], a
            for _ in range(10):
                d += sans.uniform(0, 0.09) * (1 if a > 0 else -1)
                p.append(p[-1] + np.array([math.sin(d), math.cos(d)]) * uz / 10)
            kuru = ad == "kamis" and sans.random() < 0.6 or ad == "ot" and sans.random() < 0.13
            renk = {"ot": (0.15, 0.25, 0.05), "kamis": (0.19, 0.26, 0.07), "sogan": (0.11, 0.24, 0.08)}[ad] if not kuru else (0.42, 0.33, 0.17)
            cubuk(c, p, {"ot": 0.011, "kamis": 0.015, "sogan": 0.021}[ad], 0.002, np.array(renk) * sans.uniform(0.75, 1.25), sans.uniform(0, 0.3))
            if ad == "kamis":
                for q, b, _t in boyunca(p, 5, sans, 0.3):
                    yaprak(c, q, b + sans.choice((-1, 1)) * sans.uniform(0.4, 0.8), sans.uniform(0.16, 0.30), "sogut", np.array(renk) * 1.1, sans.uniform(0, 0.3), sans)
    elif ad == "marul":
        yaprak(c, np.array([0.5, 0.01]), 0.0, 0.97, "genis", (0.17, 0.33, 0.05), 0.1, sans, 0.05)
        yaprak(c, np.array([0.5, 0.01]), 0.12, 0.6, "genis", (0.21, 0.37, 0.07), 0.2, sans, 0.05)
    return c


def sahne_temizle():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def doku_ciz():
    sahne_temizle()
    sahne = bpy.context.scene
    sahne.render.engine = "CYCLES"
    sahne.cycles.samples = 24
    sahne.cycles.use_denoising = False
    sahne.render.film_transparent = True
    sahne.render.resolution_x = sahne.render.resolution_y = HUCRE * 2
    sahne.view_settings.view_transform = "Raw"
    sahne.render.image_settings.file_format = "OPEN_EXR"
    sahne.render.image_settings.color_mode = "RGBA"
    dunya = bpy.data.worlds.new("Dunya")
    sahne.world = dunya
    mal = bpy.data.materials.new("Renk")
    mal.use_nodes = True
    d, b = mal.node_tree.nodes, mal.node_tree.links
    d.clear()
    nitelik, golge = d.new("ShaderNodeAttribute"), d.new("ShaderNodeAmbientOcclusion")
    nitelik.attribute_name = "Renk"
    golge.inputs["Distance"].default_value = 0.12
    golge.samples = 8
    aralik = d.new("ShaderNodeMapRange")
    aralik.inputs["To Min"].default_value = 0.42
    b.new(golge.outputs["AO"], aralik.inputs["Value"])
    carp = d.new("ShaderNodeVectorMath")
    carp.operation = "SCALE"
    foto, boya = d.new("ShaderNodeTexImage"), d.new("ShaderNodeVectorMath")
    foto.image = fotolari_ac()
    foto.interpolation = "Cubic"
    boya.operation = "MULTIPLY"
    b.new(nitelik.outputs["Color"], boya.inputs[0])
    b.new(foto.outputs["Color"], boya.inputs[1])
    b.new(boya.outputs["Vector"], carp.inputs[0])
    b.new(aralik.outputs["Result"], carp.inputs["Scale"])
    isik, son = d.new("ShaderNodeEmission"), d.new("ShaderNodeOutputMaterial")
    b.new(carp.outputs["Vector"], isik.inputs["Color"])
    b.new(isik.outputs["Emission"], son.inputs["Surface"])
    kam = bpy.data.cameras.new("Kamera")
    kam.type = "ORTHO"
    kam.ortho_scale = 1.0
    kamera = bpy.data.objects.new("Kamera", kam)
    kamera.location = (0.5, 0.5, 5)
    sahne.collection.objects.link(kamera)
    sahne.camera = kamera
    atlas = np.zeros((HUCRE * SIRA, HUCRE * SIRA, 4), np.float32)
    gecici = os.path.join(CIKTI, "kare.exr")
    for no, ad in enumerate(KARELER):
        c = kare(ad)
        ag = bpy.data.meshes.new(ad)
        ag.from_pydata(c.kose, [], c.yuz)
        ag.materials.append(mal)
        renk = ag.attributes.new("Renk", "FLOAT_COLOR", "FACE")
        renk.data.foreach_set("color", np.array([[*r, 1.0] for r in c.renk], np.float32).ravel())
        sira = np.empty(len(ag.loops), np.int32)
        ag.loops.foreach_get("vertex_index", sira)
        ag.uv_layers.new(name="UV").data.foreach_set("uv", np.array(c.uv, np.float32)[sira].ravel())
        n = bpy.data.objects.new(ad, ag)
        sahne.collection.objects.link(n)
        sahne.render.filepath = gecici
        bpy.ops.render.render(write_still=True)
        bpy.data.objects.remove(n)
        r = bpy.data.images.load(gecici, check_existing=False)
        px = np.empty(len(r.pixels), np.float32)
        r.pixels.foreach_get(px)
        px = px.reshape(HUCRE * 2, HUCRE * 2, 4)
        bpy.data.images.remove(r)
        px = px.reshape(HUCRE, 2, HUCRE, 2, 4).mean((1, 3))
        renkli = px[..., :3] / np.maximum(px[..., 3:], 1e-4)
        # Saydam yerler en yakın rengi alsın: küçük boylarda kenarlar kararmasın
        dolu = px[..., 3] > 0.35
        renkli[~dolu] = 0
        agirlik = dolu.astype(np.float32)
        ortalama = renkli[dolu].mean(0)
        for _ in range(24):
            t = sum(np.roll(renkli * agirlik[..., None], k, e) for e in (0, 1) for k in (-1, 1))
            a = sum(np.roll(agirlik, k, e) for e in (0, 1) for k in (-1, 1))
            yeni = (agirlik == 0) & (a > 0)
            renkli[yeni] = t[yeni] / a[yeni][:, None]
            agirlik[yeni] = 1
        renkli[agirlik == 0] = ortalama
        # Karenin kenarına değen alfa komşu kareye taşmasın (alt kenar sapın girdiği yer, o kalır)
        alfa = px[..., 3].copy()
        alfa[-4:], alfa[:, :4], alfa[:, -4:], alfa[:1] = 0, 0, 0, 0
        s, k = divmod(no, SIRA)
        # Blender resmi alttan başlar; atlasın ilk sırası üstte
        y = (SIRA - 1 - s) * HUCRE
        atlas[y:y + HUCRE, k * HUCRE:(k + 1) * HUCRE] = np.dstack([renkli, alfa])
        print("Bahce kare", ad, f"doluluk {dolu.mean():.2f}")
    os.remove(gecici)
    dogrusal = np.clip(atlas[..., :3], 0, 1)
    atlas[..., :3] = np.where(dogrusal <= 0.0031308, dogrusal * 12.92, 1.055 * dogrusal ** (1 / 2.4) - 0.055)
    resim = bpy.data.images.new("T_BahceYaprak", HUCRE * SIRA, HUCRE * SIRA, alpha=True)
    resim.alpha_mode = "CHANNEL_PACKED"
    resim.pixels.foreach_set(atlas.ravel())
    resim.filepath_raw = os.path.join(CIKTI, "T_BahceYaprak.png")
    resim.file_format = "PNG"
    resim.save()


# --- Ağaç ---------------------------------------------------------------------
def birim(v):
    return v / (np.linalg.norm(v) + 1e-9)


def dik(v):
    e = np.array([0, 0, 1.0]) if abs(v[2]) < 0.9 else np.array([1.0, 0, 0])
    a = birim(np.cross(v, e))
    return a, np.cross(v, a)


class Agac:
    def __init__(self, tohum):
        self.s = random.Random(tohum)
        self.dal = []    # (noktalar, yarıçaplar, basamak)
        self.kart = []   # (yer, yön, boy, en, kare)

    def surgun(self, bas, yon, uz, r, basamak, adim, oynak, yukari, uc=0.25):
        p, d, ps, rs = np.array(bas, float), birim(np.array(yon, float)), [], []
        for i in range(adim + 1):
            ps.append(p.copy())
            rs.append(r * (1 - (1 - uc) * (i / adim) ** 0.9))
            d = birim(d + np.array([self.s.gauss(0, oynak), self.s.gauss(0, oynak), self.s.gauss(0, oynak) + yukari]))
            p = p + d * uz / adim
        self.dal.append((ps, rs, basamak))
        return ps, rs

    def yandan(self, ps, t, aci, donus):
        k = min(int(t * (len(ps) - 1)), len(ps) - 2)
        p = ps[k] + (ps[k + 1] - ps[k]) * (t * (len(ps) - 1) - k)
        d = birim(ps[k + 1] - ps[k])
        a, b = dik(d)
        return p, birim(d * math.cos(aci) + (a * math.cos(donus) + b * math.sin(donus)) * math.sin(aci)), k

    def giydir(self, ps, bas, sayi, boy, kareler, aci=0.7, uc=True, en=0.85):
        for i in range(sayi):
            t = bas + (1 - bas) * (i + self.s.random()) / sayi
            p, d, _ = self.yandan(ps, min(t, 0.999), self.s.uniform(0.35, 1) * aci, self.s.uniform(0, math.tau))
            b = boy * self.s.uniform(0.8, 1.2)
            self.kart.append((p, d, b, b * en, self.s.choice(kareler)))
        if uc:
            b = boy * self.s.uniform(0.9, 1.2)
            self.kart.append((ps[-1] - birim(ps[-1] - ps[-2]) * b * 0.15, birim(ps[-1] - ps[-2]), b, b * en, self.s.choice(kareler)))


def kavak(tohum, H=15.0):
    """Serviye benzeyen dar kavak: dallar gövdeye yakın, dik çıkar."""
    a = Agac(tohum)
    s = a.s
    g, r = a.surgun((0, 0, 0), (0, 0, 1), H, 0.20, 0, 16, 0.022, 0.05, 0.12)
    n = 46
    for i in range(n):
        t = 0.10 + 0.86 * (i / n) ** 0.95
        uz = (0.5 + 4.6 * min(1, t / 0.32) ** 0.6 * (1 - t) ** 0.85) * s.uniform(0.8, 1.15)
        p, d, k = a.yandan(g, t, s.uniform(0.42, 0.62), i * 2.4 + s.uniform(-0.4, 0.4))
        ps, _ = a.surgun(p, d, uz, max(0.018, r[k] * 0.30), 1, 5, 0.05, 0.13)
        a.giydir(ps, 0.22, 7, 0.95, ("kavak1", "kavak2"), 0.75)
        for j in range(2):
            q, e, _k = a.yandan(ps, s.uniform(0.3, 0.75), s.uniform(0.4, 0.7), s.uniform(0, 6.28))
            qs, _ = a.surgun(q, e, uz * 0.38, 0.012, 2, 3, 0.05, 0.12)
            a.giydir(qs, 0.2, 3, 0.85, ("kavak1", "kavak2"), 0.7)
    a.giydir(g, 0.88, 8, 0.9, ("kavak1", "kavak2"), 0.5)
    return a


def catalli(tohum, H, govde, r, ana, egim, kareler, kart, sayi, yayil=0.55, sark=0.0, alt=3, sik=1.0, en=0.95):
    """Yere yakın çatallanan, tacı yuvarlak ağaç: meyve ağaçları, dut, söğüt, meşe, alıç."""
    a = Agac(tohum)
    s = a.s
    g, _ = a.surgun((0, 0, 0), (s.uniform(-0.12, 0.12), s.uniform(-0.12, 0.12), 1), govde, r, 0, 5, 0.07, 0.03, 0.72)
    kalan = H - govde
    for i in range(ana):
        yon = i * math.tau / ana + s.uniform(-0.35, 0.35)
        dik_aci = egim * s.uniform(0.65, 1.2) if i else egim * 0.2
        d = np.array([math.cos(yon) * math.sin(dik_aci), math.sin(yon) * math.sin(dik_aci), math.cos(dik_aci)])
        p = g[-1] - np.array([0, 0, s.uniform(0, 0.12) * govde])
        ps, rs = a.surgun(p, d, kalan * s.uniform(0.78, 1.0), r * 0.55, 1, 7, 0.09, 0.05, 0.22)
        for j in range(int(6 * sik)):
            t = 0.22 + 0.72 * j / (6 * sik)
            q, e, k = a.yandan(ps, t, s.uniform(0.55, 1.0), j * 2.4 + s.uniform(-0.5, 0.5))
            uz = kalan * yayil * (1.05 - 0.6 * t) * s.uniform(0.75, 1.15)
            qs, qr = a.surgun(q, e, uz, rs[k] * 0.55, 2, 5, 0.10, 0.05 - sark, 0.25)
            for m in range(alt):
                u, f, k2 = a.yandan(qs, 0.3 + 0.6 * m / alt, s.uniform(0.5, 1.0), m * 2.4 + s.uniform(-0.5, 0.5))
                us, _ = a.surgun(u, f, uz * 0.45 * s.uniform(0.8, 1.2) * (1 + sark * 5), max(0.008, qr[k2] * 0.5), 3, 4, 0.09, 0.03 - sark * 2.2, 0.3)
                a.giydir(us, 0.15, sayi, kart, kareler, 0.9 if not sark else 0.4, True, en)
            a.giydir(qs, 0.45, sayi, kart, kareler, 0.9 if not sark else 0.4, True, en)
        a.giydir(ps, 0.6, sayi, kart, kareler, 0.8)
    return a


def cali(tohum, H, en, sap, kareler, kart, sayi):
    """Dipten çıkan çok saplı çalı."""
    a = Agac(tohum)
    s = a.s
    for i in range(sap):
        yon, ac = i * 2.4 + s.uniform(-0.3, 0.3), s.uniform(0.15, 1.0) * en
        d = (math.cos(yon) * math.sin(ac), math.sin(yon) * math.sin(ac), math.cos(ac))
        ps, _ = a.surgun((d[0] * 0.1, d[1] * 0.1, -0.05), d, H * s.uniform(0.7, 1.05), 0.018 * H + 0.006, 1, 5, 0.09, 0.04)
        a.giydir(ps, 0.12, sayi, kart, kareler, 1.0)
    return a


class Ag:
    """İki malzemeli (0 kabuk, 1 yaprak) çıktı ağı; köşe rengi: R sallanma, G kartın rastlantısı, B gölge."""

    def __init__(self):
        self.k, self.n, self.uv, self.c, self.f, self.m = [], [], [], [], [], []

    def ekle(self, k, n, uv, c, f, m):
        b = len(self.k)
        self.k += k
        self.n += n
        self.uv += uv
        self.c += c
        self.f += [tuple(i + b for i in y) for y in f]
        self.m += [m] * len(f)


def boru(ag, ps, rs, kenar, H, atla=1):
    if atla > 1 and len(ps) > 2:
        i = sorted(set(range(0, len(ps), atla)) | {len(ps) - 1})
        ps, rs = [ps[j] for j in i], [rs[j] for j in i]
    k, n, uv, c, f = [], [], [], [], []
    boy = 0.0
    a, b = dik(birim(ps[1] - ps[0]))
    tur = max(1, round(rs[0] * math.tau / 0.45))
    for i, p in enumerate(ps):
        d = birim(ps[min(i + 1, len(ps) - 1)] - ps[max(i - 1, 0)])
        a = birim(a - d * np.dot(a, d))
        b = np.cross(d, a)
        if i:
            boy += np.linalg.norm(p - ps[i - 1])
        for j in range(kenar + 1):
            t = j / kenar * math.tau
            y = a * math.cos(t) + b * math.sin(t)
            sis = 1.0 + (0.35 * max(0, 1 - p[2] / (H * 0.035)) if rs[0] > 0.05 else 0)  # kök boğazı
            k.append(tuple(p + y * rs[i] * sis))
            n.append(tuple(y))
            uv.append((j / kenar * tur, boy / 0.9))
            c.append((max(0.0, p[2] / H) ** 1.8, 0.5, 0.85, 1))
            if i and j < kenar:
                m = i * (kenar + 1) + j
                f.append((m - kenar - 1, m - kenar, m + 1, m))
    ag.ekle(k, n, uv, c, f, 0)


def kare_uv(ad, u, v):
    s, k = divmod(KARELER.index(ad), SIRA)
    pay = 0.004
    return (k + pay + u * (1 - 2 * pay)) / SIRA, (SIRA - 1 - s + pay * 0.5 + v * (1 - 2 * pay)) / SIRA


def kart_ekle(ag, sans, merkez, yari, H, p, d, boy, en, ad, bukuk):
    """Dal ucundaki yaprak kartı. Normali tacın dışına bakar ki ağaç tek tek kartlar gibi değil, bir kütle gibi ışık alsın."""
    dis = birim((p + d * boy * 0.5 - merkez) / yari)
    yan = np.cross(d, dis + np.array([sans.gauss(0, 0.45), sans.gauss(0, 0.45), sans.gauss(0, 0.45)]))
    yan = birim(yan) if np.linalg.norm(yan) > 1e-3 else dik(d)[0]
    yuz = np.cross(yan, d)
    if np.dot(yuz, dis) < 0:
        yuz = -yuz
    r = sans.random()
    k, n, uv, c = [], [], [], []
    basamak = (0, 0.5, 1) if bukuk else (0, 1)
    egri = sans.uniform(0.02, 0.16) * boy
    for v in basamak:
        o = p + d * boy * v - yuz * egri * v * v
        for u in (0, 1):
            q = o + yan * en * (u - 0.5)
            ic = min(1.0, np.linalg.norm((q - merkez) / yari))
            k.append(tuple(q))
            n.append(tuple(birim(birim((q - merkez) / yari) * 0.75 + yuz * 0.35 + np.array([0, 0, 0.25]))))
            uv.append(kare_uv(ad, u, v))
            c.append((max(0.0, q[2] / H) ** 1.8, r, 0.30 + 0.70 * ic ** 1.6 * (0.75 + 0.25 * max(0.0, min(1.0, q[2] / H))), 1))
    f = [(i * 2, i * 2 + 1, i * 2 + 3, i * 2 + 2) for i in range(len(basamak) - 1)]
    ag.ekle(k, n, uv, c, f, 1)


def giydirilmis(a, H, oranlar, kenarlar, tohum=5):
    """Ayrıntı basamakları: kartlar seyrelir ve büyür, ince dallar düşer."""
    uclar = np.array([p + d * b * 0.5 for p, d, b, _e, _k in a.kart])
    alt, ust = uclar.min(0), uclar.max(0)
    merkez, yari = (alt + ust) / 2, (ust - alt) / 2 + 0.05
    sira = list(range(len(a.kart)))
    random.Random(tohum).shuffle(sira)
    cikti = []
    for (oran, buyut), (basamak, kenar, atla) in zip(oranlar, kenarlar):
        ag, sans = Ag(), random.Random(tohum)
        for ps, rs, b in a.dal:
            if b <= basamak:
                boru(ag, ps, rs, max(3, kenar - b * 2), H, atla if b else max(1, atla - 1))
        if not ag.k:
            # Her basamakta kabuk da bulunsun: motor malzemeyi sırayla eşler, eksik yuva yaprağı kabukla boyatır
            boru(ag, a.dal[0][0], a.dal[0][1], 3, H, 4)
        kac = max(6, int(len(sira) * oran))
        # Uzak basamağın iri kartları tacın kıyısına konmaz, yoksa ağaçtan kopuk dururlar
        uygun = [i for i in sira if oran > 0.3 or np.linalg.norm((uclar[i] - merkez) / yari) < 0.95]
        secilen = set(uygun[:kac])
        for i, (p, d, boy, en, ad) in enumerate(a.kart):
            if i in secilen:
                if oran <= 0.3:
                    p = merkez + (p - merkez) * 0.86
                kart_ekle(ag, sans, merkez, yari, H, p, d, boy * buyut ** 0.65, en * buyut ** 1.35, ad, oran > 0.5 and boy > 0.5)
        cikti.append(ag)
    return cikti


ORAN = [(1.0, 1.0), (0.42, 1.42), (0.20, 1.95), (0.10, 2.5)]
# Söğüdün sürgünleri uzun: büyütülünce palmiyeye benziyor, o yüzden uzakta daha çok ve daha küçük kart kalır
ORAN_SOGUT = [(1.0, 1.0), (0.55, 1.25), (0.30, 1.5), (0.16, 1.85)]


def otsu(tohum, kareler, sayi, boy, en, yaricap, yatik=0.3, cizgi=0.0, H=None):
    """Kökü yerde duran kartlar: ot, kamış, sebze sırası. cizgi: sıranın boyu (metre, x boyunca)."""
    cikti = []
    for oran, buyut in ((1.0, 1.0), (0.4, 1.35)):
        ag, s = Ag(), random.Random(tohum)
        for i in range(max(2, int(sayi * oran))):
            a = s.uniform(0, math.tau)
            x = (i + 0.5) / max(2, int(sayi * oran)) * cizgi - cizgi / 2 if cizgi else 0.0
            p = np.array([x + math.cos(a) * yaricap * s.random(), math.sin(a) * yaricap * s.random(), -0.02])
            e = s.uniform(0, math.tau)
            d = birim(np.array([math.cos(e) * yatik, math.sin(e) * yatik, 1.0]))
            b, w, r = boy * s.uniform(0.75, 1.2), en * buyut, s.random()
            yan = birim(np.cross(d, np.array([math.cos(a), math.sin(a), 0.1])))
            k = [tuple(p + d * b * v + yan * w * (u - 0.5)) for v in (0, 1) for u in (0, 1)]
            ad = s.choice(kareler)
            ag.ekle(k, [tuple(birim(d * 0.9 + yan * (u - 0.5) * 0.6)) for _v in (0, 1) for u in (0, 1)],
                    [kare_uv(ad, u, v) for v in (0, 1) for u in (0, 1)], [(v * 0.6, r, 0.45 + 0.55 * v, 1) for v in (0, 1) for u in (0, 1)], [(0, 1, 3, 2)], 1)
        cikti.append(ag)
    return cikti


def marul(tohum):
    """Bir metrelik sırada üç göbek; yapraklar ortadan dışa açılır."""
    cikti = []
    for halka in ((7, 6, 4), (6, 4)):
        ag, s = Ag(), random.Random(tohum)
        for x in (-0.33, 0.0, 0.33):
            o, buyuk = np.array([x + s.uniform(-0.03, 0.03), s.uniform(-0.04, 0.04), 0.0]), s.uniform(0.8, 1.15)
            for h, n in enumerate(halka):
                for i in range(n):
                    a = (i + s.uniform(-0.2, 0.2) + h * 0.5) * math.tau / n
                    dis = np.array([math.cos(a), math.sin(a), 0])
                    yan = np.array([-math.sin(a), math.cos(a), 0])
                    b, w, dikl = buyuk * (0.21 - 0.03 * h), buyuk * 0.17, 0.35 + 0.55 * h
                    r = s.random()
                    k, nn, uv, c = [], [], [], []
                    for v in (0, 0.55, 1):
                        yuk = b * (math.sin(v * 1.5) * dikl + 0.12 * v)
                        q = o + dis * b * v * (1 - 0.45 * dikl * v) + np.array([0, 0, yuk])
                        for u in (-0.5, 0.5):
                            k.append(tuple(q + yan * w * u))
                            nn.append(tuple(birim(dis * 0.4 + np.array([0, 0, 1.0]) + yan * u * 0.5)))
                            uv.append(kare_uv("marul", u + 0.5, v))
                            c.append((0.0, r, 0.5 + 0.5 * v, 1))
                    ag.ekle(k, nn, uv, c, [(0, 1, 3, 2), (2, 3, 5, 4)], 1)
        cikti.append(ag)
    return cikti


def kaya(tohum, basik):
    """Karacadağ'ın ovaya saçtığı köşeli bazalt taşı: rastgele düzlemlerle yontulmuş küre."""
    cikti = []
    s = np.random.RandomState(tohum)
    yon = s.normal(size=(26, 3))
    yon /= np.linalg.norm(yon, axis=1)[:, None]
    uzak = s.uniform(0.66, 0.98, 26)
    for bolme in (3, 2, 1):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=bolme + 1, radius=1)
        n = bpy.context.object
        k = np.array([v.co[:] for v in n.data.vertices])
        f = [tuple(p.vertices) for p in n.data.polygons]
        bpy.data.objects.remove(n)
        k /= np.linalg.norm(k, axis=1)[:, None]
        r = np.min(np.where(k @ yon.T > 0.05, uzak / np.maximum(k @ yon.T, 0.05), 9), axis=1)
        k = k * np.minimum(r, 1.0)[:, None] * np.array([0.62, 0.5, basik])
        k += 0.012 * np.sin(k[:, [1, 2, 0]] * 17 + 1.3)
        k[:, 2] += basik * 0.45
        ag = Ag()
        for y in f:
            p = k[list(y)]
            nn = birim(np.cross(p[1] - p[0], p[2] - p[0]))
            e = [i for i in range(3) if i != int(np.argmax(np.abs(nn)))]
            # Yontuk yüzler sert, köşeler hafif yumuşak
            ag.ekle([tuple(q) for q in p], [tuple(birim(nn * 0.75 + birim(q - np.array([0, 0, basik * 0.45])) * 0.25)) for q in p],
                    [(q[e[0]] * 0.8, q[e[1]] * 0.8) for q in p], [(0, 0.5, 0.45 + 0.55 * min(1, max(0, q[2] / 0.35)), 1) for q in p], [(0, 1, 2)], 2)
        cikti.append(ag)
    return cikti


def yaz(ad, basamaklar):
    for no, ag in enumerate(basamaklar):
        sahne_temizle()
        me = bpy.data.meshes.new(ad)
        me.from_pydata([tuple(map(float, k)) for k in ag.k], [], ag.f)
        yuva = {}
        for m in sorted(set(ag.m)):
            yuva[m] = len(yuva)
            me.materials.append(bpy.data.materials.new(("Kabuk", "Yaprak", "Kaya")[m]))
        me.polygons.foreach_set("material_index", [yuva[m] for m in ag.m])
        me.polygons.foreach_set("use_smooth", [True] * len(ag.f))
        kose = np.empty(len(me.loops), np.int32)
        me.loops.foreach_get("vertex_index", kose)
        uv = me.uv_layers.new(name="UV")
        uv.data.foreach_set("uv", np.array(ag.uv, np.float32)[kose].ravel())
        renk = me.color_attributes.new("Renk", "BYTE_COLOR", "CORNER")
        renk.data.foreach_set("color", np.array(ag.c, np.float32)[kose].ravel())
        me.color_attributes.active_color = renk
        me.normals_split_custom_set_from_vertices([tuple(map(float, n)) for n in ag.n])
        n = bpy.data.objects.new(ad, me)
        bpy.context.scene.collection.objects.link(n)
        n.select_set(True)
        bpy.context.view_layer.objects.active = n
        bpy.ops.export_scene.gltf(filepath=os.path.join(CIKTI, f"{ad}_{no}.glb"), export_format="GLB", use_selection=True, export_animations=False,
                                  export_yup=True, export_vertex_color="ACTIVE", export_all_vertex_colors=False, export_tangents=False)
        k = np.array(ag.k)
        print("Bahce", ad, no, "ucgen", sum(len(f) - 2 for f in ag.f), "kutu", k.min(0).round(2), k.max(0).round(2))


def modeller():
    ince = [(3, 8, 1), (2, 6, 2), (1, 4, 3), (0, 3, 4)]
    agaclar = {
        "SM_Kavak1": (kavak(11), 15.0), "SM_Kavak2": (kavak(29, 13.0), 13.0),
        "SM_Sogut": (catalli(7, 8.5, 2.0, 0.30, 6, 0.8, ("sogut1", "sogut2"), 1.30, 4, 0.52, 0.10, 4, 1.0, 0.75), 8.5),
        "SM_Meyve1": (catalli(3, 4.6, 0.95, 0.13, 5, 0.75, ("cicek1", "cicek1", "cicek2", "cicek3"), 0.66, 5), 4.6),
        "SM_Meyve2": (catalli(17, 5.4, 1.25, 0.16, 4, 0.62, ("cicek1", "cicek2", "cicek2"), 0.68, 5, 0.52), 5.4),
        "SM_Dut": (catalli(23, 6.6, 1.9, 0.24, 6, 0.95, ("dut1", "dut2"), 0.72, 4, 0.5), 6.6),
        "SM_Mese": (catalli(31, 5.6, 1.4, 0.24, 5, 0.9, ("mese1", "mese1", "mese2"), 0.62, 4, 0.55), 5.6),
        "SM_Alic": (catalli(41, 3.4, 0.7, 0.11, 6, 0.95, ("alic1",), 0.50, 3, 0.55), 3.4),
    }
    for ad, (a, H) in agaclar.items():
        yaz(ad, giydirilmis(a, H, ORAN_SOGUT if ad == "SM_Sogut" else ORAN, ince if ad.startswith("SM_Kavak") else ince[:3] + [(1, 3, 7)]))
    for ad, a, H in (("SM_Cali", cali(5, 1.5, 0.9, 13, ("alic1",), 0.55, 6), 1.5), ("SM_Geven", cali(9, 0.5, 1.35, 16, ("mese1", "alic1", "ot"), 0.24, 5), 0.5)):
        yaz(ad, giydirilmis(a, H, [(1.0, 1.0), (0.35, 1.5), (0.12, 2.3)], [(1, 5, 2), (0, 3, 3), (0, 3, 4)]))
    yaz("SM_Kamis", otsu(3, ("kamis",), 9, 2.3, 1.5, 0.5, 0.12))
    yaz("SM_UzunOt", otsu(5, ("ot",), 8, 0.62, 0.75, 0.32, 0.3))
    yaz("SM_Marul", marul(2))
    yaz("SM_Sogan", otsu(8, ("sogan",), 8, 0.42, 0.34, 0.05, 0.12, 1.0))
    yaz("SM_Yesillik", otsu(4, ("alic1", "dut1"), 12, 0.24, 0.30, 0.12, 0.45, 1.0))
    yaz("SM_Kaya1", kaya(4, 0.42))
    yaz("SM_Kaya2", kaya(12, 0.6))


if __name__ == "__main__":
    os.makedirs(CIKTI, exist_ok=True)
    is_ = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["doku", "model"]
    if "doku" in is_:
        doku_ciz()
    if "model" in is_:
        modeller()
