"""
Anıtların yapı parçalarını kurar (#301): kubbe, kasnak, minare, şerefe, sütun, taç kapı, mihrap, minber, şadırvan;
havuz bileziği, mazgal dişi, çan; surun eğimli eteği ve ok deliği.
Çıktı Kaynaklar/Modeller/yapi/*.glb; ölçü ve eksen kuralları Araclar/yapi_parcalari.py'deki gibidir.

  pip install numpy
  python Araclar/yapi_anitlar.py

Yuvarlak parçaların yarıçapı 1'dir, SurCity ölçekler. Hiçbir parçada yazı yoktur: kitabe uydurulmaz (docs/HASSASIYET.md).
"""
import math
import os

import numpy as np

from yapi_parcalari import CIKTI, SILME, SIRA, Parca, cita, disari, kemer_egrisi, kemer_taslari, parmaklik, sove

TAM = 2 * math.pi


def tak(m, d, aci=0.0, yer=(0, 0, 0)):
    """d parçasını dikey eksende aci kadar döndürüp yer'e taşıyarak m'ye ekler. aci = 0 yüzü +z'ye, pi/2 +x'e bakar."""
    c, s = math.cos(aci), math.sin(aci)
    R = np.array([[c, 0, -s], [0, 1, 0], [s, 0, c]])
    for mal, a in d.agi.items():
        kay = 0
        for p, n, uv, g, ton in zip(a[0], a[1], a[2], a[3], a[6]):
            m.ton = ton[0]
            m.ekle(mal, p @ R + yer, n @ R, uv, g, a[4][kay])
            kay += 1
    return m


def bagil(d):
    """tak() her ek için kendi yüz numaralarını ister: birikmiş numaraları geri alır."""
    for a in d.agi.values():
        bas = 0
        for i, p in enumerate(a[0]):
            a[4][i] = a[4][i] - bas
            bas += len(p)
    return d


def cokgen(n, r, kaydir=0.5):
    """Dıştan içe yüzleri (orta açı, iç yarıçap, kenar boyu) olan n kenarlı gövde; r köşe yarıçapı."""
    return [(TAM * (i + kaydir) / n, r * math.cos(math.pi / n), 2 * r * math.sin(math.pi / n)) for i in range(n)]


def mukarnas(m, mal, yer, r0, y0, r1, y1, hucre, a0=0.0, a1=TAM, kaydir=0.0, disa=True):
    """Bir sıra mukarnas hücresi. yer(açı, yarıçap, y) noktayı verir; her hücre içeri çöken bir petektir."""
    adim = (a1 - a0) / hucre
    ic = yer((a0 + a1) / 2, 0, (y0 + y1) / 2)
    for i in range(hucre):
        b, c = a0 + (i + kaydir) * adim, a0 + (i + 1 + kaydir) * adim
        b, c = max(b, a0) if a1 - a0 < TAM - 1e-6 else b, min(c, a1) if a1 - a0 < TAM - 1e-6 else c
        if c - b < 1e-6:
            continue
        o = (b + c) / 2
        A, B, C, D = yer(b, r0, y0), yer(c, r0, y0), yer(c, r1, y1), yer(b, r1, y1)
        M = yer(o, r0 + (r1 - r0) * 0.12, y0 + (y1 - y0) * 0.78)
        T = yer(o, r1, y1)
        yon = np.array(yer(o, max(r0, r1), y0)) - ic
        yon = (yon if disa else -yon) * (1, 0, 1)
        yon = yon / max(np.linalg.norm(yon), 1e-9) + (0, -0.6, 0)
        kay = m.r.random(2)
        m.yuz(mal, [A, M, D], yon, (.85, .35, 1), None, kay)
        m.yuz(mal, [B, C, M], yon, (.85, 1, .35), None, kay)
        m.yuz(mal, [A, B, M], yon, (.8, .8, .35), None, kay)
        m.yuz(mal, [M, T, D], yon, (.35, .6, 1), None, kay)
        m.yuz(mal, [M, C, T], yon, (.35, 1, .6), None, kay)


def yuvarlak(a, r, y):
    return np.array([r * math.sin(a), y, r * math.cos(a)])


def kiris(m, mal, a, b, en, z0, z1, arka=False):
    """xy düzleminde a'dan b'ye düz çıta; yalnız görünen yüzleri."""
    a, b = np.asarray(a, float), np.asarray(b, float)
    d = (b - a) / max(np.linalg.norm(b - a), 1e-9)
    n = np.array([-d[1], d[0]]) * en / 2
    k = [a - n, b - n, b + n, a + n]
    kay = m.r.random(2)
    m.yuz(mal, [(*q, z1) for q in k], (0, 0, 1), 1, None, kay)
    if arka:
        m.yuz(mal, [(*q, z0) for q in k], (0, 0, -1), 1, None, kay)
    for s, (p, q) in ((-1, (k[0], k[1])), (1, (k[2], k[3]))):
        m.yuz(mal, [(*p, z0), (*q, z0), (*q, z1), (*p, z1)], (*(n * s), 0), (.5, .5, .95, .95), None, kay)


def yildiz(m, mal, o, r, en, z0, z1):
    """Sekiz köşeli yıldız: birbirine 45 derece dönük iki kare."""
    for t in range(2):
        k = [np.add(o, r * np.array([math.cos(q * TAM / 4 + t * TAM / 8), math.sin(q * TAM / 4 + t * TAM / 8)])) for q in range(4)]
        for p, q in zip(k, k[1:] + k[:1]):
            kiris(m, mal, p, q, en, z0, z1)


def icinde(q, en, duz):
    """Nokta sivri kemerli açıklığın içinde mi: duz üzenginin yüksekliği."""
    x, y = abs(q[0]), q[1]
    if x > en / 2 or y < 0:
        return False
    if y <= duz:
        return True
    e = kemer_egrisi(16, en)
    return y - duz <= np.interp(-x, e[:17, 0], e[:17, 1])


def petek(m, mal, en, duz, kenar, kal, z0, z1, arka=False):
    """Kemerli açıklığı dolduran altıgen kafes."""
    ust = duz + en * 0.625
    dx, dy = kenar * math.sqrt(3), kenar * 1.5
    gor = set()
    for j in range(-1, int(ust / dy) + 2):
        for i in range(-int(en / dx) - 1, int(en / dx) + 2):
            o = np.array([i * dx + (j % 2) * dx / 2, j * dy + kenar * 0.4])
            k = [o + kenar * np.array([math.sin(t * math.pi / 3), math.cos(t * math.pi / 3)]) for t in range(6)]
            for p, q in zip(k, k[1:] + k[:1]):
                ad = tuple(sorted((tuple(np.round(p, 3)), tuple(np.round(q, 3)))))
                if ad in gor or not (icinde(p, en, duz) or icinde(q, en, duz)):
                    continue
                gor.add(ad)
                # Çerçevenin dışına taşan uç, içeride kalana doğru kısalır
                for _ in range(6):
                    if icinde(p, en + 0.06, duz + 0.02) and icinde(q, en + 0.06, duz + 0.02):
                        break
                    p, q = (p, (p + q) / 2) if icinde(p, en, duz) else ((p + q) / 2, q)
                kiris(m, mal, p, q, kal, z0, z1, arka)


def kemerli_levha(m, mal, en, duz, z, golge=1.0, yon=1):
    """Kemerli açıklığı kapatan düz yüz."""
    e = kemer_egrisi(8, en) + (0, duz)
    k = [(-en / 2, 0)] + [tuple(q) for q in e] + [(en / 2, 0)]
    m.yuz(mal, [(x, y, z) for x, y in k], (0, 0, yon), golge)


# ---------------------------------------------------------------- kubbe ve minare
def kubbe():
    """Kurşun kaplı kubbe, yarıçap 1. Levhaların dikişleri tepeye toplanan kabarık çizgilerdir."""
    m = Parca("DomeShell", 101)
    dilim, sira = 24, 7
    acilar = []
    for i in range(dilim):
        a = TAM * i / dilim
        acilar += [(a - 0.02, 0, .45), (a, 1, 1), (a + 0.02, 0, .45), (a + math.pi / dilim, 0, 1)]
    acilar.append((acilar[0][0] + TAM, 0, .45))
    P, N, U, G = [], [], [], []
    for j in range(sira + 1):
        f = math.pi / 2 * min(j / sira, 0.985)
        for a, kabar, koyu in acilar:
            r = 1 + 0.018 * kabar * math.cos(f) ** 0.3
            yon = np.array([math.sin(a) * math.cos(f), math.sin(f), math.cos(a) * math.cos(f)])
            P.append(yon * r), N.append(yon), U.append((a * 2, -f * 2)), G.append(koyu * (.75 + .25 * min(1, j / 2)))
    n = len(acilar)
    F = [t for j in range(sira) for i in range(n - 1) for t in ((j * n + i, j * n + i + 1, (j + 1) * n + i + 1), (j * n + i, (j + 1) * n + i + 1, (j + 1) * n + i))]
    m.ekle("Kursun", P, N, U, G, F)
    # Etekte taşkın kurşun silme
    m.torna("Kursun", [(0.98, -0.03), (1.045, -0.03), (1.05, 0.0), (1.02, 0.03), (0.99, 0.04)], n=48, golge=[.4, .7, 1, 1, .8])
    return m


def kasnak():
    """Kubbenin oturduğu on altıgen kasnak, yarıçap ve yükseklik 1: her yüzde kemerli pencere, köşelerde ince payanda."""
    m = Parca("DomeDrum", 103)
    for i, (a, ic, kenar) in enumerate(cokgen(16, 1.0)):
        y = Parca("yuz", 200 + i)
        x = kenar / 2
        for j in range(4):
            y.yuz(("Bazalt", "Tas")[j % 2], [(-x, j / 4, 0), (x, j / 4, 0), (x, (j + 1) / 4, 0), (-x, (j + 1) / 4, 0)], (0, 0, 1), (.7 + .1 * j,) * 4, None, y.r.random(2))
        en, duz = 0.17, 0.42
        p = Parca("pencere", 300 + i)
        kemerli_levha(p, "Cam", en, duz, 0.004, .5)
        e = kemer_egrisi(6, en) + (0, duz)
        kemer_taslari(p, e, 0.04, 0, 0.022, ("Tas", "Bazalt"), 7, pah=0.003, aralik=0.001, oynat=0)
        for s in (-1, 1):
            p.dik("Tas", s * en / 2, 0, s * (en / 2 + 0.035), duz, 0, 0.02, pah=0.003)
        p.dik("Tas", -en / 2 - 0.05, -0.03, en / 2 + 0.05, 0, 0, 0.03, pah=0.004)
        petek(p, "Tas", en, duz, 0.045, 0.010, 0.004, 0.013)
        tak(y, bagil(p), 0, (0, 0.22, 0))
        y.blok("Bazalt", (x - 0.028, 0, -0.03), (x + 0.028, 0.93, 0.035), 0.006, alt=False)
        tak(m, bagil(y), a, yuvarlak(a, ic, 0))
    k = [(0.985, 0.90), (1.03, 0.905), (1.04, 0.93), (1.075, 0.95), (1.08, 0.985), (1.065, 1.0), (0.9, 1.005)]
    m.torna("Tas", k, n=16, golge=[.5, .6, .8, .9, 1, 1, 1], yumusak=20)
    return m


def alem():
    """Bakır alem, 1 m: üst üste boğumlar ve hilal."""
    m = Parca("Finial", 105)
    m.torna("Bakir", [(0.0, 0.0), (0.09, 0.0), (0.05, 0.06), (0.028, 0.12), (0.10, 0.20), (0.115, 0.26), (0.09, 0.32), (0.025, 0.39), (0.06, 0.45), (0.07, 0.49), (0.055, 0.53),
                      (0.018, 0.59), (0.035, 0.63), (0.035, 0.66), (0.012, 0.70), (0.012, 0.76)], n=12)
    dis, ic = [], []
    for t in np.linspace(-2.45, 2.45, 15):
        dis.append((0.115 * math.sin(t), 0.87 - 0.115 * math.cos(t)))
        ic.append((0.088 * math.sin(t), 0.893 - 0.088 * math.cos(t)))
    for z in (-1, 1):
        for i in range(14):
            m.yuz("Bakir", [(*dis[i], z * .01), (*dis[i + 1], z * .01), (*ic[i + 1], z * .01), (*ic[i], z * .01)], (0, 0, z))
    for e, s in ((dis, 1), (ic, -1)):
        for p, q in zip(e, e[1:]):
            yon = (np.add(p, q) / 2 - (0, 0.88)) * s
            m.yuz("Bakir", [(*p, -.01), (*q, -.01), (*q, .01), (*p, .01)], (*yon, 0))
    return m


def minare_pabucu():
    """Kare kaideden çokgen gövdeye geçiş: yarıçap 1 gövde için 2,6 x 2,6 tabandan 1,2 m yükselir."""
    m = Parca("MinaretFoot", 107)
    h = 1.2
    kose = [(1.3, 1.3), (1.3, -1.3), (-1.3, -1.3), (-1.3, 1.3)]
    ust = [yuvarlak(TAM * (i + 0.5) / 16, 1.06, h) for i in range(16)]
    al = [np.array([x, 0, z]) for x, z in kose]
    # Köşe i, açısı pi/4 + i pi/2 olan yöndedir: her köşeye dört üst kenar, aralara birer büyük üçgen düşer
    for i in range(16):
        a, b = ust[i - 1], ust[i]
        orta = TAM * i / 16
        k = al[int(round((orta - math.pi / 4) / (math.pi / 2))) % 4]
        if i % 4 == 0:
            k2 = al[int(round((orta + 0.01 - math.pi / 4) / (math.pi / 2))) % 4]
            k1 = al[int(round((orta - 0.01 - math.pi / 4) / (math.pi / 2))) % 4]
            m.yuz("Bazalt", [k1, k2, b, a], yuvarlak(orta, 1, 0.3), (.8, .8, 1, 1), None, m.r.random(2))
        else:
            m.yuz(("Bazalt", "Tas")[i % 2], [k, b, a], yuvarlak(orta, 1, 0.3), (.8, 1, 1), None, m.r.random(2))
    m.torna("Tas", [(1.05, h - 0.02), (1.12, h), (1.16, h + 0.06), (1.12, h + 0.13), (1.03, h + 0.16)], n=16, golge=[.5, .8, 1, 1, .9])
    return m


def minare_govdesi():
    """Sekiz sıra taş, yarıçap 1, on altı kenarlı; bir sıra siyah bir sıra beyaz. Üst üste dizilir."""
    m = Parca("MinaretShaft", 109)
    kos = [TAM * (i + 0.5) / 16 for i in range(17)]
    for j in range(8):
        y0, y1 = j * SIRA, (j + 1) * SIRA
        for i in range(16):
            a, b = kos[i], kos[i + 1]
            kay = m.r.random(2)
            m.yuz(("Bazalt", "Tas")[j % 2], [yuvarlak(a, 1, y0 + .012), yuvarlak(b, 1, y0 + .012), yuvarlak(b, 1, y1), yuvarlak(a, 1, y1)], yuvarlak((a + b) / 2, 1, 0), 1, None, kay)
            # Derz: sıranın altında dar, koyu bir basamak
            m.yuz("Bazalt", [yuvarlak(a, .988, y0), yuvarlak(b, .988, y0), yuvarlak(b, 1, y0 + .012), yuvarlak(a, 1, y0 + .012)], yuvarlak((a + b) / 2, 1, -.5), .3, None, kay)
    return m


def serefe():
    """Mukarnas üstünde şerefe, gövde yarıçapı 1: üç sıra petek, döşeme, delikli taş korkuluk."""
    m = Parca("MinaretBalcony", 111)
    for i, (r0, r1, y0, y1) in enumerate(((1.0, 1.14, 0.0, 0.26), (1.14, 1.30, 0.29, 0.55), (1.30, 1.46, 0.58, 0.84))):
        mukarnas(m, ("Tas", "Bazalt", "Tas")[i], yuvarlak, r0, y0, r1, y1, 16, kaydir=0.5 * (i % 2))
        m.torna("Tas", [(r1, y1), (r1 + 0.012, y1), (r1 + 0.012, y1 + 0.03), (r1 - 0.02, y1 + 0.03)], n=32, golge=[.6, .9, 1, .8])
    m.torna("Tas", [(1.44, 0.87), (1.56, 0.88), (1.58, 0.92), (1.58, 0.97), (1.55, 1.0), (0.9, 1.0)], n=16, golge=[.5, .8, 1, 1, 1, .8], yumusak=20)
    for i, (a, ic, kenar) in enumerate(cokgen(16, 1.52)):
        y = Parca("korkuluk", 400 + i)
        x = kenar / 2
        y.blok("Tas", (-x, 0.62, -0.05), (x, 0.72, 0.03), 0.012)
        y.blok("Tas", (-x, 0, -0.045), (x, 0.08, 0.025), 0.008, alt=False)
        y.blok("Tas", (x - 0.045, 0.0, -0.06), (x + 0.045, 0.76, 0.045), 0.012, alt=False)
        for p, q in (((-x, .08), (0, .35)), ((0, .35), (x, .08)), ((-x, .62), (0, .35)), ((0, .35), (x, .62)), ((-x / 2, .08), (-x / 2, .62)), ((x / 2, .08), (x / 2, .62))):
            kiris(y, "Tas", p, q, 0.04, -0.03, 0.01, arka=True)
        tak(m, bagil(y), a, yuvarlak(a, ic, 1.0))
    return m


def kulah():
    """Minarenin kurşun külahı, yarıçap 1, 4,2 m; saçağı taşkın, dikişleri kabarık."""
    m = Parca("MinaretCap", 113)
    m.torna("Tas", [(0.99, -0.18), (1.04, -0.14), (1.10, -0.04), (1.12, 0.0)], n=16, golge=[.5, .6, .7, .6])
    m.torna("Kursun", [(1.10, -0.01), (1.16, 0.0), (1.15, 0.05), (1.02, 0.28), (0.80, 1.0), (0.42, 2.5), (0.05, 4.12), (0.0, 4.15)], n=16, golge=[.5, .9, 1, 1, 1, 1, 1, 1], yumusak=25)
    for i in range(16):
        a = TAM * i / 16
        for (r0, y0), (r1, y1) in (((1.15, .05), (1.02, .28)), ((1.02, .28), (.42, 2.5)), ((.42, 2.5), (.05, 4.12))):
            m.cubuk("Kursun", yuvarlak(a, r0, y0), yuvarlak(a, r1, y1), 0.018, 4)
    return m


# ---------------------------------------------------------------- sütun
def sutun_kaidesi():
    """Sütun kaidesi, gövde yarıçapı 1: kare tabla, iki boğum."""
    m = Parca("ColumnBase", 115)
    m.blok("Tas", (-1.5, 0, -1.5), (1.5, 0.45, 1.5), 0.06, alt=False)
    m.torna("Tas", [(1.42, 0.45), (1.48, 0.55), (1.42, 0.68), (1.22, 0.74), (1.16, 0.82), (1.26, 0.90), (1.20, 1.0), (1.02, 1.05)], n=16, golge=[.5, .9, 1, .7, .6, .9, 1, .9])
    return m


def _tabla(m, r, y0, y1, pah=0.05):
    m.blok("Tas", (-r, y0, -r), (r, y1, r), pah)


def mukarnas_baslik():
    """Mukarnaslı sütun başlığı, gövde yarıçapı 1: yuvarlaktan kareye üç sıra petekle açılır."""
    m = Parca("ColumnCapital", 117)
    m.torna("Tas", [(1.0, 0.0), (1.12, 0.05), (1.14, 0.12), (1.04, 0.19)], n=16, golge=[.7, 1, 1, .7])
    def kareye(t):
        def yer(a, r, y):
            k = r / max(abs(math.sin(a)), abs(math.cos(a)))
            q = r + (k - r) * t(y) * 0.92
            return np.array([q * math.sin(a), y, q * math.cos(a)])
        return yer
    yer = kareye(lambda y: min(1, max(0, (y - 0.19) / 1.0)))
    for i, (r0, r1, y0, y1) in enumerate(((1.02, 1.14, 0.19, 0.52), (1.14, 1.30, 0.52, 0.86), (1.30, 1.44, 0.86, 1.19))):
        mukarnas(m, "Tas", yer, r0, y0, r1, y1, 16, kaydir=0.5 * (i % 2))
    _tabla(m, 1.52, 1.19, 1.5)
    return m


def yaprakli_baslik():
    """Korint düzeninde başlık, gövde yarıçapı 1: iki sıra kenger yaprağı, köşelerde kıvrımlar, üstte tabla."""
    m = Parca("ColumnLeafCapital", 119)
    m.torna("Tas", [(1.0, 0.0), (1.13, 0.05), (1.13, 0.13), (1.0, 0.18), (1.0, 1.2), (1.18, 1.72), (1.2, 1.9)], n=16, golge=[.7, 1, 1, .5, .5, .6, .6])
    for kat, (y0, boy, uc, n, kay) in enumerate(((0.16, 0.85, 0.42, 8, 0.0), (0.45, 1.1, 0.5, 8, 0.5))):
        for i in range(n):
            a = TAM * (i + kay) / n
            y = Parca("yaprak", 500 + kat * 20 + i)
            # Yaprağın orta çizgisi: gövdeye yapışık yükselir, ucu dışarı kıvrılır
            c = [(0.05, 0.0), (0.09, 0.35), (0.14, 0.7), (0.24, 0.93), (uc * 0.9, 1.0), (uc, 0.88)]
            en = [0.34, 0.37, 0.38, 0.33, 0.25, 0.14]
            for (p, q, e0, e1) in zip(c, c[1:], en, en[1:]):
                A = [np.array([s * e, y0 + k[1] * boy, 1.0 + k[0] - 0.07 * abs(s)]) for s, e, k in ((-1, e0, p), (0, e0, p), (1, e0, p), (1, e1, q), (0, e1, q), (-1, e1, q))]
                y.yuz("Tas", [A[0], A[1], A[4], A[5]], (-.4, .1 if p[1] < q[1] and p[0] < .2 else 3, 1), (.55, 1, 1, .7))
                y.yuz("Tas", [A[1], A[2], A[3], A[4]], (.4, .1 if p[1] < q[1] and p[0] < .2 else 3, 1), (1, .55, .7, 1))
                # Dışbükey yüz uçta yukarı bakar; kıvrılan ucun altı ayrı yüzdür
                if q[0] > 0.2:
                    y.yuz("Tas", [A[0], A[2], A[3], A[5]], (0, -1, -.3), .45)
            # Yaprağın iki yanı gövdeye kapanır
            for s in (-1, 1):
                for (p, q, e0, e1) in zip(c[:3], c[1:4], en, en[1:]):
                    y.yuz("Tas", [(s * e0, y0 + p[1] * boy, .93 + p[0]), (s * e1, y0 + q[1] * boy, .93 + q[0]), (s * e1, y0 + q[1] * boy, .85), (s * e0, y0 + p[1] * boy, .85)], (s, 0, 0), .5)
            tak(m, bagil(y), a)
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2
        y = Parca("kivrim", 540 + i)
        o = np.array([0, 1.62, 1.62])
        sar = [o + np.array([0, math.cos(t), math.sin(t)]) * (0.25 - 0.028 * t) for t in np.linspace(-1.2, 6.2, 14)]
        for p, q in zip(sar, sar[1:]):
            for s in (-1, 1):
                y.yuz("Tas", [(s * .1, *p[1:]), (s * .1, *q[1:]), (s * .1, *(o + (q - o) * .55)[1:]), (s * .1, *(o + (p - o) * .55)[1:])], (s, 0, 0), .8)
            y.yuz("Tas", [(-.1, *p[1:]), (.1, *p[1:]), (.1, *q[1:]), (-.1, *q[1:])], (p + q) / 2 - o, 1)
        y.yuz("Tas", [(-.1, 1.1, 1.05), (.1, 1.1, 1.05), (.1, 1.56, 1.42), (-.1, 1.56, 1.42)], (0, -.5, 1), .8)
        tak(m, bagil(y), a)
    _tabla(m, 1.5, 1.88, 2.15)
    return m


# ---------------------------------------------------------------- pencere, korkuluk, taç kapı
def cami_penceresi():
    """Alt sıra pencere: taş söveli, lokmalı parmaklıklı; düz lentonun üstünde iki renkli sivri hafifletme kemeri. Açıklık 1,2 x 2,0."""
    m = Parca("MosqueWindow", 121)
    x, h = 0.6, 2.0
    m.yuz("Cam", [(-x, 0, .01), (x, 0, .01), (x, h, .01), (-x, h, .01)], (0, 0, 1), .5)
    for s in (-1, 1):
        for a, b in ((0, h / 2), (h / 2, h)):
            m.dik("Ahsap", min(0, s * x), a, max(0, s * x), a + .07, .01, .05, pah=.006)
            m.dik("Ahsap", min(0, s * x), b - .07, max(0, s * x), b, .01, .05, pah=.006)
        for c in (s * .035, s * (x - .035)):
            m.dik("Ahsap", c - .035, 0, c + .035, h, .01, .055, pah=.006, damar=(0, 1, 0))
    sove(m, x, 0, h, .20, .14, 7, ("Tas", "Bazalt"))
    m.dik("Tas", -x - .30, h + .004, x + .30, h + .30, 0, .15, pah=.014)
    m.blok("Tas", (-x - .32, -.15, 0), (x + .32, 0, .20), .018)
    e = kemer_egrisi(12, 1.5) * (1, .78) + (0, h + .32)
    k = [(-.75, h + .30)] + [tuple(q) for q in e] + [(.75, h + .30)]
    m.yuz("Bazalt", [(*q, .03) for q in k], (0, 0, 1), .7)
    kemer_taslari(m, e, .22, 0, .12, ("Bazalt", "Tas"), 11, kilit=True)
    yildiz(m, "Tas", (0, h + .66), .22, .032, .03, .055)
    parmaklik(m, -x, .02, x, h, .085, ara=.2, r=.012)
    return m


def tepe_penceresi():
    """Üst sıra pencere: sivri kemerli, alçı petekli. Açıklık 1,1 x 2,0."""
    m = Parca("MosqueWindowHigh", 123)
    en, duz = 1.1, 1.3
    kemerli_levha(m, "Cam", en, duz, .012, .5)
    petek(m, "Tas", en, duz, .115, .032, .012, .06)
    sove(m, en / 2, 0, duz, .17, .11, 5, ("Tas", "Bazalt"))
    kemer_taslari(m, kemer_egrisi(14, en) + (0, duz), .22, 0, .115, ("Bazalt", "Tas"), 11, kilit=True)
    m.blok("Tas", (-en / 2 - .26, -.13, 0), (en / 2 + .26, 0, .16), .016)
    return m


def kafes_pencere():
    """Duvarı delen pencerenin dış yüzü: alçı petek iki yandan görünür, camı yoktur. Açıklık 1,1 x 2,0; duvar -z yanında."""
    m = Parca("WindowScreen", 129)
    en, duz = 1.1, 1.3
    petek(m, "Tas", en, duz, .115, .032, -.10, -.03, arka=True)
    sove(m, en / 2, 0, duz, .17, .11, 5, ("Tas", "Bazalt"))
    kemer_taslari(m, kemer_egrisi(14, en) + (0, duz), .22, 0, .115, ("Bazalt", "Tas"), 11, kilit=True)
    m.blok("Tas", (-en / 2 - .26, -.13, 0), (en / 2 + .26, 0, .16), .016)
    return m


def mazgal_pencere():
    """Minare gövdesindeki dar ışık deliği: 0,22 x 0,9, kemerli söve."""
    m = Parca("WindowSlit", 125)
    en, duz = .22, .76
    kemerli_levha(m, "Cam", en, duz, .006, .2)
    sove(m, en / 2, 0, duz, .13, .06, 3, ("Tas",))
    kemer_taslari(m, kemer_egrisi(6, en) + (0, duz), .14, 0, .065, ("Tas",), 5)
    m.blok("Tas", (-en / 2 - .17, -.09, 0), (en / 2 + .17, 0, .09), .01)
    return m


def tas_korkuluk():
    """Delikli taş korkuluk, 1 m; x boyunca yan yana dizilir. z ortada, yükseklik 0,95."""
    m = Parca("StoneRail", 127)
    m.blok("Tas", (-.5, .82, -.09), (.5, .95, .09), .02)
    m.blok("Tas", (-.5, 0, -.08), (.5, .12, .08), .014, alt=False)
    m.blok("Tas", (-.5, .1, -.08), (-.4, .84, .08), .012, alt=False)
    o, r = np.array([.05, .47]), .29
    k = [o + r * np.array([math.cos(t * TAM / 8 + TAM / 16), math.sin(t * TAM / 8 + TAM / 16)]) for t in range(8)]
    for i in range(8):
        kiris(m, "Tas", k[i], k[(i + 1) % 8], .05, -.04, .04, arka=True)
        kiris(m, "Tas", k[i], k[(i + 3) % 8], .035, -.03, .03, arka=True)
    for q, d in ((k[0], (.5, .59)), (k[7], (.5, .35)), (k[3], (-.4, .59)), (k[4], (-.4, .35)), (k[1], (.16, .82)), (k[2], (-.06, .82)), (k[5], (-.06, .12)), (k[6], (.16, .12))):
        kiris(m, "Tas", q, d, .04, -.035, .035, arka=True)
    return m


def _nis(m, mal, en, duz, derin, z, hucre, sira, y0=0.0, altlik=None):
    """Yarım yuvarlak niş ve mukarnaslı kavsarası: ağzı z'de, en genişlik, derinlik derin. Kavsara sivri kemere uyar."""
    yari = en / 2
    def yer(a, r, y):
        return np.array([r * yari * math.sin(a), y, z - derin * r * math.cos(a)])
    aci = np.linspace(-math.pi / 2, math.pi / 2, 7)
    for a, b in zip(aci, aci[1:]):
        o = (a + b) / 2
        g = .55 + .35 * abs(math.sin(o))
        m.yuz(altlik or mal, [yer(a, 1, y0), yer(b, 1, y0), yer(b, 1, duz), yer(a, 1, duz)], (-math.sin(o), 0, math.cos(o)), (g * .8, g * .8, g, g), None, m.r.random(2))
    e = kemer_egrisi(16, 1.0)[:17]
    ust = en * .625
    for i in range(sira):
        t0, t1 = i / sira, (i + 1) / sira
        r0, r1 = (2 * abs(np.interp(t * .625, e[:, 1], e[:, 0])) for t in (t0, t1))
        mukarnas(m, mal, yer, r0, duz + ust * t0, max(r1, .02), duz + ust * t1, max(3, hucre - i), -math.pi / 2, math.pi / 2, .5 * (i % 2), disa=False)


def tac_kapi():
    """Caminin taç kapısı: 4,4 x 6,0 m iki renkli taş çerçeve, mukarnaslı niş, çift kanatlı ahşap kapı. Duvardan 0,7 m taşar."""
    m = Parca("Portal", 129)
    D, ic, duz = .7, 1.35, 3.9
    tas = 15
    for s in (-1, 1):
        for i in range(tas):
            a, b = 5.55 * i / tas + .003, 5.55 * (i + 1) / tas - .003
            m.blok(("Bazalt", "Tas")[i % 2], (s * ic, a, 0), (s * 2.1, b, D), .012, alt=False)
        m.torna("Tas", [(.11, 0), (.11, .12), (.075, .18), (.075, 3.55), (.11, 3.62), (.14, 3.8), (.14, 3.9)], orta=(s * (ic - .02), 0, D), n=10)
    # Nişin üstünde kalan köşelikler ve kemer taşları
    e = kemer_egrisi(16, 2 * ic) + (0, duz)
    for s in (-1, 1):
        k = [q for q in e if q[0] * s >= -1e-9]
        k = sorted(k, key=lambda q: -abs(q[0]))
        for p, q in zip(k, k[1:]):
            m.yuz("Bazalt", [(p[0], p[1], D - .02), (q[0], q[1], D - .02), (q[0], 5.75, D - .02), (p[0], 5.75, D - .02)], (0, 0, 1), .9)
    kemer_taslari(m, e, .26, D - .02, D + .05, ("Tas", "Bazalt"), 15, kilit=True)
    m.blok("Tas", (-2.1, 5.55, 0), (2.1, 5.75, D), .015)
    k = [(0, 5.75)] + [(D - .02 + z, 5.75 + y) for z, y in SILME] + [(0, 6.05)]
    m.cekme("Tas", k[1:-1], -2.2, 2.2)
    m.yuz("Tas", [(-2.2, 6.01, 0), (2.2, 6.01, 0), (2.2, 6.01, D), (-2.2, 6.01, D)], (0, 1, 0))
    for s in (-1, 1):
        m.yuz("Bazalt", [(s * 2.1, 0, 0), (s * 2.1, 5.75, 0), (s * 2.1, 5.75, D - .02), (s * 2.1, 0, D - .02)], (s, 0, 0), .9)
    _nis(m, "Tas", 2 * ic, duz, D - .06, D - .02, 9, 6, altlik="Bazalt")
    # Kapı: nişin dibinde, üstü basık kemerli
    g = Parca("kanat", 131)
    w, h = .95, 2.75
    g.blok("Tas", (-w - .22, 0, 0), (-w, h + .02, .2), .015, alt=False)
    g.blok("Tas", (w, 0, 0), (w + .22, h + .02, .2), .015, alt=False)
    for i in range(7):
        a, b = -w - .22 + (2 * w + .44) * i / 7 + .003, -w - .22 + (2 * w + .44) * (i + 1) / 7 - .003
        g.blok(("Tas", "Bazalt")[i % 2], (a, h + .02, 0), (b, h + .42, .21), .012)
    for s in (-1, 1):
        x0, x1 = sorted((s * .01, s * (w - .01)))
        g.dik("Ahsap", x0, .02, x1, h, 0, .07, pah=.01, damar=(0, 1, 0))
        for j in range(4):
            y0 = .14 + j * .65
            o = np.array([(x0 + x1) / 2, y0 + .28])
            for p, q in (((x0 + .07, y0), (x1 - .07, y0)), ((x1 - .07, y0), (x1 - .07, y0 + .56)), ((x1 - .07, y0 + .56), (x0 + .07, y0 + .56)), ((x0 + .07, y0 + .56), (x0 + .07, y0))):
                kiris(g, "Acik", p, q, .05, .07, .095)
            yildiz(g, "Acik", o, .21, .03, .07, .09)
        g.torna("Demir", [(.05, 0), (.05, .01), (.02, .03), (0, .035)], orta=(s * .1, 1.35, .08), n=8)
        g.cubuk("Demir", (s * .1 - .05, 1.28, .11), (s * .1 + .05, 1.28, .11), .012)
        g.cubuk("Demir", (s * .1 - .05, 1.28, .11), (s * .1 - .03, 1.36, .1), .01)
        g.cubuk("Demir", (s * .1 + .05, 1.28, .11), (s * .1 + .03, 1.36, .1), .01)
    tak(m, bagil(g), 0, (0, .12, .05))
    m.blok("Bazalt", (-ic, 0, 0), (ic, .12, D + .25), .015, alt=False)
    return m


# ---------------------------------------------------------------- caminin içi ve avlusu
def mihrap():
    """Taş mihrap, 3,6 x 5,6 m: iç içe silmeli çerçeve, mukarnaslı niş, iki yanda ince sütunçe. Yazısızdır."""
    m = Parca("Mihrab", 133)
    D, ic, duz, H = .55, .85, 2.9, 5.2
    for s in (-1, 1):
        for a, b, z in ((ic, 1.15, D), (1.15, 1.5, D + .06), (1.5, 1.72, D + .12)):
            m.blok("Tas", (s * a, 0, 0), (s * b, H, z), .018, alt=False)
        m.torna("Tas", [(.1, 0), (.1, .14), (.065, .2), (.065, 2.62), (.1, 2.68), (.125, 2.82), (.125, 2.9)], orta=(s * (ic - .03), 0, D), n=10)
        for i in range(9):
            o = np.array([s * 1.325, .35 + i * .55])
            yildiz(m, "Tas", o, .12, .022, D + .06, D + .08)
    e = kemer_egrisi(16, 2 * ic) + (0, duz)
    for s in (-1, 1):
        k = sorted((q for q in e if q[0] * s >= -1e-9), key=lambda q: -abs(q[0]))
        for p, q in zip(k, k[1:]):
            m.yuz("Tas", [(p[0], p[1], D), (q[0], q[1], D), (q[0], H, D), (p[0], H, D)], (0, 0, 1), .9)
    kemer_taslari(m, e, .2, D, D + .05, ("Tas", "Bazalt"), 13, kilit=True)
    m.blok("Tas", (-1.72, H - .5, 0), (1.72, H, D + .12), .018)
    m.cekme("Tas", [(D + .1 + z, H + y) for z, y in SILME], -1.85, 1.85)
    m.yuz("Tas", [(-1.85, H + .26, 0), (1.85, H + .26, 0), (1.85, H + .26, D + .2), (-1.85, H + .26, D + .2)], (0, 1, 0))
    for s in (-1, 1):
        m.yuz("Tas", [(s * 1.72, H, 0), (s * 1.72, H + .26, 0), (s * 1.72, H + .26, D + .1), (s * 1.72, H, D + .1)], (s, 0, 0))
    _nis(m, "Tas", 2 * ic, duz, D - .05, D, 7, 6)
    return m


def minber():
    """Ahşap minber, 1,2 m en: yedi basamak, geometrik yan aynalar, külahlı köşk. Arkası z = 0'da duvara dayanır."""
    m = Parca("Minbar", 135)
    yk, bas, n, x = .4, .5, 7, .55
    taban, kap = .25 + 1.0, 2.8
    for i in range(n):
        y = yk * (n - i)
        z0 = taban + bas * i
        m.blok("Ahsap", (-x, y - .05, z0 - .02), (x, y, z0 + bas + .03), .008, damar=(1, 0, 0))
        m.yuz("Ahsap", [(-x, y - yk, z0 + bas), (x, y - yk, z0 + bas), (x, y - .05, z0 + bas), (-x, y - .05, z0 + bas)], (0, 0, 1), .7)
    m.blok("Ahsap", (-x, kap - .06, 0), (x, kap, taban + .02), .008)
    son = taban + bas * n
    for s in (-1, 1):
        # Yan ayna: duvardan basamakların ucuna inen üçgen, üstünde korkuluk
        X = s * (x + .03)
        m.yuz("Ahsap", [(X, 0, 0), (X, 0, son), (X, yk, son), (X, kap, taban), (X, kap, 0)], (s, 0, 0), (.7, .7, 1, 1, 1), (0, 0, 1))
        def yan(p, q, en, t0, t1, mal="Acik"):
            """Yan yüzde (z, y) düzleminde çıta."""
            g = Parca("c", 1)
            kiris(g, mal, p, q, en, t0, t1, arka=True)
            for a in g.agi.values():
                for d in (0, 1):
                    a[d] = [np.stack([s * v[:, 2], v[:, 1], v[:, 0] * 1.0], 1) for v in a[d]]
                if s > 0:
                    a[4] = [f[:, ::-1] for f in a[4]]
            tak(m, bagil(g), 0, (s * (x + .03), 0, 0))
        egim = (kap - yk) / (taban - son)
        ust = lambda z: kap if z < taban else kap + (z - taban) * egim
        for p, q in (((0, .08), (son, .08)), ((son - .05, 0), (son - .05, ust(son) + .9)), ((taban, kap), (son, yk)), ((0, kap), (taban, kap)), ((.05, 0), (.05, kap)), ((taban, 0), (taban, kap + 2.3))):
            yan(p, q, .1, 0, .035, "Ahsap")
        yan((taban, kap + .85), (son, yk + .85), .09, -.03, .035, "Ahsap")
        for i in range(1, n * 2):
            z = taban + bas * i / 2
            yan((z, ust(z)), (z, ust(z) + .85), .035, -.015, .02)
        # Aynada yıldız ağı
        kenar = .42
        for iz in range(12):
            for iy in range(7):
                o = np.array([.3 + iz * kenar, .36 + iy * kenar])
                if o[1] + kenar / 2 > ust(o[0] + kenar / 2) - .02:
                    continue
                for t in range(2):
                    k = [o + .2 * np.array([math.cos(q * TAM / 4 + t * TAM / 8), math.sin(q * TAM / 4 + t * TAM / 8)]) for q in range(4)]
                    for p, q in zip(k, k[1:] + k[:1]):
                        yan(p, q, .022, 0, .018)
    # Köşk: dört direk, sivri kemerler, sekizgen külah
    for sx in (-1, 1):
        for z in (.05, taban):
            m.blok("Ahsap", (sx * x - .06, kap, z - .05), (sx * x + .06, kap + 2.2, z + .07), .012, damar=(0, 1, 0), alt=False)
        m.blok("Ahsap", (sx * x - .05, kap + .75, .05), (sx * x + .05, kap + .83, taban), .01)
    for z0, z1 in ((0, .1), (taban - .04, taban + .1)):
        e = kemer_egrisi(8, 2 * x - .1) * (1, .8)
        for p, q in zip(e, e[1:]):
            m.yuz("Acik", [(p[0], kap + 1.65 + p[1], z1), (q[0], kap + 1.65 + q[1], z1), (q[0], kap + 2.2, z1), (p[0], kap + 2.2, z1)], (0, 0, 1), .95)
            m.yuz("Acik", [(p[0], kap + 1.65 + p[1], z0), (q[0], kap + 1.65 + q[1], z0), (q[0], kap + 2.2, z0), (p[0], kap + 2.2, z0)], (0, 0, -1), .8)
    o = (taban + .05) / 2
    m.blok("Ahsap", (-x - .14, kap + 2.2, -.0), (x + .14, kap + 2.34, taban + .16), .03)
    m.torna("Ahsap", [(.62, kap + 2.34), (.6, kap + 2.5), (.52, kap + 2.6), (.04, kap + 3.7), (0, kap + 3.72)], orta=(0, 0, o), n=8, yumusak=10)
    m.torna("Bakir", [(.05, kap + 3.66), (.09, kap + 3.76), (.03, kap + 3.86), (.05, kap + 3.92), (0, kap + 4.05)], orta=(0, 0, o), n=8)
    # Girişte iki direk ve taç
    for s in (-1, 1):
        m.blok("Ahsap", (s * x - .07, 0, son - .07), (s * x + .07, 2.35, son + .07), .014, damar=(0, 1, 0), alt=False)
    m.blok("Ahsap", (-x - .1, 2.35, son - .09), (x + .1, 2.75, son + .09), .02)
    return m


def sadirvan():
    """Sekizgen şadırvan haznesi, yarıçap 1, yükseklik 0,42: her yüzde oyma ayna ve musluk."""
    m = Parca("Ablution", 137)
    for i, (a, ic, kenar) in enumerate(cokgen(8, 1.0)):
        y = Parca("yuz", 600 + i)
        x = kenar / 2
        y.dik("Tas", -x, 0, x, .36, -.1, 0, pah=.004)
        y.blok("Tas", (-x - .01, .36, -.12), (x + .01, .42, .03), .01)
        y.blok("Tas", (-x - .02, 0, -.02), (x + .02, .035, .05), .008, alt=False)
        y.blok("Tas", (x - .03, 0, -.05), (x + .03, .40, .02), .006, alt=False)
        e = kemer_egrisi(8, .44) * (1, .6) + (0, .19)
        for p, q in zip(e, e[1:]):
            kiris(y, "Tas", p, q, .018, 0, .014)
        for s in (-1, 1):
            kiris(y, "Tas", (s * .22, .06), (s * .22, .19), .018, 0, .014)
        y.cubuk("Bakir", (0, .2, 0), (0, .2, .05), .009)
        y.cubuk("Bakir", (0, .2, .05), (0, .17, .06), .008)
        tak(m, bagil(y), a, yuvarlak(a, ic, 0))
    m.torna("Su", [(.9, .33), (0, .33)], n=8)
    return m


def sadirvan_cati():
    """Sekizgen şadırvanın çatısı, yarıçap 1, yükseklik 0,75: geniş ahşap saçak, kurşun külah."""
    m = Parca("AblutionRoof", 139)
    m.torna("Ahsap", [(.72, -.07), (.74, -.07), (.74, 0), (1.0, .005), (1.02, .01), (1.02, .035)], n=8, golge=[.5, .6, .5, .6, .9, 1], yumusak=10)
    for i in range(32):
        a = TAM * i / 32
        m.cubuk("Ahsap", yuvarlak(a, .73, -.018), yuvarlak(a, .97, -.012), .013, 4, .7)
    m.torna("Kursun", [(1.02, .034), (1.0, .05), (.55, .27), (.2, .58), (.03, .74), (0, .75)], n=8, golge=[.9, 1, 1, 1, 1, 1], yumusak=10)
    for i in range(8):
        a = TAM * (i + .0) / 8
        for (r0, y0), (r1, y1) in (((1.0, .05), (.55, .27)), ((.55, .27), (.2, .58)), ((.2, .58), (.03, .74))):
            m.cubuk("Kursun", yuvarlak(a, r0, y0), yuvarlak(a, r1, y1), .01, 4)
    return m


# ---------------------------------------------------------------- havuz, mazgal, çan
def tas_bilezik():
    """Havuzun, kuyunun taş bileziği: dış yarıçap 1, 1 m; üç sıra taş ve taşkın kapak. İçi boştur."""
    m = Parca("StoneRing", 161)
    tas, ic, kat = 14, 0.78, 3
    nokta = lambda a, r, y: (r * math.sin(a), y, r * math.cos(a))
    for s in range(kat + 1):
        kapak = s == kat
        y0, y1 = (0.84, 1.0) if kapak else (s * 0.28, (s + 1) * 0.28)
        R, d = (1.0, 0.014) if kapak else (0.94, 0.012)
        for i in range(tas):
            a0, a1 = ((i + k + 0.5 * (s % 2)) * TAM / tas for k in (0, 1))
            kay, mal = m.r.random(2), "Tas" if kapak else "Bazalt"
            ga = d / R
            a = [a0, a0 + ga, (a0 + a1) / 2, a1 - ga, a1]
            r = [R - d, R, R, R, R - d]
            for j in range(4):
                o = (a[j] + a[j + 1]) / 2
                yon = (math.sin(o), 0, math.cos(o))
                g = (.45, 1) if j == 0 else (1, .45) if j == 3 else (1, 1)
                m.yuz(mal, [nokta(a[j], r[j], y0 + d), nokta(a[j + 1], r[j + 1], y0 + d), nokta(a[j + 1], r[j + 1], y1 - d), nokta(a[j], r[j], y1 - d)], yon, (*g, *g[::-1]), None, kay)
                for ya, yb, yy in ((y0 + d, y0, -1), (y1 - d, y1, 1)):
                    m.yuz(mal, [nokta(a[j], r[j], ya), nokta(a[j + 1], r[j + 1], ya), nokta(a[j + 1], R - d, yb), nokta(a[j], R - d, yb)], (yon[0], yy, yon[2]), (.9, .9, .5, .5), None, kay)
            for b0, b1 in ((a0, (a0 + a1) / 2), ((a0 + a1) / 2, a1)):
                o = (b0 + b1) / 2
                m.yuz(mal, [nokta(b0, ic, y0), nokta(b1, ic, y0), nokta(b1, ic, y1), nokta(b0, ic, y1)], (-math.sin(o), 0, -math.cos(o)), .7, None, kay)
                if kapak:
                    m.yuz(mal, [nokta(b0, ic, 1), nokta(b1, ic, 1), nokta(b1, R - d, 1), nokta(b0, R - d, 1)], (0, 1, 0), 1, None, kay)
                    m.yuz(mal, [nokta(b0, .9, y0), nokta(b1, .9, y0), nokta(b1, R - d, y0), nokta(b0, R - d, y0)], (0, -1, 0), .5, None, kay)
    return m


def mazgal_disi():
    """Mazgal dişi, 1 x 1 x 1 m: iki sıra taş, üstünde dört yana eğimli kapak."""
    m = Parca("Merlon", 163)
    for y0, y1, bol in ((0, .4, (-.5, .08, .5)), (.4, .78, (-.5, -.12, .5))):
        for a, b in zip(bol, bol[1:]):
            m.blok("Bazalt", (a + .004, y0 + .004, -.5), (b - .004, y1 - .004, .5), .022, alt=False)
    k = [np.array(q) for q in ((-.54, -.54), (.54, -.54), (.54, .54), (-.54, .54))]
    kay = m.r.random(2)
    for p, q in zip(k, k[1:] + k[:1]):
        o = (p + q) / 2
        m.yuz("Bazalt", [(p[0], .78, p[1]), (q[0], .78, q[1]), (q[0], .86, q[1]), (p[0], .86, p[1])], (o[0], 0, o[1]), (.6, .6, 1, 1), None, kay)
        m.yuz("Bazalt", [(p[0], .86, p[1]), (q[0], .86, q[1]), (q[0] * .3, 1, q[1] * .3), (p[0] * .3, 1, p[1] * .3)], (o[0], 1, o[1]), 1, None, kay)
    m.yuz("Bazalt", [(x * .3, 1, z * .3) for x, z in k], (0, 1, 0), 1, None, kay)
    return m


def sur_etegi():
    """Sur dibinin eğimli taş örgüsü, 1 x 1 x 1 m: altı 1 m dışarıda, üstü duvarda. x boyunca yan yana dizilir."""
    m = Parca("Batter", 167)
    yer = lambda x, t, d: (x, t + d * .7, 1 - t + d * .7)
    for i, bol in enumerate(((-.5, .06, .5), (-.5, -.18, .5), (-.5, .2, .5))):
        t0, t1 = i / 3, (i + 1) / 3
        for a, b in zip(bol, bol[1:]):
            kay, p, d = m.r.random(2), .018, .02 + .008 * m.r.random()
            ic = [(a + p, t0 + p), (b - p, t0 + p), (b - p, t1 - p), (a + p, t1 - p)]
            dis = [(a, t0), (b, t0), (b, t1), (a, t1)]
            m.yuz("Bazalt", [yer(*q, d) for q in ic], (0, 1, 1), .7, None, kay)
            for j in range(4):
                k = (j + 1) % 4
                m.yuz("Bazalt", [yer(*dis[j], 0), yer(*dis[k], 0), yer(*ic[k], d), yer(*ic[j], d)], (0, 1, 1), (.3, .3, .7, .7), None, kay)
    return m


def ok_deligi():
    """Surdaki ok deliği: 0,2 x 1,5, bazalt söveli, içi karanlık."""
    m = Parca("ArrowSlit", 169)
    x, h = .1, 1.5
    m.yuz("Bazalt", [(-x, 0, .006), (x, 0, .006), (x, h, .006), (-x, h, .006)], (0, 0, 1), 0)
    for s in (-1, 1):
        a, b = sorted((s * x, s * (x + .17)))
        m.blok("Bazalt", (a, .004, -.06), (b, h * .55 - .004, .022), .014)
        m.blok("Bazalt", (a, h * .55, -.06), (b, h - .004, .026), .014)
    m.blok("Bazalt", (-x - .3, h, -.06), (x + .3, h + .26, .035), .018)
    m.blok("Bazalt", (-x - .22, -.16, -.06), (x + .22, 0, .05), .018)
    return m


def can():
    """Tunç çan, 1 m: ağzı aşağıda, askı demiri tepede."""
    m = Parca("Bell", 165)
    m.torna("Bakir", [(.46, 0), (.47, .04), (.43, .10), (.36, .22), (.30, .40), (.27, .58), (.25, .68), (.19, .76), (.08, .80), (0, .81)], n=16, golge=[.8, 1, .9, 1, 1, 1, 1, .9, .8, .8])
    m.torna("Bakir", [(.27, .56), (.20, .5), (.24, .38), (.38, .08), (.46, 0)], n=16, golge=[.3, .3, .35, .5, .8])
    m.torna("Demir", [(0, -.06), (.06, -.03), (.07, .03), (.03, .09), (.015, .5)], n=8)
    m.blok("Demir", (-.05, .78, -.04), (.05, 1, .04), .01)
    return m


def _sisme(m, mal, orta, en, boy, kal, egik=0.0, n=10):
    """Dolgun yastık: x en, y boy, z kalınlık; kenarı dikişte incelir. egik: üstü duvara yatar."""
    u, v = np.meshgrid(np.linspace(-1, 1, n + 1), np.linspace(-1, 1, n + 1))
    for s in (-1, 1):
        # Köşeler içeri çekilir, yüz ortada kabarır
        x = u * en / 2 * (1 - .05 * v ** 2)
        y = v * boy / 2 * (1 - .07 * u ** 2)
        z = s * kal / 2 * np.sqrt(np.clip((1 - np.abs(u) ** 3) * (1 - np.abs(v) ** 3), 0, 1)) + .006 * np.sin(u * 5 + 1) * np.cos(v * 4) * s
        P = np.stack([x + orta[0], y + orta[1], z + orta[2] - egik * (y / boy + .5)], -1)
        N = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0))
        N /= np.maximum(np.linalg.norm(N, axis=-1, keepdims=True), 1e-9)
        if N[n // 2, n // 2, 2] * s < 0:
            N = -N
        F = []
        for j in range(n):
            for i in range(n):
                a = j * (n + 1) + i
                F += [(a, a + 1, a + n + 2), (a, a + n + 2, a + n + 1)]
        if s < 0:
            F = [(a, c, b) for a, b, c in F]
        golge = .6 + .4 * np.sqrt(np.clip((1 - u ** 4) * (1 - v ** 4), 0, 1))
        m.ekle(mal, P.reshape(-1, 3), N.reshape(-1, 3), np.stack([(u + 1) / 2, (1 - v) / 2], -1).reshape(-1, 2), golge.ravel(), F)


def divan_yastigi():
    """Sedirin duvara dayanan yastığı: 0,82 x 0,40; arkası z = 0."""
    m = Parca("Cushion", 130)
    _sisme(m, "Kilim", (0, .2, .15), .82, .40, .22, .07)
    return m


def divan():
    """Duvar boyunca uzanan sedirin bir metresi; yan yana dizilir. Derinlik 0,8, arkası z = 0, minderin üstü 0,42."""
    m = Parca("DivanSeat", 131)
    m.blok("Ahsap", (-.5, 0, .03), (.5, .05, .74), .008, damar=(1, 0, 0), alt=False)
    m.blok("Ahsap", (-.5, .22, 0), (.5, .27, .78), .01, damar=(1, 0, 0))
    for i in range(4):
        m.blok("Ahsap", (-.5 + i * .25 + .004, .05, .68), (-.25 + i * .25 - .004, .22, .72), .008, damar=(0, 1, 0))
    k = [(.02, .28), (.72, .28), (.765, .30), (.78, .34), (.765, .385), (.71, .412), (.4, .425), (.1, .418), (.02, .41)]
    m.cekme("Kilim", k, -.495, .495, golge=[.5, .5, .75, .95, 1, 1, 1, .9, .7])
    # Kilim minderi boydan boya örter: dokunun kenarı önden sarkar
    a = m.agi["Kilim"]
    a[2] = [np.stack([p[:, 0] + .5, (.80 - p[:, 2] + np.clip(.41 - p[:, 1], 0, 1)) / .92], 1) for p in a[0]]
    return m


def kahve_sinisi():
    """Çatma ayak üstünde bakır sini, güğüm ve fincanlar. Çap 0,92, yükseklik 0,34."""
    m = Parca("CoffeeTray", 132)
    for i in range(6):
        a = i * TAM / 6
        b = a + TAM / 2 + .5
        m.cubuk("Ahsap", (.34 * math.cos(a), 0, .34 * math.sin(a)), (.30 * math.cos(b), .325, .30 * math.sin(b)), .014, 6)
    m.torna("Bakir", [(0, .322), (.38, .322), (.44, .345), (.46, .37), (.465, .372), (.462, .378), (.445, .36), (.40, .336), (.30, .333), (.29, .336), (.12, .334), (0, .334)], n=32,
            golge=[.5, .5, .7, .9, 1, 1, .9, .8, 1, 1, 1, 1], yumusak=50)
    o = (-.10, .334, .06)
    m.torna("Bakir", [(0, 0), (.062, 0), (.078, .03), (.082, .07), (.066, .115), (.036, .15), (.030, .19), (.044, .215), (.040, .222), (.018, .24), (.008, .25), (.012, .262), (0, .27)], orta=o, n=18,
            golge=[.5, .6, .9, 1, 1, .85, .8, 1, 1, 1, 1, 1, 1], yumusak=55)
    yol = [(.07, .06), (.115, .085), (.135, .13), (.15, .175), (.175, .195)]
    for (x0, y0), (x1, y1) in zip(yol, yol[1:]):
        m.cubuk("Bakir", (o[0] + x0, o[1] + y0, o[2]), (o[0] + x1, o[1] + y1, o[2]), .011, 7)
    kulp = [(-.034, .20), (-.085, .195), (-.11, .15), (-.10, .09), (-.07, .055)]
    for (x0, y0), (x1, y1) in zip(kulp, kulp[1:]):
        m.cubuk("Bakir", (o[0] + x0, o[1] + y0, o[2]), (o[0] + x1, o[1] + y1, o[2]), .007, 6)
    for x, z in ((.2, .12), (.16, -.2), (-.22, -.17), (.02, -.06)):
        m.torna("Comlek", [(0, 0), (.018, 0), (.02, .008), (.033, .03), (.036, .052), (.032, .052), (.026, .02), (0, .012)], orta=(x, .335, z), n=12, golge=[.6, .6, .8, 1, 1, .8, .5, .4], yumusak=55)
    return m


def ceyiz_sandigi():
    """Demir kuşaklı ahşap sandık, kapağı hafif bombeli. 0,9 x 0,5, yükseklik 0,55; arkası z = 0."""
    m = Parca("Chest", 133)
    for x in (-.40, .40):
        for z in (.05, .45):
            m.blok("Ahsap", (x - .04, 0, z - .04), (x + .04, .06, z + .04), .008)
    m.blok("Ahsap", (-.43, .05, .02), (.43, .40, .48), .008, damar=(1, 0, 0))
    for i in range(3):
        x = -.285 + i * .285
        m.dik("Ahsap", x - .125, .10, x + .125, .36, .48, .495, pah=.01, damar=(0, 1, 0))
    m.cekme("Ahsap", [(.0, .40), (.50, .40), (.505, .43), (.47, .475), (.38, .51), (.25, .525), (.12, .51), (.03, .475), (0, .43)], -.45, .45, golge=[.6, .6, .9, 1, 1, 1, 1, .9, .7])
    for x in (-.33, .33):
        m.blok("Demir", (x - .022, .05, .478), (x + .022, .40, .502), .003)
        m.cekme("Demir", [(.0, .405), (.508, .405), (.512, .434), (.476, .482), (.384, .517), (.25, .532), (.116, .517), (.024, .482), (0, .43)], x - .022, x + .022)
    m.blok("Demir", (-.05, .30, .493), (.05, .41, .512), .006)
    m.torna("Demir", [(.022, -.006), (.03, 0), (.022, .006)], orta=(0, .29, .515), n=12)
    return m


PARCALAR = (kubbe, kasnak, alem, minare_pabucu, minare_govdesi, serefe, kulah, sutun_kaidesi, mukarnas_baslik, yaprakli_baslik, cami_penceresi, tepe_penceresi, kafes_pencere, divan_yastigi, divan, kahve_sinisi, ceyiz_sandigi, mazgal_pencere,
            tas_korkuluk, tac_kapi, mihrap, minber, sadirvan, sadirvan_cati, tas_bilezik, mazgal_disi, can, sur_etegi, ok_deligi)


if __name__ == "__main__":
    os.makedirs(CIKTI, exist_ok=True)
    for islev in PARCALAR:
        islev().yaz()
