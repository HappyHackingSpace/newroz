"""
Yöresel kıyafet kataloğunun parçalarını kurar (#90, docs/KIYAFETLER.md):
  kiyafet_erkek.glb, kiyafet_kadin.glb   her parça ayrı bir iskeletli model; animasyon ve doku içermez
  kiyafet/*.png                          bütün parçaların ortak kullandığı desen ve kumaş dokuları

  pip install numpy opencv-python-headless
  python Araclar/kiyafet_parcalari.py [doku erkek kadin]

Desen dokularında renk yoktur: R kumaşın yıpranması, G ve B desenin iki rengi nereye boyayacağıdır.
Renkler Veri/kiyafetler.json'dan gelir, böylece tek doku bütün renk seçeneklerine yeter.
Unreal'a aktarmak için: Araclar/kiyafet_aktar.py
"""
import hashlib
import os
import sys

import cv2
import numpy as np

import karakter_parcalari as kp
from hikaye_karakterleri import KOK, X, Y, Z, Beden, etek_kivrimi, kenar_seridi, oval, percin
from kol_ekle import dizi, glb_yaz
from karakter_parcalari import TAU, Model, Tup, Yuzey, ag_yumusat, ara, birim, gurultu, isin, izgara, izgara_uv, kalinlik, normaller, supur, yol, yumusak

# Desenin bir tekrarı kaç metre
BOY = {"Duz": 0.30, "Astar": 0.30, "Yollu": 0.11, "Pusi": 0.25, "Cemedani": 0.20, "Kusak": 0.24, "Cicek": 0.30, "Kadife": 0.40,
       "Isleme": 0.12, "Deri": 0.22, "Kosele": 0.22, "Corap": 0.16, "Sacak": 0.10, "Altin": 0.05, "Sac": 0.05, "Ten": 1.0}


# ---------------------------------------------------------------- dokular

def _xy(b, k=1.0):
    y, x = np.mgrid[0:b, 0:b].astype(np.float32) / b * k
    return x, y


def _maske(leke, g, b):
    return np.dstack([np.clip(leke, 0, 1), np.clip(g, 0, 1), np.clip(b, 0, 1)])


def _yumusat(m, s=0.8):
    m = cv2.copyMakeBorder(m.astype(np.float32), 16, 16, 16, 16, cv2.BORDER_WRAP)
    return cv2.GaussianBlur(m, (0, 0), s)[16:-16, 16:-16]


def desen_duz(b=256):
    return _maske(gurultu(b, b / 4, 3, 3), np.zeros((b, b)), np.zeros((b, b)))


def desen_yollu(b=512):
    """Şal û şapik kumaşı: boydan boya ince ve kalın çizgiler."""
    x, _ = _xy(b, 4)
    f = x % 1
    kalin = (np.abs(f - 0.30) < 0.085) | (np.abs(f - 0.62) < 0.018) | (np.abs(f - 0.72) < 0.018)
    ince = np.abs(f - 0.92) < 0.020
    return _maske(gurultu(b, b / 4, 5, 3), _yumusat(kalin), _yumusat(ince))


def desen_pusi(b=1024):
    """Kareli puşi: çapraz ağ ve aralarında küçük baklavalar, kenarında kalın yollar."""
    x, y = _xy(b, 8)
    ag = (np.abs(((x + y) % 1) - 0.5) < 0.085) | (np.abs(((x - y) % 1) - 0.5) < 0.085)
    ben = np.abs((x % 1) - 0.5) + np.abs((y % 1) - 0.5) < 0.16
    ben |= np.abs(((x + 0.5) % 1) - 0.5) + np.abs(((y + 0.5) % 1) - 0.5) < 0.16
    return _maske(gurultu(b, b / 4, 7, 3), _yumusat(ag), _yumusat(ben))


def desen_cemedani(b=1024):
    """Cemedanî: yan yana dokunmuş küçük kancalı kareler."""
    x, y = _xy(b, 7)
    fx, fy = x % 1, y % 1
    kare = (np.abs(fx - 0.5) < 0.23) & (np.abs(fy - 0.5) < 0.23)
    kol = ((np.abs(fx - 0.5) < 0.07) & (np.abs(fy - 0.5) < 0.40)) | ((np.abs(fy - 0.5) < 0.07) & (np.abs(fx - 0.5) < 0.40))
    kose = np.abs(((x + 0.5) % 1) - 0.5) + np.abs(((y + 0.5) % 1) - 0.5) < 0.13
    return _maske(gurultu(b, b / 4, 9, 3), _yumusat(kare | kol | kose), np.zeros((b, b)))


def desen_kusak(b=512):
    """Yan yana üç renkli yollar ve aralarında dişli su."""
    x, y = _xy(b)
    f = y * 3 % 1
    dis = np.abs(((x * 12) % 1) - 0.5) * 0.12
    bir = (f < 0.33 + dis * 0.6) & (f > 0.02)
    iki = (f > 0.50) & (f < 0.80 + dis * 0.6)
    ince = (np.abs(f - 0.42) < 0.02) | (np.abs(f - 0.92) < 0.02)
    return _maske(gurultu(b, b / 4, 11, 3), _yumusat(bir | ince), _yumusat(iki))


def _cicek(x, y, r, yaprak, aci):
    a = np.arctan2(y, x) + aci
    q = np.hypot(x, y) / r
    return (q < 0.55 + 0.45 * np.abs(np.cos(a * yaprak / 2))) & (q > 0.24)


def desen_cicek(b=1024):
    """Basma: serpilmiş çiçekler ve yapraklar; dört yandan döşenir."""
    x, y = _xy(b)
    r = np.random.default_rng(23)
    g, m = np.zeros((b, b), bool), np.zeros((b, b), bool)
    yer = []
    while len(yer) < 34:
        p = r.random(2)
        if all(np.hypot(*((p - q + 0.5) % 1 - 0.5)) > 0.13 for q in yer):
            yer.append(p)
    for i, p in enumerate(yer):
        dx, dy = (x - p[0] + 0.5) % 1 - 0.5, (y - p[1] + 0.5) % 1 - 0.5
        cap = r.uniform(0.030, 0.050) if i % 3 else 0.060
        g |= _cicek(dx, dy, cap, 5 if i % 3 else 6, r.uniform(0, 6))
        m |= np.hypot(dx, dy) < cap * 0.17
        for q in r.uniform(0, TAU) + np.array([0.0, 2.3]):
            u, v = dx * np.cos(q) + dy * np.sin(q) - cap * 1.45, -dx * np.sin(q) + dy * np.cos(q)
            m |= (u / (cap * 0.50)) ** 2 + (v / (cap * 0.17)) ** 2 < 1
    return _maske(gurultu(b, b / 4, 13, 3), _yumusat(g), _yumusat(m & ~g))


def desen_kadife(b=1024):
    """Kendinden desenli kadife: düzenli aralıklı goncalar ve aralarında küçük dallar."""
    x, y = _xy(b)
    m, g = np.zeros((b, b), bool), np.zeros((b, b), bool)
    for i in range(3):
        for j in range(4):
            cx, cy = (i + 0.5 * (j % 2) + 0.25) / 3, (j + 0.5) / 4
            u, w = (x - cx + 0.5) % 1 - 0.5, (y - cy + 0.5) % 1 - 0.5
            s = 1 if j % 2 else -1
            m |= _cicek(u, w + 0.030, 0.034, 6, 0.4)
            g |= np.hypot(u, w + 0.030) < 0.0075
            m |= (np.abs(u - s * 0.018 * np.sin((w - 0.004) * 48)) < 0.0024) & (w > 0.0) & (w < 0.085)
            for k, (px, py, q) in enumerate(((0.030, 0.022, 0.75), (-0.030, 0.034, 2.4), (0.026, 0.062, 0.65), (-0.022, 0.074, 2.5))):
                a, c = (u - s * px) * np.cos(q * s) + (w - py) * np.sin(q * s), -(u - s * px) * np.sin(q * s) + (w - py) * np.cos(q * s)
                m |= (a / 0.021) ** 2 + (c / 0.0075) ** 2 < 1
            u, w = (x - cx - 1 / 6 + 0.5) % 1 - 0.5, (y - cy + 0.5) % 1 - 0.5
            m |= np.abs(u) + np.abs(w) < 0.010
    return _maske(gurultu(b, b / 5, 15, 4), _yumusat(m & ~g), _yumusat(g))


def desen_isleme(b=512):
    """Sırma ve ipek işlemeli su: kenar ipleri, ortada baklava ve çiçek. Yatayda döşenir."""
    x, y = _xy(b)
    u, w = (x * 4) % 1 - 0.5, y - 0.5
    bak = np.abs(np.abs(u) + np.abs(w) * 1.25 - 0.40) < 0.045
    kose = np.abs(np.abs(u) - 0.5) + np.abs(np.abs(w) - 0.02) * 1.25 < 0.15
    kenar = (np.abs(np.abs(w) - 0.455) < 0.024) | (np.abs(np.abs(w) - 0.400) < 0.011)
    ip = 0.75 + 0.25 * np.abs(np.sin((x + y) * b * 0.42))
    return _maske(gurultu(b, b / 4, 17, 3), _yumusat(bak | kose | kenar) * ip, _yumusat(_cicek(u, w * 1.25, 0.21, 6, 0) | (np.hypot(u, w * 1.25) < 0.04)) * ip)


def desen_deri(b=512):
    kiris = np.clip(1 - np.abs(gurultu(b, b / 9, 21, 3) - 0.5) * 20, 0, 1)
    return _maske(gurultu(b, b / 5, 19, 5) - 0.35 * kiris, yumusak(0.66, 0.92, gurultu(b, b / 4, 20, 5)) * 0.6, np.zeros((b, b)))


def desen_corap(b=512):
    """Desenli yün çorap: üst üste zikzak, baklava ve düz sıralar."""
    x, y = _xy(b)
    u = np.abs(((x * 8) % 1) - 0.5) * 2
    s = y * 4 % 1
    zik = np.abs(s - 0.22 - u * 0.16) < 0.040
    bak = np.abs(s - 0.66) + (1 - u) * 0.13 < 0.10
    cizgi = (np.abs(s - 0.09) < 0.016) | (np.abs(s - 0.50) < 0.016) | (np.abs(s - 0.86) < 0.016)
    return _maske(gurultu(b, b / 4, 25, 3), _yumusat(zik | cizgi), _yumusat(bak))


def desen_sacak(b=256):
    """Püskül: aşağı sarkan bükülü ipler; alfa iplerin arasını açar."""
    x, y = _xy(b)
    r = np.random.default_rng(27)
    a = np.zeros((b, b), np.float32)
    for i in range(16):
        c = (i + 0.5) / 16 + 0.012 * np.sin(y * r.uniform(5, 9) + r.uniform(0, 6)) * y
        a = np.maximum(a, ((np.abs(x - c) < 0.020 * (1 - 0.35 * y)) & (y < r.uniform(0.80, 0.98))).astype(np.float32))
    a = np.maximum(a, (y < 0.10).astype(np.float32))
    return np.dstack([_maske(0.45 + 0.35 * np.sin((x * 60 + y * 90)), np.zeros((b, b)), np.zeros((b, b))), _yumusat(a, 0.6)])


def _yuzey_dokusu(yuk, guc):
    """R: ışık alan ve gölgede kalan iplik, GB: normal haritası."""
    dx, dy = (np.roll(yuk, -1, 1) - np.roll(yuk, 1, 1)) * guc, (np.roll(yuk, -1, 0) - np.roll(yuk, 1, 0)) * guc
    n = birim(np.dstack([-dx, dy, np.ones_like(yuk)])) * 0.5 + 0.5
    y = (yuk - yuk.min()) / (yuk.max() - yuk.min())
    return np.dstack([y, n[..., 0], n[..., 1]])


def doku_kumas(b=512):
    return _yuzey_dokusu(kp.dokuma(b, 48, 31) * 0.8 + 0.25 * gurultu(b, 5, 32, 2), 0.9)


def doku_deri(b=512):
    kiris = np.clip(1 - np.abs(gurultu(b, b / 12, 33, 3) - 0.5) * 16, 0, 1)
    return _yuzey_dokusu(0.55 * gurultu(b, 9, 34, 2) + 0.6 * gurultu(b, b / 7, 35, 4) - 0.35 * kiris, 2.2)


DOKULAR = {"Desen_Duz": desen_duz, "Desen_Yollu": desen_yollu, "Desen_Pusi": desen_pusi, "Desen_Cemedani": desen_cemedani, "Desen_Kusak": desen_kusak,
           "Desen_Cicek": desen_cicek, "Desen_Kadife": desen_kadife, "Desen_Isleme": desen_isleme, "Desen_Deri": desen_deri, "Desen_Corap": desen_corap,
           "Desen_Sacak": desen_sacak, "Yuzey_Kumas": doku_kumas, "Yuzey_Deri": doku_deri}


def doku():
    klasor = os.path.join(KOK, "kiyafet")
    os.makedirs(klasor, exist_ok=True)
    for ad, islev in DOKULAR.items():
        d = np.asarray(islev(), np.float32)
        d = d[..., [2, 1, 0, 3]] if d.shape[2] == 4 else d[..., ::-1]
        tamam, ham = cv2.imencode(".png", (np.clip(d, 0, 1) * 255 + 0.5).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])
        assert tamam
        ham.tofile(os.path.join(klasor, f"T_{ad}.png"))


# ---------------------------------------------------------------- ortak

class Giysiler(Model):
    """Aynı iskelete bağlı, her biri ayrı model olan parçalar."""

    def __init__(self, dosya):
        super().__init__(os.path.join(KOK, dosya))
        self.dosya, self.malzemeler, self.giysi = os.path.splitext(dosya)[0], dict.fromkeys(BOY), {}

    def basla(self, ad):
        self.parcalar = self.giysi[ad] = []

    def oyun_adlari(self):
        """Kemiklerin oyundaki iskelette taşıdığı adlar.

        Aktarım, dosyada daha önce geçen bir düğüm adına düğümün kimliğinin özetini ekler. Parçalar aynı iskelete
        bağlanabilsin diye aynı adlar burada yazılır."""
        kemikler, gorulen, adlar = set(self.j["skins"][0]["joints"]), set(), {}
        for i, d in enumerate(self.j["nodes"]):
            tur, ad = "joint" if i in kemikler else "node", d.get("name", "")
            if ad.lower() in gorulen:
                ad += "_" + hashlib.md5(f"{self.dosya}_{tur}_{i}".encode()).hexdigest()
            gorulen.add(ad.lower())
            if i in kemikler:
                adlar[i] = ad
        return adlar

    def yaz_giysiler(self, cikti):
        """İskeleti ve parçaları yazar; malzemeler yalnız addır, doku ve animasyon girmez."""
        j, veri = self.j, bytearray()
        yeni = {"asset": j["asset"], "scene": 0, "buffers": [{"byteLength": 0}], "bufferViews": [], "accessors": [], "materials": [], "meshes": []}

        def erisim(d, bilesen, tur, hedef=None, sinir=False):
            veri.extend(b"\0" * (-len(veri) % 4))
            yeni["bufferViews"].append({"buffer": 0, "byteOffset": len(veri), "byteLength": d.nbytes, **({"target": hedef} if hedef else {})})
            veri.extend(d.tobytes())
            yeni["accessors"].append({"bufferView": len(yeni["bufferViews"]) - 1, "componentType": bilesen, "count": len(d), "type": tur,
                                      **({"min": d.min(0).tolist(), "max": d.max(0).tolist()} if sinir else {})})
            return len(yeni["accessors"]) - 1

        # Kaynak dosyadaki sahneye bağlı olmayan iskelet kopyaları alınmaz
        bagli = list(j["scenes"][0]["nodes"])
        for i in bagli:
            bagli += j["nodes"][i].get("children", [])
        tut = [i for i in sorted(bagli) if "mesh" not in j["nodes"][i]]
        harita = {i: k for k, i in enumerate(tut)}
        yeni["nodes"] = [{**j["nodes"][i], **({"children": [harita[c] for c in j["nodes"][i]["children"] if c in harita]} if "children" in j["nodes"][i] else {})} for i in tut]
        for i, ad in self.oyun_adlari().items():
            yeni["nodes"][harita[i]]["name"] = ad
        deri = j["skins"][0]
        yeni["skins"] = [{"joints": [harita[k] for k in deri["joints"]], "inverseBindMatrices": erisim(dizi(j, self.b, deri["inverseBindMatrices"]), 5126, "MAT4")}]
        kokler, malzeme = [harita[n] for n in j["scenes"][0]["nodes"] if n in harita], {}
        for ad, parcalar in self.giysi.items():
            ilkel, toplam = [], 0
            for desen in dict.fromkeys(p.malzeme for p in parcalar):
                ps = [p for p in parcalar if p.malzeme == desen]
                kay = np.concatenate([[0], np.cumsum([len(p.v) for p in ps])])
                v, f, uv, w = np.vstack([p.v for p in ps]), np.vstack([p.f + k for p, k in zip(ps, kay)]), np.vstack([p.uv for p in ps]), np.vstack([p.w for p in ps])
                a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
                f = f[np.linalg.norm(np.cross(b - a, c - a), axis=1) > 1e-10]
                sira = np.argsort(-w, 1, kind="stable")[:, :4]
                guc = np.take_along_axis(w, sira, 1)
                guc /= guc.sum(1, keepdims=True)
                n = np.vstack([p.n if hasattr(p, "n") else normaller(p.v, p.f) for p in ps])
                g = np.concatenate([golge(p.v, p.f) for p in ps])
                renk = np.clip(np.stack([g / 1.12] * 3 + [np.ones_like(g)], 1) * 255 + 0.5, 0, 255).astype(np.uint8)
                if desen not in malzeme:
                    malzeme[desen] = len(malzeme)
                    yeni["materials"].append({"name": f"Kiyafet_{desen}", "doubleSided": True})
                ilkel.append({"attributes": {"POSITION": erisim(v.astype(np.float32), 5126, "VEC3", 34962, True), "NORMAL": erisim(n.astype(np.float32), 5126, "VEC3", 34962),
                              "TEXCOORD_0": erisim(uv.astype(np.float32), 5126, "VEC2", 34962), "COLOR_0": erisim(renk, 5121, "VEC4", 34962),
                              "JOINTS_0": erisim(np.where(guc > 0, sira, 0).astype(np.uint16), 5123, "VEC4", 34962), "WEIGHTS_0": erisim(guc.astype(np.float32), 5126, "VEC4", 34962)},
                              "indices": erisim(f.reshape(-1, 1).astype(np.uint32), 5125, "SCALAR", 34963), "material": malzeme[desen]})
                yeni["accessors"][ilkel[-1]["attributes"]["COLOR_0"]]["normalized"] = True
                toplam += len(f)
            yeni["meshes"].append({"name": ad, "primitives": ilkel})
            yeni["nodes"].append({"name": ad, "mesh": len(yeni["meshes"]) - 1, "skin": 0})
            kokler.append(len(yeni["nodes"]) - 1)
            print(f"{ad}: {toplam} üçgen, {len(ilkel)} bölüm")
        yeni["scenes"] = [{"nodes": kokler}]
        glb_yaz(cikti, yeni, veri)
        print(f"{os.path.basename(cikti)}: {os.path.getsize(cikti) / 1e6:.1f} MB")


def golge(v, f):
    """Kat aralarında ve kıvrım diplerinde koyulaşan köşe rengi."""
    _, yer = np.unique(np.round(v, 5), axis=0, return_inverse=True)
    yer = yer.ravel()
    n, k = normaller(v, f), yer.max() + 1
    n = n * (1 if (n * (v - v.mean(0))).sum() > 0 else -1)
    e = yer[np.vstack([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])]
    e = np.vstack([e, e[:, ::-1]])
    say = np.maximum(np.bincount(e[:, 0], minlength=k), 1)[:, None]
    p = np.zeros((k, 3))
    p[yer] = v
    s, cukur = p.copy(), np.zeros(len(v))
    for i in range(1, 15):
        t = np.stack([np.bincount(e[:, 0], s[e[:, 1], c], minlength=k) for c in range(3)], 1) / say
        s = 0.4 * s + 0.6 * t
        if i in (3, 14):
            cukur += np.clip(((s[yer] - v) * n).sum(1), -0.006, 0.006) * (70 if i == 3 else 45)
    return np.clip(1 - cukur, 0.42, 1.12)


def halka(k):
    return np.linspace(-np.pi, np.pi, k)


def seyrelt(n, adim):
    return np.unique(np.round(np.linspace(0, n - 1, int(round((n - 1) / adim)) + 1)).astype(int))


def orgu(m, p, desen, w, kalin=0.0, uv=None, adim=(1, 1)):
    """Izgara noktalarını kumaş olarak ekler. kalin: kenarın içe dönüşü; adim: kaç sırada ve sütunda bir nokta kalır."""
    n, k = p.shape[:2]
    uv = (izgara_uv(p, BOY[desen]) if uv is None else uv).reshape(n, k, 2)
    w = (w(p.reshape(-1, 3)) if callable(w) else w).reshape(n, k, -1)
    i, j = seyrelt(n, adim[0]), seyrelt(k, adim[1])
    p_, uv, w = p[i][:, j], uv[i][:, j], w[i][:, j]
    n, k = p_.shape[:2]
    v, f = p_.reshape(-1, 3), izgara(n, k)
    m.ekle(v, f, uv.reshape(-1, 2), w.reshape(n * k, -1), desen)
    if kalin:
        o = np.arange(n * k).reshape(n, k)
        yan = [] if np.allclose(p_[:, 0], p_[:, -1], atol=1e-3) else [o[:, 0], o[:, -1]]
        nn = normaller(v, f)
        for hat in [o[0], o[-1]] + yan:
            g = np.stack([v[hat], v[hat] - nn[hat] * kalin])
            m.ekle(g.reshape(-1, 3), izgara(2, len(hat)), np.tile(uv.reshape(-1, 2)[hat], (2, 1)), np.tile(w.reshape(n * k, -1)[hat], (2, 1)), desen)
    return p


def giydir(m, b, tup, desen, ag, kivrim=0.0, kapat=None, tur=5, adim=(1, 1)):
    """Tüpü kumaşla döşer; kapat verilirse yakadan omuza inen sıralar eklenir."""
    tup.r = tup.r + kivrim
    p = tup.nokta()
    if kapat is not None:
        y0, eg, ax, az, z = kapat
        yaka = oval(tup.acilar, y0 - eg * np.cos(tup.acilar), ax, az, z)
        t = np.linspace(0, 1, 7)[:-1, None, None]
        ust = yaka[None] * (1 - t) + p[:1] * t
        ust[..., 1] += 0.010 * np.sin(np.pi * t[..., 0])
        p = np.concatenate([ust, p])
    n, k = p.shape[:2]
    kapali = np.allclose(p[:, 0], p[:, -1], atol=1e-3)
    return orgu(m, p, desen, ag_yumusat(ag(p.reshape(-1, 3)), n, k, tur, kapali), adim=adim)


def onu_acik(m, b, tup, ac, desen, yaka, kalin, ag, k=91, ustunde=0.010, kivrim=0.0):
    """Önü açık üst: ac her sırada açıklığın yarı açısı; yakadan omuza inen sıralar eklenir."""
    n = len(tup.orta)
    u = np.linspace(0, 1, k)[None]
    ac = np.broadcast_to(np.asarray(ac, float).reshape(-1, 1), (n, 1))
    a = ac + u * (TAU - 2 * ac)
    p, _ = tup.yuzeyde(np.arange(n)[:, None] * np.ones((1, k)), a, kivrim)
    y0, eg, ax, az, z = yaka
    ust = oval(a[:1], y0 - eg * np.cos(a[:1]), ax, az, z)
    t = np.linspace(0, 1, 8)[:-1, None, None]
    ara_ = ust * (1 - t) + p[:1] * t
    ara_[..., 1] += 0.012 * np.sin(np.pi * t[..., 0])
    p = np.concatenate([ara_, p])
    # Yaka halkası düzgün kalsın diye itme ilk sıralarda azar azar başlar
    p += (disina_it(b, p, ustunde) - p) * yumusak(-3, 3, np.arange(len(p)))[:, None, None]
    w = boyun_dibi(m, ag_yumusat(ag(p.reshape(-1, 3)), len(p), k, 5, False), k, 9)
    orgu(m, p, desen, w, kalin, adim=(1.35, 1.3))
    return Yuzey(p, u[0] * TAU)


def boyun_dibi(m, w, k, sira):
    """Yakaya yakın sıralar omuz kemikleriyle değil, yakanın dibiyle birlikte oynar."""
    t = yumusak(sira, 0, np.arange(len(w)) // k)[:, None]
    return w * (1 - t) + m.ag(len(w), neck_01=0.35, spine_03=0.65) * t


def disina_it(b, p, bosluk):
    """Her nokta gövdenin en yakın yüzeyinin bu kadar dışına itilir."""
    gv, gn = b.v, normaller(b.v, b.f)
    q = p.reshape(-1, 3).copy()
    for _ in range(3):
        for i in range(0, len(q), 512):
            s = np.argpartition(np.linalg.norm(q[i:i + 512, None] - gv[None], axis=-1), 5, 1)[:, :5]
            ic = ((q[i:i + 512, None] - gv[s]) * gn[s]).sum(-1)
            q[i:i + 512] += (np.clip(bosluk - ic, 0, None)[..., None] * gn[s]).mean(1)
        g = q.reshape(p.shape).astype(np.float32)
        q = np.dstack([cv2.GaussianBlur(g[..., e], (0, 0), 0.7, borderType=cv2.BORDER_REPLICATE) for e in range(3)]).reshape(-1, 3).astype(float)
    return q.reshape(p.shape)


def alt_ag(b, bel=1.0):
    return lambda v: np.where((v[:, 1] > bel)[:, None], b.ag(v), b.etek_ag(v, 0.98, 0.5, 0.88, 0.0))


def kol(m, b, yan, bas, son, desen, bosluk, en_az, agiz, sira=30, kivrim=0.004, en_cok=0.09, gom=0.016):
    """Omuzdan bileğe kol; en_az ve agiz yarıçaptır, ağza doğru genişler."""
    t = b.kol(yan, bas, son, sira, bosluk)
    # Omuz başında kol gövdenin kumaşının altından çıkar
    om = 1 - yumusak(0, 0.24, np.linspace(0, 1, sira))
    t.orta[:, 1] -= gom * om
    t.r = np.minimum(t.r, en_cok - 0.9 * gom * om[:, None])
    k = np.linspace(0, 1, sira)[:, None]
    t.r = np.maximum(np.minimum(t.r, en_cok), en_az * yumusak(-0.05, 0.1, k)) + yumusak(0.45, 1, k) * agiz * (0.45 + 0.55 * (1 - np.cos(t.acilar)[None]) / 2)
    dirsek = np.exp(-((k - 0.47) / 0.15) ** 2)
    al = t.acilar[None]
    kir = np.sin(k * 41 + 2.1 * np.sin(al + yan)) * (0.5 + 0.5 * np.sin(al * 1.0 + 2.0 + k * 7)) + 0.6 * np.sin(k * 67 - 1.7 * np.cos(al * 2))
    kiv = kivrim * (0.18 + 0.85 * dirsek) * kir + kivrim * 0.8 * yumusak(0.5, 1, k) * np.sin(al * 5 + yan)
    giydir(m, b, t, desen, lambda v: b.ag(v, True), kiv, adim=(1.25, 1.6))
    return t


def sarma(m, b, tup, ust, alt, desen, ag, ek, kat=4, kabar=0.010, k=121, egim=0.010, tohum=1):
    """Bele dolanmış kuşak: hafif çapraz binen katlar."""
    n = 40
    n0 = len(tup.orta)
    y0, y1 = tup.orta[0, 1], tup.orta[-1, 1]
    a, t = halka(k)[None], np.linspace(0, 1, n)[:, None]
    y = ust + (alt - ust) * t + egim * np.sin(a + 0.6 * tohum) * np.sin(np.pi * t)
    faz = t * kat + 0.42 * np.sin(a + tohum) + 0.16 * np.sin(2 * a - tohum)
    f = faz % 1
    dis = np.where(f < 0.82, (f / 0.82) ** 0.55, (1 - f) / 0.18)
    kenar = yumusak(0, 0.07, t) * yumusak(0, 0.07, 1 - t)
    buzgu = 0.0022 * np.sin(f * 17 + 1.5 * np.sin(a * 3)) * dis
    p, _ = tup.yuzeyde((y0 - y) / (y0 - y1) * (n0 - 1), a * np.ones((n, 1)), ek * (0.35 + 0.65 * kenar) + kabar * (0.25 + 0.75 * dis) * kenar + buzgu * kenar)
    p[:, -1] = p[:, 0]
    uv = np.stack(np.broadcast_arrays(a / TAU * 4, faz * (ust - alt) / kat / BOY[desen] * 1.6), -1).reshape(-1, 2)
    orgu(m, p, desen, ag_yumusat(ag(p.reshape(-1, 3)), n, k, 4), uv=uv, adim=(1.2, 1.5))
    return p


def ucgen(m, yuzey, a0, y0, boy, en, desen, ag, sacak=0.045, tohum=0):
    """Kuşağın yana sarkan üçgen ucu, kenarında püskül. yuzey(y, açı, ek) giysinin üstünü verir."""
    n, k = 22, 19
    t, u = np.linspace(0, 1, n)[:, None], np.linspace(-1, 1, k)[None]
    g = (1 - t) ** 0.9 * en + 0.004
    y = y0 - boy * t
    ek = 0.012 + 0.006 * np.sin(u * 5 + tohum) * (0.4 + t) + 0.004 * t
    p = yuzey(y * np.ones((1, k)), a0 + u * g, ek)
    uv = np.stack([p[..., 0] - p[0, 0, 0] + p[..., 2], y * np.ones((1, k))], -1).reshape(-1, 2) / BOY[desen]
    w = ag_yumusat(ag(p.reshape(-1, 3)), n, k, 3, False)
    orgu(m, p, desen, w, 0.003, uv)
    for s in (0, k - 1):
        hat = p[1:, s]
        alt = hat - Y * sacak + birim(np.gradient(hat, axis=0)) * 0.004
        g = np.stack([hat, (hat + alt) / 2 + 0.002 * np.sin(np.arange(len(hat)))[:, None], alt])
        uz = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(hat, axis=0), axis=1))]) / BOY["Sacak"]
        uv = np.stack(np.broadcast_arrays(uz[None], np.array([[0], [0.5], [1]])), -1).reshape(-1, 2)
        m.ekle(g.reshape(-1, 3), izgara(3, len(hat)), uv, ag(np.repeat(hat[None], 3, 0).reshape(-1, 3)), "Sacak")


# ---------------------------------------------------------------- ayak

# Topuktan geçip ayak bileğine dönen halkalar: üst nokta (z, y), alt nokta (z, y), yarı en
AYAK = np.array([
    (0.166, 0.035, 0.166, 0.013, 0.016), (0.160, 0.047, 0.162, 0.003, 0.031), (0.132, 0.056, 0.135, -0.002, 0.043), (0.085, 0.065, 0.085, -0.003, 0.049),
    (0.042, 0.083, 0.030, -0.003, 0.046), (0.012, 0.108, -0.030, -0.002, 0.041), (-0.004, 0.128, -0.085, -0.002, 0.037), (-0.009, 0.145, -0.121, 0.012, 0.035),
    (-0.011, 0.160, -0.128, 0.050, 0.035), (-0.011, 0.182, -0.117, 0.100, 0.035), (-0.009, 0.218, -0.110, 0.172, 0.039), (-0.005, 0.275, -0.117, 0.250, 0.046),
    (0.000, 0.340, -0.128, 0.335, 0.055), (0.000, 0.420, -0.130, 0.420, 0.058)])


def ayak_halkalari(kadin, ek=0.0, n=56, uc=0.0, genis=1.0):
    """[halka, 5]: AYAK'ın sıklaştırılmış hâli. ek: her yöne pay; uc: burnun öne ve yukarı uzaması."""
    q = AYAK.copy()
    if kadin:
        q[:, [0, 2]] = (q[:, [0, 2]] + 0.056) * 0.93 - 0.072
        q[:, 4] *= 0.90
        q[:, [1, 3]] *= 1.03
    q = np.hstack([yol(q[:, :3], n), yol(q[:, 2:], n)[:, 1:]])
    t = yumusak(0, 1, np.linspace(1, -5, n))
    q[:, [0, 2]] += uc * t[:, None]
    q[:, [1, 3]] += (uc * 0.9 * t ** 2)[:, None]
    yon = birim(q[:, :2] - q[:, 2:4])
    q[:, :2] += yon * ek
    q[:, 2:4] -= yon * ek * np.array([1, 0.6])
    q[:, 4] = q[:, 4] * genis + ek
    return q


def ayak_yuzeyi(q, a, ek=0.0):
    """a = 0 ayağın üstü, pi tabanı."""
    s, c = np.sin(a), np.cos(a)
    kare = 1 - 0.16 * yumusak(0.2, 1, -c) * yumusak(-0.02, 0.05, 0.10 - q[:, 1:2])
    c2 = np.sign(c) * np.abs(c) ** (0.85 * kare)
    s2 = np.sign(s) * np.abs(s) ** (0.92 * kare)
    ort, yar = (q[:, :2] + q[:, 2:4]) / 2, (q[:, :2] - q[:, 2:4]) / 2
    kat = 1 + ek / np.maximum(np.linalg.norm(yar, axis=1), 0.01)[:, None]
    zy = ort[:, None] + yar[:, None] * (c2 * kat)[..., None]
    return np.stack([(q[:, 4:5] + ek) * s2, zy[..., 1], zy[..., 0]], -1)


def ayak_ag(m, yan, fv, fw):
    def ag(v):
        w = m.yakin_ag(v, fv, fw, 8)
        ek = "_l" if yan > 0 else "_r"
        t = yumusak(0.085, 0.16, v[:, 1])[:, None]
        return w * (1 - t) + t * m.ag(len(v), **{"calf" + ek: 1.0})
    return ag


def burnu_kapat(p):
    """İlk halkanın önünü yuvarlayarak kapatır."""
    orta = p[0].mean(0)
    r = np.array([0.0, 0.45, 0.8, 0.95])[:, None, None]
    return np.concatenate([orta + (p[:1] - orta) * r + birim(orta - p[6].mean(0)) * 0.006 * np.sqrt(1 - r ** 2), p])


def ayakkabi(m, kadin, tur):
    fv, _, fw, _ = m.mesh("Female_Peasant_Feet" if kadin else "Male_Peasant_Feet")
    x0 = 0.089 if kadin else 0.083
    for yan in (1, -1):
        sec = fv[:, 0] * yan > 0
        ag = ayak_ag(m, yan, fv[sec], fw[sec])
        # Ayak ucu hafif dışa bakar
        aci = np.radians(5) * yan
        yer = lambda p: np.stack([yan * x0 + p[..., 0] * np.cos(aci) + (p[..., 2] + 0.056) * np.sin(aci), p[..., 1] + 0.007, -0.056 + (p[..., 2] + 0.056) * np.cos(aci) - p[..., 0] * np.sin(aci)], -1)
        k = 37
        if tur != "cizme":
            q = ayak_halkalari(kadin, 0.0)
            p = yer(ayak_yuzeyi(q, halka(k)[None], 0.0012 * np.sin(np.arange(56) * 0.9)[:, None] * yumusak(28, 36, np.arange(56))[:, None]))
            orgu(m, p[5:], "Corap", ag, uv=izgara_uv(p, BOY["Corap"]).reshape(56, k, 2)[5:], adim=(1.5, 1.6))
        uc = {"carik": 0.010, "yemeni": 0.010, "cizme": 0.006}[tur]
        q = ayak_halkalari(kadin, {"carik": 0.0035, "yemeni": 0.0035, "cizme": 0.004}[tur], uc=uc)
        i = np.arange(56)
        if tur == "cizme":
            boy = yumusak(26, 50, i)
            q[:, 4] += 0.013 * boy
            q[:, 0] += 0.011 * boy
            q[:, 2] -= 0.007 * boy
            q[-1, [1, 3]] = 0.400 + np.array([0.012, 0.0])
            kir = 0.0024 * np.sin(i * 1.15)[:, None] * np.exp(-((i - 33) / 6.0) ** 2)[:, None] * (1 + 0.6 * np.sin(halka(k) * 2 + yan))[None]
            p = burnu_kapat(yer(ayak_yuzeyi(q, halka(k)[None], kir)))
            orgu(m, p, "Deri", ag, adim=(1.15, 1.3))
            # Koncun ağzında dönen kenar
            ag_ = yer(np.stack([ayak_yuzeyi(q[-2:-1], halka(k)[None], e)[0] + np.array([0, d, 0]) for e, d in ((0.002, -0.018), (0.005, -0.016), (0.005, 0.004), (0.0, 0.008), (-0.006, 0.0))]))
            orgu(m, ag_, "Kosele", ag)
        else:
            son = 34
            if tur == "carik":
                acik = np.interp(i[:son], [0, 9, 14, 20, 27, son - 1], [np.pi, np.pi, 2.05, 1.72, 1.62, 1.30])
            else:
                acik = np.interp(i[:son], [0, 12, 16, 21, 27, son - 1], [np.pi, np.pi, 2.30, 1.90, 1.72, 1.36])
            u = np.linspace(-1, 1, 41)[None]
            a = np.pi + u * acik[:, None]
            kenar = yumusak(0.80, 1.0, np.abs(u))
            buz = 0.0022 * np.sin(i[:son] * 2.1)[:, None] * kenar if tur == "carik" else 0
            p = burnu_kapat(yer(ayak_yuzeyi(q[:son], a, 0.0012 + buz + 0.0008 * kenar)))
            orgu(m, p, "Deri", ag, 0.0030, adim=(1.2, 1.5))
            if tur == "carik":
                # Ağzından geçip bileğe dolanan sırım
                for s in (1, -1):
                    r = np.linspace(0, 1, 58)
                    sira = 12 + 21 * yumusak(0, 0.30, r) + 14.5 * np.clip((r - 0.30) / 0.70, 0, 1)
                    ac = s * np.where(r < 0.30, 1.02 - 0.2 * r, 0.96 + (r - 0.30) * 13.5)
                    qq = np.stack([np.interp(sira, np.arange(56), q[:, e]) for e in range(5)], 1)
                    h = yer(ayak_yuzeyi(qq, ac[:, None], 0.0022)[:, 0])
                    v, f, uv, sr = supur(h, 0.0024, 4)
                    m.ekle(v, f, uv, ag(h)[sr], "Kosele")
        # Taban
        if tur != "carik":
            son = 33
            u = np.linspace(-1, 1, 25)[None]
            a = np.pi + u * np.interp(i[:son], [0, 4, 26, son - 1], [1.5, 1.22, 1.22, 0.9])[:, None]
            p = yer(ayak_yuzeyi(q[:son], a, 0.0030))[1:]
            p[..., 1] = np.minimum(p[..., 1], np.maximum(p[..., 1].min(1, keepdims=True) + 0.008, 0.006))
            orgu(m, p, "Kosele", ag, 0.004, adim=(1.6, 2))


# ---------------------------------------------------------------- erkek

def salvar(m, b, cizmeli):
    """Belden bol, ağı düşük, paçası büzgülü."""
    n, k = 58, 53
    ys = np.linspace(1.085, 0.335 if cizmeli else 0.098, n)
    kalca = b.govde(1.09, 0.80, 24, 0.010, 97)
    dis = 33
    phi = np.linspace(0, np.pi, dis)
    icten = np.linspace(0, 1, k - dis + 2)[1:-1]
    r_ = np.random.default_rng(5)
    for yan in (1, -1):
        s = np.clip((1.09 - ys) / 0.29 * 23, 0, 23)[:, None] * np.ones((1, dis))
        h, _ = kalca.yuzeyde(s, yan * phi[None] * np.ones((n, 1)), 0.0)
        # Kalçadan aşağı kumaş bollaşır
        bol = ara([(0.70, 0.050), (0.85, 0.036), (0.98, 0.010), (1.08, 0.0)], ys)[:, None]
        orta = np.array([0, 0, -0.012])
        h = h + birim((h - orta) * [1, 0, 1]) * bol[..., None]
        h[..., 1] = ys[:, None]
        z0, z1 = h[:, -1, 2], h[:, 0, 2]
        ic = np.stack([0 * z0[:, None] + 0 * icten, ys[:, None] + 0 * icten, z0[:, None] + (z1 - z0)[:, None] * icten], -1)
        kal = np.concatenate([h, ic], 1)
        # Bacak: yarıçaplar dizin altında daralır, bilekte büzülür
        if cizmeli:
            rx = ara([(0.335, 0.045), (0.36, 0.052), (0.40, 0.086), (0.44, 0.106), (0.52, 0.112), (0.66, 0.118), (0.80, 0.122)], ys)
            rz = ara([(0.335, 0.052), (0.36, 0.060), (0.40, 0.094), (0.44, 0.114), (0.52, 0.120), (0.66, 0.126), (0.80, 0.136)], ys)
        else:
            rx = ara([(0.098, 0.052), (0.115, 0.054), (0.135, 0.070), (0.18, 0.080), (0.30, 0.093), (0.50, 0.104), (0.66, 0.112), (0.80, 0.122)], ys)
            rz = ara([(0.098, 0.060), (0.115, 0.062), (0.135, 0.078), (0.18, 0.088), (0.30, 0.102), (0.50, 0.112), (0.66, 0.122), (0.80, 0.136)], ys)
        cx = ara([(0.10, 0.083), (0.45, 0.090), (0.80, 0.100)], ys)
        cz = ara([(0.10, -0.060), (0.30, -0.066), (0.50, -0.038), (0.70, -0.012), (0.85, -0.008)], ys)
        th = np.concatenate([phi, np.pi + np.pi * icten])
        a, y = th[None], ys[:, None]
        faz = r_.uniform(0, 6)
        dik = 0.0070 * np.sin(5 * a + faz + 1.3 * np.sin(y * 7)) + 0.0045 * np.sin(8 * a - faz + y * 9)
        diz = np.exp(-((y - 0.50) / 0.10) ** 2)
        yat = 0.0045 * diz * np.sin(y * 80 + 2.2 * np.cos(a + 0.5)) * (0.5 + 0.5 * np.sin(a * 1.0 + 1.0 + y * 9))
        pc = (0.40 if cizmeli else 0.17)
        yig = 0.0050 * np.exp(-((y - pc - 0.02) / 0.05) ** 2) * np.sin(y * 105 + 2.4 * np.sin(a * 2 + faz)) * (0.6 + 0.4 * np.sin(a + faz * 2))
        buz = 0.0035 * np.exp(-((y - (0.355 if cizmeli else 0.118)) / 0.022) ** 2) * np.sin(a * 13)
        ek = dik * yumusak(0.0, 0.10, y - ys[-1]) + yat + yig + buz
        bac = np.stack([yan * (cx[:, None] + np.sin(a) * (rx[:, None] + ek)), y + 0 * a, cz[:, None] + np.cos(a) * (rz[:, None] + ek)], -1)
        t = yumusak(0.80, 0.52, ys)[:, None, None]
        p = kal * (1 - t) + bac * t + birim(np.stack([yan * np.sin(a), 0 * a, np.cos(a)], -1)) * (ek[..., None] * (1 - t)) * np.concatenate([np.ones(dis), np.zeros(len(icten))])[None, :, None]
        # İki bacak birbirine geçmesin
        x = p[..., 0] * yan
        p[..., 0] = yan * np.maximum(x, 0.004 * t[..., 0])
        p[ys > 0.80, dis:, 0] = 0
        p = np.concatenate([p, p[:, :1]], 1)
        i, jj = seyrelt(n, 1.2), np.concatenate([seyrelt(dis, 1.25), np.arange(dis, k + 1)])
        uv = izgara_uv(p, BOY["Yollu"]).reshape(n, k + 1, 2)[i][:, jj].reshape(-1, 2)
        v = p.reshape(-1, 3)
        w = m.ag(len(v))
        e = "_l" if yan > 0 else "_r"
        o = "_r" if yan > 0 else "_l"
        yy, xx = v[:, 1], v[:, 0] * yan
        bel = yumusak(0.98, 1.09, yy)
        uyluk = yumusak(1.01, 0.74, yy)
        baldir = yumusak(0.60, 0.42, yy)
        kend = yumusak(-0.11, 0.11, xx)
        kend = kend + (1 - kend) * yumusak(0.74, 0.50, yy)
        w[:, m.k("spine_01")] = bel
        w[:, m.k("pelvis")] = (1 - bel) * (1 - uyluk)
        w[:, m.k("thigh" + e)] = (1 - bel) * uyluk * kend * (1 - baldir)
        w[:, m.k("thigh" + o)] = (1 - bel) * uyluk * (1 - kend) * (1 - baldir)
        w[:, m.k("calf" + e)] = (1 - bel) * uyluk * kend * baldir
        w[:, m.k("calf" + o)] = (1 - bel) * uyluk * (1 - kend) * baldir
        ust = int((ys[i] > 0.80).sum())
        kk = len(jj)
        f = izgara(len(i), kk)
        sut = f % kk
        # Kalçada iki yarının birleştiği iç yüz görünmez, atılır
        f = f[~((sut >= len(seyrelt(dis, 1.25)) - 1).all(1) & (f // kk < ust).all(1))]
        m.ekle(p[i][:, jj].reshape(-1, 3), f if yan > 0 else f[:, ::-1], uv, w.reshape(n, k + 1, -1)[i][:, jj].reshape(len(i) * kk, -1), "Yollu")
        # Paça suyu
        if not cizmeli:
            j = np.interp(np.linspace(0.128, 0.101, 4), ys[::-1], np.arange(n)[::-1])
            i, t = np.minimum(j.astype(int), n - 2), (j - np.minimum(j.astype(int), n - 2))[:, None, None]
            g = p[i] * (1 - t) + p[i + 1] * t
            g = g + birim((g - np.array([yan * 0.083, 0, -0.06])) * [1, 0, 1]) * 0.003
            gw = w.reshape(n, k + 1, -1)
            m.ekle(g.reshape(-1, 3), izgara(4, k + 1), np.stack(np.broadcast_arrays(np.linspace(0, 3, k + 1)[None], np.linspace(0, 1, 4)[:, None]), -1).reshape(-1, 2),
                   (gw[i] * (1 - t) + gw[i + 1] * t).reshape(4 * (k + 1), -1), "Isleme")


def yaka_ag(m):
    """Yakanın dibi gövdeyle, ağzı boyunla gider."""
    def ag(n):
        t = np.repeat(np.clip(np.linspace(-0.3, 1.4, 7), 0, 1), n // 7)[:, None]
        return m.ag(n, neck_01=0.35, spine_03=0.65) * (1 - t) + m.ag(n, neck_01=0.85, spine_03=0.15) * t
    return ag


def cevre_seridi(m, *a, **k):
    """Kapalı şerit: desen dikişte kesilmesin diye tam sayıda tekrarlanır."""
    kenar_seridi(m, *a, **k)
    uv = m.parcalar[-1].uv
    uv[:, 0] *= max(1, round(uv[:, 0].max())) / uv[:, 0].max()


def dik_yaka(m, desen, alt, boy, daral, w, ic, tekrar=None, dudak=0.0):
    """dudak: yakanın dibinden kumaşın altına giren pay. Hâkim yaka ve boyunla arasını kapatan iç dudağı. alt: (y, öne eğim, yarı en, yarı boy, orta z)."""
    y0, eg, ax, az, z = alt
    a = halka(49)[None]
    t = np.array([-0.45, -0.1, 0.25, 0.65, 1.0, 1.04, 0.90])[:, None]
    g = np.array([-0.45, -0.25, 0.25, 0.65, 1.0, 1.25, ic / daral])[:, None] * daral
    g[0] -= dudak
    p = oval(a, y0 + boy * t - (eg - 0.10 * boy * t) * np.cos(a), ax - g, az - g, z + 0.004 * t)
    uv = None if tekrar is None else np.stack(np.broadcast_arrays(a / TAU * tekrar, np.clip(t, 0, 1)), -1)
    orgu(m, p, desen, w(len(a[0]) * 7), uv=uv)


YAKA_E = (1.513, 0.020, 0.073, 0.081, -0.048)  # yakanın dibi: y, öne eğim, yarı en, yarı boy, orta z


def gomlek(m, b, astar=False, sivali=False):
    """Yakasız ya da hâkim yakalı iç gömleği. astar: yalnız açık üstün önünde görünen parça; sivali: kolları dirseğe kıvrılmış."""
    desen = "Astar" if astar else "Duz"
    n = 34
    t = b.govde(1.465, 1.00, n, 0.004, 97, en_cok=0.205)
    ys = np.linspace(1.465, 1.00, n)[:, None]
    kiv = 0.0030 * np.sin(t.acilar * 9 + 2 * np.sin(ys * 8))[None][0] * yumusak(1.42, 1.15, ys)
    t.r = t.r + kiv
    if astar:
        a = np.linspace(-1.15, 1.15, 41)[None]
        p, _ = t.yuzeyde(np.arange(n)[:, None] * np.ones((1, 41)), a * np.ones((n, 1)))
        y0, eg, ax, az, z = YAKA_E
        ust = oval(a, y0 - eg * np.cos(a), ax, az, z)
        s = np.linspace(0, 1, 7)[:-1, None, None]
        p = np.concatenate([ust * (1 - s) + p[:1] * s, p])
        orgu(m, p, desen, b.ag, adim=(1.4, 1.6))
        # Yakanın altında omuza inen halka
        c = halka(61)[None]
        s = np.linspace(0, 1, 6)[:, None, None]
        o, _ = t.yuzeyde(np.zeros((1, 61)), c, -0.004)
        h = oval(c, y0 - eg * np.cos(c), ax - 0.001, az - 0.001, z) * (1 - s) + o * s
        orgu(m, h, desen, boyun_dibi(m, b.ag(h.reshape(-1, 3)), 61, 6))
    else:
        onu_acik(m, b, t, -0.035, desen, YAKA_E, 0.0, alt_ag(b), 97, 0.003)
        for yan in (1, -1) if sivali else ():
            kol(m, b, yan, 0.125, 0.490, desen, 0.008, 0.056, 0.004, 24, 0.0055)
            kivrik_kol(m, b, yan, desen)
        for yan in () if sivali else (1, -1):
            kol(m, b, yan, 0.125, 0.712, desen, 0.007, 0.052, 0.012, 32, 0.0045)
            k = b.kol(yan, 0.690, 0.722, 6, 0.010)
            k.r = np.maximum(k.r, 0.043) + 0.0025
            giydir(m, b, k, desen, lambda v: b.ag(v, True), adim=(1, 1.6))
        # Ön yırtmaç ve düğmeler
        d = [np.array(t.yuzeyde(np.array((1.465 - y) / 0.465 * (n - 1)), np.array(0.0), 0.007)[0]) for y in np.linspace(1.44, 1.18, 6)]
        percin(m, d, [Z] * 6, 0.0048, "Kosele", b.ag(np.array(d)))
    dik_yaka(m, desen, YAKA_E, 0.030, 0.007, yaka_ag(m), 0.024, dudak=0.018)


def kivrik_kol(m, b, yan, desen):
    """Dirseğin altına kadar sıvanmış kolun üst üste kıvrılmış kumaşı."""
    n = 30
    x = np.linspace(0.447, 0.521, n)
    t = b.kol(yan, x[0], x[-1], n, 0.010, 61)
    r = np.maximum(t.r, 0.050)
    r = cv2.GaussianBlur(np.hstack([r[:, :-1]] * 3).astype(np.float32), (0, 0), 5)[:, 60:121].astype(float)
    k, a = np.linspace(0, 1, n)[:, None], t.acilar[None]
    # Üç kat: her kat ele doğru biraz daha dışarıda, kenarı yuvarlak
    faz = k * 3 + 0.16 * np.sin(a + yan) + 0.07 * np.sin(2 * a + 1)
    f = faz % 1
    kat = np.sqrt(np.clip(1 - (2 * f - 1) ** 4, 0, 1))
    burus = 0.0016 * np.sin(a * 7 + 5 * np.sin(k * 4 + yan)) + 0.0011 * np.sin(a * 13 - k * 9)
    t.r = r + 0.0015 + 0.0045 * k + 0.0055 * kat + burus * kat
    # Uçlar kola doğru kapanır
    t.r = t.r - 0.012 * yumusak(0.07, 0, k) - 0.020 * yumusak(0.95, 1.0, k)
    p = t.nokta()
    p[:, -1] = p[:, 0]
    agiz = t.orta[-1][None, None] + (p[-1:] - t.orta[-1]) * np.array([0.90, 0.72])[:, None, None]
    agiz[..., 0] -= yan * np.array([0.002, 0.012])[:, None]
    p = np.concatenate([p, agiz])
    orgu(m, p, desen, ag_yumusat(b.ag(p.reshape(-1, 3), True), len(p), 61, 6), adim=(1, 1.3))


def dikis(m, yerler, yonler, r, malzeme, w):
    """Derinin üstünde küçük, yassı dikiş izleri."""
    yonler, t = birim(np.asarray(yonler)), birim(np.gradient(np.asarray(yerler), axis=0))
    yan = np.cross(yonler, t)
    v = np.stack([yerler + t * r * 2, yerler + yan * r, yerler - t * r * 2, yerler - yan * r, yerler + yonler * r * 0.7], 1).reshape(-1, 3)
    f = np.array([[0, 1, 4], [1, 2, 4], [2, 3, 4], [3, 0, 4]])[None] + np.arange(len(yerler))[:, None, None] * 5
    m.ekle(v, f.reshape(-1, 3), np.zeros((len(v), 2)), np.repeat(w, 5, 0), malzeme)


def onluk_agi(m, b):
    """Şalvarın ağırlıklarıyla aynı: adımda diz önlüğü iter, içinden çıkmaz."""
    def ag(v):
        w, y = m.ag(len(v)), v[:, 1]
        # Aşağı indikçe iki bacağın ortası daralır: kalkan diz önlüğü de kaldırır
        en = 0.11 - 0.075 * yumusak(0.82, 0.58, y)
        bel, uyluk, sol = yumusak(0.98, 1.09, y), yumusak(1.01, 0.74, y), yumusak(-en, en, v[:, 0])
        w[:, m.k("spine_01")], w[:, m.k("pelvis")] = bel, (1 - bel) * (1 - uyluk)
        w[:, m.k("thigh_l")], w[:, m.k("thigh_r")] = (1 - bel) * uyluk * sol, (1 - bel) * uyluk * (1 - sol)
        g = yumusak(1.03, 1.14, y)[:, None]
        return w * (1 - g) + b.ag(v) * g
    return ag


def deri_onluk(m, b):
    """Demircinin göğüsten dize inen deri önlüğü: kuşağın altından geçer, askısı omuzdan aşıp sırtta çaprazlanır."""
    ust, alt, n, k = 1.345, 0.455, 62, 49
    ys = np.linspace(ust, alt, n)
    t = b.govde(ust, alt, n, 0.022, 121)
    g = np.hstack([t.r[:, :-1]] * 3).astype(np.float32)
    t.r = cv2.GaussianBlur(g, (0, 0), sigmaX=6, sigmaY=3.0)[:, 120:241].astype(float)
    # Belde kuşak sıkar, altında şalvarın bolluğunu aşar
    t.r = np.maximum(t.r, ara([(0.455, 0.246), (0.66, 0.247), (0.80, 0.232), (0.92, 0.212), (0.98, 0.194), (1.06, 0.157), (1.16, 0.150), (1.345, 0.128)], ys)[:, None] * (0.86 + 0.14 * np.abs(np.sin(t.acilar))[None]))
    # Kuşağın hemen altında şalvarın bel büzgüsü öne çıkar
    t.r += 0.019 * (np.exp(-((ys - 0.940) / 0.040) ** 2)[:, None] * np.exp(-((t.acilar - 0.16) / 0.46) ** 2)[None])
    # Göğüste yeleğin işlemeli kenarının üstünde durur
    t.r += 0.004 * yumusak(1.125, 1.160, ys)[:, None] + 0.007 * yumusak(1.24, 1.32, ys)[:, None] * yumusak(0.25, 0.50, np.abs(t.acilar))[None]
    yari = ara([(0.455, 0.90), (0.80, 1.00), (0.97, 1.12), (1.06, 1.12), (1.13, 0.96), (1.20, 0.80), (1.345, 0.70)], ys)[:, None]
    u = np.linspace(-1, 1, k)[None]
    asagi = yumusak(0.98, 0.60, ys)[:, None]
    dalga = asagi * (0.0060 * np.sin(u * 6.2 + 0.7) + 0.0035 * np.sin(u * 11 - 1 + ys[:, None] * 4)) + 0.0020 * np.sin(u * 5 + ys[:, None] * 31) * yumusak(1.15, 1.06, ys)[:, None] * (1 - asagi)
    s = np.arange(n)[:, None] * np.ones((1, k))
    p, _ = t.yuzeyde(s, u * yari, dalga)
    # Göğüste üst kenar ortada biraz düşük, etekte köşeler yuvarlak
    p[..., 1] += -0.012 * (1 - u ** 2) * yumusak(1.25, 1.345, ys)[:, None] + 0.030 * np.abs(u) ** 6 * yumusak(0.56, 0.455, ys)[:, None]
    ag = onluk_agi(m, b)
    w = ag_yumusat(ag(p.reshape(-1, 3)), n, k, 3, False)
    orgu(m, p, "Deri", w, 0.0045, adim=(1.25, 1.2))
    # Kenara dikilmiş ince şerit: etek boyu, iki yan, göğüs
    yz = Yuzey(p, np.linspace(0, 1, k) * TAU)
    ic = lambda s_, a_: np.array(yz.yuzeyde(s_, a_, 0.0012)[0])
    kenar = lambda q: ag_yumusat(ag(q.reshape(-1, 3)), q.shape[0], q.shape[1], 2, False)
    for a0, a1 in ((0.006, 0.040), (0.994, 0.960)):
        q = ic(np.linspace(0.1, n - 1.1, 54)[:, None] * np.ones((1, 4)), np.linspace(a0, a1, 4)[None] * np.ones((54, 1)) * TAU)
        q += np.array([0, 0.0014, 0.0014, 0])[None, :, None] * yz.yuzeyde(np.linspace(0.1, n - 1.1, 54)[:, None] * np.ones((1, 4)), np.linspace(a0, a1, 4)[None] * np.ones((54, 1)) * TAU)[1]
        orgu(m, q, "Kosele", kenar(q))
    for s0, s1 in ((0.05, 1.15), (n - 1.1, n - 2.3)):
        S_, A_ = np.linspace(s0, s1, 4)[:, None] * np.ones((1, 50)), np.linspace(0.008, 0.992, 50)[None] * np.ones((4, 1)) * TAU
        q = ic(S_, A_) + np.array([0, 0.0014, 0.0014, 0])[:, None, None] * yz.yuzeyde(S_, A_)[1]
        orgu(m, q, "Kosele", kenar(q))
    # Dikiş
    for s_, a_ in ((np.linspace(1.5, n - 2.5, 74), np.full(74, 0.052)), (np.linspace(1.5, n - 2.5, 74), np.full(74, 0.948))):
        q = yz.yuzeyde(s_, a_ * TAU, 0.0008)[0]
        dikis(m, q, yz.yuzeyde(s_, a_ * TAU)[1], 0.0016, "Duz", ag(q))
    # Sol uyluğun üstünde cep: sağda kuşağın ucu sarkar
    sy = lambda y: (ust - y) / (ust - alt) * (n - 1)
    S_, A_ = np.linspace(sy(0.845), sy(0.690), 12)[:, None] * np.ones((1, 16)), np.linspace(0.56, 0.84, 16)[None] * np.ones((12, 1)) * TAU
    kabar = np.sin(np.linspace(0, np.pi, 16))[None] ** 0.5 * np.linspace(1.0, 0.35, 12)[:, None]
    q = yz.yuzeyde(S_, A_, 0.0030 + 0.0100 * kabar)[0]
    orgu(m, q, "Deri", kenar(q), 0.0030)
    dd = np.concatenate([np.stack([np.linspace(0.6, 11, 16), np.full(16, 0.5)], 1), np.stack([np.full(18, 10.5), np.linspace(0.8, 14.2, 18)], 1), np.stack([np.linspace(11, 0.6, 16), np.full(16, 14.5)], 1)])
    i, j = np.minimum(dd.astype(int), [10, 14]).T
    fi, fj = (dd - np.stack([i, j], 1)).T[..., None]
    c = (q[i, j] * (1 - fj) + q[i, j + 1] * fj) * (1 - fi) + (q[i + 1, j] * (1 - fj) + q[i + 1, j + 1] * fj) * fi
    dikis(m, c + yz.yuzeyde(np.interp(c[:, 1], [alt, ust], [n - 1, 0]), np.pi)[1] * 0.001, np.tile(yz.yuzeyde(sy(0.77), 0.7 * TAU)[1], (len(c), 1)), 0.0016, "Duz", ag(c))
    # Askı: göğsün köşesinden omuzu aşar, sırtta çaprazlanıp öbür yanda kuşağın altına girer
    gv, gf = np.vstack([b.v, b.bv]), np.vstack([b.gf, b.bf + len(b.v)])
    for yan in (1, -1):
        k0 = p[1, k - 3 if yan > 0 else 2]
        hat = yol([k0, [yan * 0.098, 1.415, 0.070], [yan * 0.104, 1.480, 0.000], [yan * 0.094, 1.470, -0.090], [yan * 0.055, 1.380, -0.150], [-yan * 0.020, 1.270, -0.160], [-yan * 0.085, 1.140, -0.140], [-yan * 0.100, 1.060, -0.120]], 60)
        o = np.stack([0 * hat[:, 0], np.minimum(hat[:, 1], 1.40), np.interp(hat[:, 1], [1.0, 1.3, 1.5], [0.0, -0.030, -0.045])], 1)
        d = birim(hat - o)
        r0 = np.nan_to_num(isin(o, d, gv, gf), nan=0.0)
        r0 = np.where(r0 < 0.05, np.linalg.norm(hat - o, axis=1), r0) + 0.0245 + (0.002 if yan > 0 else 0)
        r0 = cv2.GaussianBlur(r0.astype(np.float32).reshape(-1, 1), (0, 0), sigmaX=0.1, sigmaY=2.5, borderType=cv2.BORDER_REPLICATE).ravel()
        r0[:4] = r0[4] * np.linspace(0, 1, 4) + np.linalg.norm(hat - o, axis=1)[:4] * np.linspace(1, 0, 4)
        r0[:22] += 0.006 * np.sin(np.linspace(0, np.pi, 22))  # Yeleğin kenarını aşar
        h = o + d * r0[:, None]
        tt = birim(np.gradient(h, axis=0))
        yy = birim(np.cross(tt, d))
        gr = np.stack([h + yy * e + d * c_ for e, c_ in ((-0.017, 0), (-0.014, 0.0016), (0, 0.0020), (0.014, 0.0016), (0.017, 0))], 1)
        orgu(m, gr, "Kosele", ag_yumusat(b.ag(gr.reshape(-1, 3)), 60, 5, 6, False), 0.003)
        # Göğüsteki halka
        x_, n_ = birim(np.cross(Y, d[2])), d[2]
        a = np.linspace(0, TAU, 20)
        hal = k0 + n_ * 0.006 + (x_ * np.cos(a)[:, None] * 0.017 + np.cross(n_, x_) * np.sin(a)[:, None] * 0.013)
        v, f, uv, _ = supur(hal, 0.0026, 6, n_)
        m.ekle(v, f, uv, np.repeat(b.ag(k0[None]), len(v), 0), "Altin")


def deri_bileklik(m, b):
    """Bileği kıvılcımdan koruyan deri sargı, iki kayışlı."""
    for yan in (1, -1):
        n = 26
        t = b.kol(yan, 0.592, 0.696, n, 0.0060, 61)
        # kol() ilk 7 santimi omuza gömülsün diye daraltır; bilekte gerek yok
        t.r /= (0.72 + 0.28 * yumusak(0.592, 0.662, np.linspace(0.592, 0.696, n)))[:, None]
        g = np.hstack([t.r[:, :-1]] * 3).astype(np.float32)
        t.r = cv2.GaussianBlur(g, (0, 0), sigmaX=2, sigmaY=1.5)[:, 60:121].astype(float)
        k, a = np.linspace(0, 1, n)[:, None], t.acilar[None]
        t.r = t.r + 0.0010 * np.sin(a * 3 + k * 9) + 0.0022 * yumusak(0.10, 0.0, k) + 0.0022 * yumusak(0.90, 1.0, k)
        p = t.nokta()
        p[:, -1] = p[:, 0]
        w = lambda q: ag_yumusat(b.ag(q.reshape(-1, 3), True), q.shape[0], q.shape[1], 3)
        orgu(m, p, "Deri", w(p), 0.0032, adim=(1.3, 1.4))
        for s0 in (0.27, 0.72):
            s = (s0 + np.array([-0.065, -0.05, 0.05, 0.065])) * (n - 1)
            q, _ = t.yuzeyde(s[:, None] * np.ones((1, 61)), a * np.ones((4, 1)), np.array([0.0005, 0.0026, 0.0026, 0.0005])[:, None] * np.ones((1, 61)))
            orgu(m, q, "Kosele", w(q), adim=(1, 1.4))
            # Toka üstte, biraz öne dönük
            c, yon = t.yuzeyde(np.array(s0 * (n - 1)), np.array(0.45), 0.0042)
            u_, v_ = X * yan, birim(np.cross(yon, X * yan))
            e = np.linspace(0, TAU, 17)
            kare = lambda q_: np.sign(q_) * np.abs(q_) ** 0.45
            hal = c + u_ * kare(np.cos(e))[:, None] * 0.0085 + v_ * kare(np.sin(e))[:, None] * 0.0070
            vv, f, uv, _ = supur(hal, 0.0014, 6, yon)
            m.ekle(vv, f, uv, np.repeat(b.ag(c[None], True), len(vv), 0), "Altin")
            vv, f, uv, _ = supur(c + v_ * np.linspace(-0.0070, 0.0085, 4)[:, None] + yon * 0.0012, 0.0010, 5, yon)
            m.ekle(vv, f, uv, np.repeat(b.ag(c[None], True), len(vv), 0), "Altin")


def sapik(m, b):
    """Kalçaya inen, önü açık, uzun kollu üst; yaka, ön ve kol ağzı işlemeli."""
    gomlek(m, b, True)
    n = 40
    ys = np.linspace(1.465, 0.865, n)
    t = b.govde(1.465, 0.865, n, 0.012, 97, en_cok=0.21)
    alt = yumusak(1.02, 0.88, ys)[:, None]
    t.r = np.maximum(t.r, ara([(0.865, 0.212), (0.95, 0.186), (1.00, 0.166), (1.05, 0.146), (1.15, 0.125)], ys)[:, None] * (0.86 + 0.14 * np.abs(np.sin(t.acilar))[None]))
    kiv = (0.0040 * np.sin(t.acilar * 7 + 1.0)[None] + 0.003 * np.sin(t.acilar * 12)[None]) * alt + 0.0025 * np.sin(ys * 60)[:, None] * np.abs(np.sin(t.acilar))[None] * yumusak(1.30, 1.12, ys)[:, None]
    t.r = t.r + kiv
    ac = ara([(0.865, 0.20), (0.98, 0.10), (1.10, 0.13), (1.30, 0.34), (1.465, 0.62)], ys)
    y = onu_acik(m, b, t, ac, "Yollu", (1.518, 0.012, 0.086, 0.096, -0.042), 0.004, alt_ag(b))
    ag = alt_ag(b)
    N = len(y.p)
    for s in (1, -1):
        kenar_seridi(m, y, np.linspace(0.2, N - 1.2, 60), 0.105 if s > 0 else TAU - 0.105, "Isleme", 0.0065, ag, 0.075, 0.12, True)
    kenar_seridi(m, y, N - 1.6, np.linspace(0.10, TAU - 0.10, 80), "Isleme", 0.0065, ag, 0.9, 0.12)
    for yan in (1, -1):
        k = kol(m, b, yan, 0.125, 0.705, "Yollu", 0.012, 0.058, 0.020, 34, 0.0055, 0.088)
        cevre_seridi(m, k, 32.0, halka(49), "Isleme", 0.004, lambda v: b.ag(v, True), 0.75, 0.12)
        uc, _ = k.yuzeyde(np.array([[33.0], [33.0], [31.0]]) * np.ones((1, 49)), halka(49)[None] * np.ones((3, 1)), np.array([[0.0], [-0.005], [-0.009]]))
        orgu(m, uc, "Yollu", lambda v: b.ag(v, True))


def yelek(m, b):
    """Yakasız, kolsuz, önü açık kısa yelek."""
    n = 34
    # Eteği kuşağın altında biter: kalça oynayınca altından görünmesin
    ys = np.linspace(1.465, 1.045, n)
    t = b.govde(1.465, 1.045, n, 0.014, 97, en_cok=0.205)
    t.r = np.maximum(t.r, ara([(1.0, 0.146), (1.05, 0.138), (1.15, 0.124)], ys)[:, None])
    ac = ara([(1.0, 0.42), (1.10, 0.36), (1.30, 0.44), (1.465, 0.70)], ys)
    y = onu_acik(m, b, t, ac, "Yollu", (1.513, 0.012, 0.094, 0.100, -0.041), 0.005, b.ag, ustunde=0.013)
    N = len(y.p)
    for s in (1, -1):
        kenar_seridi(m, y, np.linspace(0.2, N - 1.2, 54), 0.115 if s > 0 else TAU - 0.115, "Isleme", 0.0070, b.ag, 0.085, 0.13, True)
    kenar_seridi(m, y, N - 1.8, np.linspace(0.10, TAU - 0.10, 80), "Isleme", 0.0070, b.ag, 1.1, 0.13)


def bel_tupu(b, ust, alt, bosluk, en_az):
    t = b.govde(ust, alt, 16, bosluk, 121)
    g = np.hstack([t.r[:, :-1]] * 3).astype(np.float32)
    t.r = np.hstack([cv2.GaussianBlur(g, (0, 0), 4)[:, 120:240], np.zeros((16, 1))]).astype(float)
    t.r[:, -1] = t.r[:, 0]
    t.r = np.maximum(t.r, en_az)
    return t


def kusak_erkek(m, b, onluklu=False):
    """onluklu: önlüğün üstüne sarılan hâli; önlük ve şalvarla birlikte hareket eder."""
    t = bel_tupu(b, 1.17, 0.66, 0.019, 0.125)
    ys = np.linspace(1.17, 0.66, 16)
    t.r = np.maximum(t.r, ara([(0.66, 0.243), (0.80, 0.232), (0.92, 0.214), (0.98, 0.196), (1.06, 0.160)], ys)[:, None] * (0.86 + 0.14 * np.abs(np.sin(t.acilar))[None]))
    ag = alt_ag(b, 0.99)
    if onluklu:
        ag = onluk_agi(m, b)
        t.r += 0.006 * yumusak(1.10, 0.98, ys)[:, None] + 0.010 * yumusak(1.02, 0.95, ys)[:, None]
    sarma(m, b, t, 1.135, 0.985, "Kusak", ag, 0.012, 4, 0.012)
    yz = lambda y, a, ek: t.yuzeyde((1.17 - y) / 0.51 * 15, a, ek)[0]
    ucgen(m, yz, -0.62, 1.03, 0.27, 0.74, "Kusak", ag, tohum=1)


def sarik(m, ax, az, z, y0, y1, desen, kabar, kat, yatik=0.030, tohum=0.0, k=121, n=64, dar=2.3):
    """Başa dolanmış örtü: üst üste binen çapraz katlar, tepede kapanır."""
    t, a = np.linspace(0, 1, n)[:, None], halka(k)[None]
    yer = y0 - yatik * (1 - np.cos(a)) / 2
    y_ = yer + (y1 - yer) * t
    da = (1 - np.clip((t - 0.18) / 0.82, 0, 1) ** dar) ** 0.55
    faz = t * kat + 0.95 * np.sin(a * 0.5 + 0.4 + tohum) ** 2 + 0.26 * np.sin(a + 0.5 + tohum) + 0.07 * np.sin(3 * a + 5 * t)
    f = faz % 1
    dis = np.where(f < 0.80, (f / 0.80) ** 0.6, (1 - f) / 0.20)
    kal = 0.009 + kabar * np.sin(np.pi * np.clip(t * 1.5, 0, 1)) + 1.05 * kabar * dis * yumusak(0, 0.06, t) * yumusak(1.0, 0.75, t) + 0.0016 * np.sin(f * 19 + a * 3) * dis
    p = oval(a, y_, ax, az, z, kal)
    p[..., 0] *= da
    p[..., 2] = z + (p[..., 2] - z) * da
    p[:, -1] = p[:, 0]
    cev = round(TAU * (ax + az) / 2 / BOY[desen]) + 1
    kat_ = np.floor(faz)
    uv = np.stack(np.broadcast_arrays(a / TAU * cev + kat_ * 0.37 + f * 0.25, (f * 0.075 + 0.02 * np.sin(2 * a + kat_ * 2)) / BOY[desen] + kat_ * 0.29), -1).reshape(-1, 2)
    orgu(m, p, desen, m.ag(n * k, Head=1), uv=uv, adim=(1.25, 1.5))
    ic = oval(a, yer + 0.004, ax - 0.008, az - 0.008, z)
    al = np.concatenate([p[:1], ic.reshape(1, k, 3)])
    m.ekle(al.reshape(-1, 3), izgara(2, k), np.stack(np.broadcast_arrays(a / TAU * cev, np.array([[0], [0.06]])), -1).reshape(-1, 2), m.ag(2 * k, Head=1), desen)
    return p


def bas_boyun_ag(m, y_bas, y_govde):
    def ag(v):
        t = yumusak(y_govde, y_bas, v[:, 1])[:, None]
        return m.ag(len(v), Head=1) * t + m.ag(len(v), spine_03=1) * (1 - t)
    return ag


def sarkan_uc(m, desen, x0, y0, boy, en, zler, ag, kay=0.0, sacak=0.0, tohum=0.0, n=18, k=11):
    """Enseden inen örtü ucu. zler: [(t, z)]."""
    t, u = np.linspace(0, 1, n)[:, None], np.linspace(-1, 1, k)[None]
    p = np.stack([x0 + kay * t + u * en * (0.45 + 0.65 * yumusak(0, 0.7, t)), y0 - boy * t - 0.006 * u ** 2, ara(zler, t) + 0.006 * np.sin(u * 6 + tohum + 2 * t) * (0.5 + t)], -1)
    uv = np.stack(np.broadcast_arrays(u * en, t * boy), -1).reshape(-1, 2) / BOY[desen]
    m.ekle(p.reshape(-1, 3), izgara(n, k), uv, ag(p.reshape(-1, 3)), desen)
    if sacak:
        g = np.stack([p[-1], p[-1] - Y * sacak + Z * 0.003])
        uv = np.stack(np.broadcast_arrays((np.linspace(-1, 1, k) * en)[None] / BOY["Sacak"], np.array([[0.0], [1.0]])), -1).reshape(-1, 2)
        m.ekle(g.reshape(-1, 3), izgara(2, k), uv, ag(np.tile(p[-1], (2, 1))), "Sacak")


def pusi(m, b):
    p = sarik(m, 0.088, 0.112, -0.012, 1.737, 1.845, "Pusi", 0.015, 2.3)
    ag = bas_boyun_ag(m, 1.64, 1.50)
    sarkan_uc(m, "Pusi", -0.052, 1.712, 0.22, 0.036, [(0, -0.118), (0.25, -0.140), (0.6, -0.140), (1, -0.165)], ag, -0.018, 0.035, 0.4)
    sarkan_uc(m, "Pusi", -0.022, 1.710, 0.17, 0.032, [(0, -0.124), (0.3, -0.146), (1, -0.160)], ag, 0.012, 0.035, 2.0)
    # Alın hizasında sarkan püsküller
    a = np.linspace(-0.95, 0.95, 25)
    s = np.stack([np.interp(a, halka(121), p[1, :, e]) for e in range(3)], 1)
    g = np.stack([s, s - Y * 0.012 + birim(s * [1, 0, 1]) * 0.002])
    uv = np.stack(np.broadcast_arrays(np.linspace(0, 2.6, 25)[None], np.array([[0.0], [1.0]])), -1).reshape(-1, 2)
    m.ekle(g.reshape(-1, 3), izgara(2, 25), uv, m.ag(50, Head=1), "Sacak")


def cemedani(m, b):
    """Daha geniş sarılır; bir ucu omza iner."""
    sarik(m, 0.092, 0.116, -0.014, 1.728, 1.852, "Cemedani", 0.023, 2.6, 0.036, 1.1, dar=2.8)
    ag = bas_boyun_ag(m, 1.64, 1.50)
    sarkan_uc(m, "Cemedani", 0.060, 1.716, 0.30, 0.048, [(0, -0.118), (0.25, -0.142), (0.6, -0.150), (1, -0.182)], ag, 0.030, 0.0, 1.0, 22)


def klaw(m, b):
    """Dövme keçe başlık."""
    n, k = 30, 73
    t, a = np.linspace(0, 1, n)[:, None], halka(k)[None]
    y = 1.716 - 0.016 * (1 - np.cos(a)) / 2 + (1.868 - 1.716) * np.sin(t * np.pi / 2) ** 0.92
    r = np.cos(t * np.pi / 2) ** 0.42
    ek = 0.0115 + 0.0010 * np.sin(5 * a + 3 * t) + 0.0012 * np.sin(t * 19 + np.sin(a))
    p = oval(a, y, 0.083, 0.106, -0.012, ek * np.minimum(1, r * 2))
    p[..., 0] *= r
    p[..., 2] = -0.012 + (p[..., 2] + 0.012) * r
    p[:, -1] = p[:, 0]
    bas = lambda v: m.ag(len(v), Head=1)
    orgu(m, p, "Duz", bas)
    # Kıvrık kenar
    c = np.linspace(0, 1, 7)[:, None]
    ke = oval(a, 1.712 - 0.016 * (1 - np.cos(a)) / 2 + 0.026 * c, 0.083, 0.106, -0.012, 0.0125 + 0.0045 * np.sin(np.pi * c) ** 0.5)
    ke = np.concatenate([oval(a, 1.716 - 0.016 * (1 - np.cos(a)) / 2, 0.078, 0.101, -0.012)[None].reshape(1, k, 3), ke])
    ke[:, -1] = ke[:, 0]
    orgu(m, ke, "Duz", bas)


def erkek():
    m = Giysiler("halk_erkek.glb")
    b = Beden(m, ("Male_Peasant_Body",), ("Male_Peasant_Arms", "Male_Peasant_Body", "Skin_Arms"), ("Male_Peasant_Legs",))
    for ad, islev in (("gomlek", gomlek), ("sapik", sapik), ("yelek", yelek), ("kusak_erkek", kusak_erkek), ("pusi", pusi), ("cemedani", cemedani), ("klaw", klaw)):
        m.basla(ad)
        islev(m, b)
    m.basla("gomlek_sivali"); gomlek(m, b, sivali=True)
    m.basla("deri_onluk"); deri_onluk(m, b)
    m.basla("kusak_onluk"); kusak_erkek(m, b, True)
    m.basla("deri_bileklik"); deri_bileklik(m, b)
    m.basla("salvar"); salvar(m, b, False)
    m.basla("salvar_cizme"); salvar(m, b, True)
    for tur in ("carik", "yemeni", "cizme"):
        m.basla(tur + "_erkek"); ayakkabi(m, False, tur)
    return m


# ---------------------------------------------------------------- kadın

def etek_yaricapi(b, n):
    """Fistanın gövdesi; kuşak ve önlük de aynı yüzeye oturur."""
    ys = np.linspace(1.445, 0.105, n)
    t = b.govde(1.445, 0.105, n, 0.010, 121, en_cok=ara([(1.24, 0.20), (1.34, 0.136)], ys), yumusatma=3.2)
    al = yumusak(1.06, 0.70, ys)[:, None]
    t.r = np.maximum(t.r, ara([(0.10, 0.292), (0.45, 0.250), (0.80, 0.212), (0.95, 0.180), (1.03, 0.142), (1.09, 0.112), (1.16, 0.098), (1.25, 0.10)], ys)[:, None] * (0.90 + 0.10 * np.abs(np.sin(t.acilar))[None]))
    buz = 0.0050 * np.sin(t.acilar * 27 + 1.2 * np.sin(t.acilar * 4))[None] * yumusak(1.06, 1.00, ys)[:, None] * yumusak(0.55, 0.95, ys)[:, None]
    t.r = t.r + etek_kivrimi(n, t.acilar, 33, 0.030, 10) * al + buz
    t.r[:, -1] = t.r[:, 0]
    return t, ys


def etek_ag(b):
    """Kalçadan aşağısı bacağın önüne düşer: dizler kumaştan çıkmasın diye iki yan kendi bacağını neredeyse tam izler."""
    m = b.m

    def ag(v):
        y, w = v[:, 1], m.ag(len(v))
        in_ = 0.97 * yumusak(1.03, 0.80, y)
        sol = yumusak(-0.085, 0.085, v[:, 0])
        alt = 0.88 * yumusak(0.60, 0.28, y)
        w[:, m.k("pelvis")] = 1 - in_
        for ek, p in (("_l", sol), ("_r", 1 - sol)):
            w[:, m.k("thigh" + ek)] = in_ * p * (1 - alt)
            w[:, m.k("calf" + ek)] = in_ * p * alt
        ust = yumusak(1.02, 1.07, y)[:, None]
        # Omuz başı kolla aynı ağırlığı taşır, dikiş açılmaz
        om = (yumusak(0.100, 0.125, np.abs(v[:, 0])) * yumusak(1.27, 1.33, y))[:, None]
        return (b.ag(v) * (1 - om) + b.ag(v, True) * om) * ust + w * (1 - ust)
    return ag


YAKA_K = (1.468, 0.010, 0.063, 0.064, -0.068)


def fistan(m, b):
    """Bileğe inen, belden büzgülü, uzun kollu elbise."""
    n = 64
    t, ys = etek_yaricapi(b, n)
    ag = etek_ag(b)
    p = giydir(m, b, t, "Kadife", ag, 0.0, YAKA_K, 4, (1.35, 1.25))
    # Fistanın altına giyilen şalvarın görünen bacakları
    for yan in (1, -1):
        y = np.linspace(0.62, 0.30, 13)[:, None]
        a = halka(19)[None]
        r = ara([(0.30, 0.054), (0.36, 0.062), (0.62, 0.060)], y) + 0.003 * np.sin(5 * a + y * 14)
        h = np.stack([yan * 0.088 + np.sin(a) * r, y + 0 * a, ara([(0.30, -0.075), (0.56, -0.052), (0.80, -0.030)], y) + np.cos(a) * r * 1.05], -1)
        e = "_l" if yan > 0 else "_r"
        bal = yumusak(0.64, 0.50, h[..., 1].reshape(-1))[:, None]
        orgu(m, h, "Astar", m.ag(h.size // 3, **{"thigh" + e: 1.0}) * (1 - bal) + m.ag(h.size // 3, **{"calf" + e: 1.0}) * bal)
    s_ = lambda y: (1.445 - np.asarray(y)) / 1.340 * (n - 1)
    cevre_seridi(m, t, s_(0.140), halka(121), "Isleme", 0.0080, ag, 1.15, 0.18)
    yz = Yuzey(p, t.acilar)
    sr = np.linspace(1.0, 6 + float(s_(1.13)), 34)
    # Göğüste bele inen işlemeli açıklık
    kenar_seridi(m, yz, sr, 0.0 * sr, "Isleme", 0.0040, ag, np.interp(sr, [1, 6, sr[-1]], [0.24, 0.22, 0.17])[:, None], 0.16, True)
    dik_yaka(m, "Isleme", YAKA_K, 0.040, 0.009, lambda n: m.ag(n, neck_01=0.5, spine_03=0.5), 0.026, 2)
    for yan in (1, -1):
        k = kol(m, b, yan, 0.095, 0.566, "Kadife", 0.011, 0.044, 0.016, 30, 0.0035, 0.088, 0.002)
        cevre_seridi(m, k, 28.0, halka(49), "Isleme", 0.0030, lambda v: b.ag(v, True), 0.8, 0.10)
        uc, _ = k.yuzeyde(np.array([[29.0], [29.0], [26.5]]) * np.ones((1, 49)), halka(49)[None] * np.ones((3, 1)), np.array([[0.0], [-0.004], [-0.010]]))
        orgu(m, uc, "Kadife", lambda v: b.ag(v, True))
    # Eller: hazır kolun bilekten sonrası, ten renginde
    v, f, w, _ = m.mesh("Female_Peasant_Arms")
    f = f[(np.abs(v[:, 0])[f] > 0.548).all(1)]
    tut, f = np.unique(f, return_inverse=True)
    yv, yf, _, yuv = m.mesh("Superhero_Female")
    boyun = yuv[np.argmin(np.linalg.norm(yv - np.array([0.030, 1.515, -0.040]), axis=1))]
    m.ekle(v[tut], f.reshape(-1, 3), boyun + 0.012 * (v[tut][:, [1, 2]] - v[tut][:, [1, 2]].mean(0)) / 0.05, w[tut], "Ten")


def fistan_cocuk(m, b):
    """Kız çocuğunun fistanı: aynı kesim, önü düz."""
    fistan(m, b)
    for p in m.parcalar:
        x, y, z = p.v.T
        on = yumusak(0.0, 0.03, z) * yumusak(0.155, 0.125, np.abs(x)) * yumusak(1.06, 1.16, y)
        yer = (1.10, 1.20, 1.275, 1.325, 1.375, 1.45)
        p.v[:, 2] = z * (1 + on * (np.interp(y, yer, (0.086, 0.080, 0.071, 0.064, 0.055, 0.043)) / np.interp(y, yer, (0.090, 0.103, 0.108, 0.101, 0.076, 0.045)) - 1))


def kusak_kadin(m, b):
    t, _ = etek_yaricapi(b, 64)
    t.r = cv2.GaussianBlur(np.hstack([t.r[:, :-1]] * 3).astype(np.float32), (0, 0), sigmaX=5, sigmaY=1.0)[:, 120:241].astype(float)
    ag = etek_ag(b)
    sarma(m, b, t, 1.115, 1.005, "Kusak", ag, 0.011, 3, 0.009, egim=0.008, tohum=2)
    yz = lambda y, a, ek: t.yuzeyde((1.445 - y) / 1.340 * 63, a, ek + 0.008)[0]
    ucgen(m, yz, -0.80, 1.045, 0.30, 0.62, "Kusak", ag, tohum=3)


def onluk(m, b):
    """Belden dize inen iş önlüğü."""
    t, _ = etek_yaricapi(b, 64)
    n, k = 34, 39
    y = np.linspace(1.060, 0.400, n)[:, None]
    u = np.linspace(-1, 1, k)[None]
    g = ara([(0.40, 0.78), (0.80, 0.80), (0.98, 0.86), (1.06, 0.90)], y)
    r = t.r.copy()
    t.r = np.maximum(r, cv2.GaussianBlur(np.hstack([r[:, :-1]] * 3).astype(np.float32), (0, 0), sigmaX=4, sigmaY=1.0)[:, 120:241].astype(float))
    p, _ = t.yuzeyde((1.445 - y) / 1.340 * 63 * np.ones((1, k)), u * g, 0.017 + 0.003 * np.sin(u * 13) * yumusak(1.0, 0.7, y))
    ag = etek_ag(b)
    w = ag_yumusat(ag(p.reshape(-1, 3)), n, k, 3, False)
    orgu(m, p, "Cicek", w, 0.0025)
    yz = Yuzey(p, np.linspace(0, 1, k) * TAU)
    kenar_seridi(m, yz, n - 2.2, np.linspace(0.02, 0.98, 60) * TAU, "Isleme", 0.0045, ag, 0.9, 0.14)
    a = halka(121)[None]
    yy = np.array([1.072, 1.066, 1.048, 1.042])[:, None]
    q, _ = t.yuzeyde((1.445 - yy) / 1.340 * 63 * np.ones((1, 121)), a * np.ones((4, 1)), np.array([[0.004], [0.010], [0.010], [0.004]]))
    orgu(m, q, "Cicek", ag)


KB = (0.080, 0.101, -0.060)  # Kadın başının ölçüsü: yarı en, yarı boy, orta z


def ortu(m, b, hatlar, desen, k=81, n=46, tepe=1.762, bosluk=0.013, yan_y=1.475, arka_y=1.300, on=1.45, kivrim=0.006, duz=False):
    """Başı örtüp omuza ve sırta inen tülbent. hatlar: yükseklik -> yüzün iki yanında açık kalan yarı açı."""
    u = np.linspace(-1, 1, k)[None]
    arka = np.pi + u * np.pi
    t = np.linspace(0, 1, n)[:, None]
    etek = yan_y + (arka_y - yan_y) * yumusak(on, 0.35, np.abs(u) * np.pi)
    # Üstte sıralar tepeye yakın, altta omuza kadar
    y = tepe - (tepe - etek) * t ** 1.15
    ac = ara(hatlar, y)
    a = np.pi + u * (np.pi - ac)
    h = np.clip((y - 1.655) / (tepe - 1.655), 0, 1)
    r = np.sqrt(np.clip(1 - h ** 2.6, 0, 1)) if not duz else np.ones_like(h)
    bas_p = oval(a, y, KB[0], KB[1], KB[2], 0)
    rb = np.hypot(bas_p[..., 0], bas_p[..., 2] - KB[2]) * r + bosluk * np.minimum(1, r * 3)
    # Boyundan aşağıda omuz ve sırt
    o = np.stack([0 * y, y, np.full_like(y, KB[2])], -1)
    yon = np.stack([np.sin(a), 0 * a, np.cos(a)], -1)
    gv, gf = np.vstack([b.v, b.kv]), np.vstack([b.gf, b.kf + len(b.v)])
    sec = y < 1.50
    om = np.zeros_like(y)
    om[sec] = np.nan_to_num(isin(o[sec], yon[sec], gv, gf), nan=0)
    om = np.minimum(om, 0.215)
    om = cv2.GaussianBlur(om.astype(np.float32), (0, 0), 1.6, borderType=cv2.BORDER_REPLICATE).astype(float)
    dus = yumusak(1.60, 1.46, y)
    r_ = np.maximum(rb * (1 - 0.10 * np.exp(-((y - 1.57) / 0.03) ** 2)), (om + 0.022) * dus)
    r_ = cv2.GaussianBlur(r_.astype(np.float32), (0, 0), 1.1, borderType=cv2.BORDER_REPLICATE).astype(float)
    r_[0] = 0  # Yumuşatma tepeyi açmasın
    r_ += kivrim * yumusak(1.66, 1.50, y) * (np.sin(u * 17) + 0.6 * np.sin(u * 29 + 3 * t))
    p = np.stack([np.sin(a) * r_, y, KB[2] + np.cos(a) * r_], -1)
    v = p.reshape(-1, 3)
    w = bas_boyun_ag(m, 1.56, 1.45)(v)
    govde = b.ag(v)
    s = yumusak(1.47, 1.40, v[:, 1])[:, None]
    orgu(m, p, desen, ag_yumusat(w * (1 - s) + govde * s, n, k, 4, False), adim=(1.3, 1.25), uv=np.stack([a / TAU * 0.62, y * np.ones_like(a)], -1).reshape(-1, 2) / BOY[desen])
    return p


def oya(m, hat, w, desen="Sacak", boy=0.016):
    """Örtünün kenarındaki ince püskül ya da iğne oyası."""
    uz = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(hat, axis=0), axis=1))]) / 0.055
    dis = np.cross(birim(np.gradient(hat, axis=0)), birim((hat - np.array([0, 0, KB[2]])) * [1, 0, 1]))
    dis = dis * np.sign((dis * -Y).sum(1) + 1e-6)[:, None]
    g = np.stack([hat, hat + birim(dis) * boy])
    m.ekle(g.reshape(-1, 3), izgara(2, len(hat)), np.stack(np.broadcast_arrays(uz[None], np.array([[0.0], [1.0]])), -1).reshape(-1, 2), np.tile(w(hat), (2, 1)), desen)


def bas_bagi(m, y0, y1, desen, ek, kat=2.0, k=97, tohum=0.0, yatik=0.022):
    """Alından enseye dolanan bükülü puşi."""
    n = 18
    t, a = np.linspace(0, 1, n)[:, None], halka(k)[None]
    y = y1 + (y0 - y1) * t - yatik * (1 - np.cos(a)) / 2
    faz = t * kat + 0.35 * np.sin(a + tohum)
    f = np.abs(np.sin(np.pi * faz)) ** 0.6
    kab = np.sin(np.pi * t) ** 0.5
    p = oval(a, y, KB[0], KB[1], KB[2], ek - 0.004 + (0.008 + 0.006 * f + 0.0016 * np.sin(faz * 13 + 2 * a)) * kab)
    p[:, -1] = p[:, 0]
    uv = np.stack(np.broadcast_arrays(a / TAU * round(0.6 / BOY[desen]), (t * 0.07 + 0.02 * faz) / BOY[desen]), -1).reshape(-1, 2)
    orgu(m, p, desen, m.ag(n * k, Head=1), uv=uv, adim=(1.2, 1.5))
    return p


def on_sac(m, y0=1.722):
    """Örtünün altından görünen, ortadan ayrılmış saç."""
    n, k = 12, 73
    t, a = np.linspace(0, 1, n)[:, None], np.linspace(-np.pi, np.pi, k)[None]
    alt = np.interp(np.abs(a), [0, 0.5, 1.0, 1.35, 1.75, 2.2, 2.6, np.pi], [1.700, 1.690, 1.664, 1.640, 1.622, 1.590, 1.572, 1.566])
    y = alt * (1 - t) + y0 * t
    tel = np.sin(np.abs(a) * 34 + 5 * t * np.cos(a))
    p = oval(a, y, 0.0745, 0.0965, KB[2], 0.0030 + 0.0012 * tel - 0.004 * np.exp(-(a / 0.035) ** 2) - 0.004 * (1 - yumusak(0, 0.25, t)))
    p[..., 2] += 0.022 * yumusak(1.64, 1.58, y) * yumusak(1.7, 2.6, np.abs(a))
    # Tepeye doğru örtüyle birlikte kapanır
    r = np.sqrt(np.clip(1 - (np.clip((y - 1.655) / 0.107, 0, 1)) ** 2.6, 0, 1))
    p[..., 0] *= r
    p[..., 2] = KB[2] + (p[..., 2] - KB[2]) * r
    m.ekle(p.reshape(-1, 3), izgara(n, k), izgara_uv(p, BOY["Sac"]), m.ag(n * k, Head=1), "Sac")


def belik(m, b, yan, y1=1.18):
    """Omuzdan göğse inen saç örgüsü."""
    hat = yol([[yan * 0.070, 1.600, -0.085], [yan * 0.078, 1.545, -0.080], [yan * 0.092, 1.480, -0.030], [yan * 0.088, 1.420, 0.030], [yan * 0.080, 1.330, 0.062], [yan * 0.072, y1, 0.078]], 60)
    # Göğsün üstünde dursun
    o = np.stack([0 * hat[:, 0], hat[:, 1], np.full(len(hat), -0.05)], 1)
    d = hat - o
    uz = np.linalg.norm(d, axis=1)
    r = np.nan_to_num(isin(o, birim(d), np.vstack([b.v, b.kv]), np.vstack([b.gf, b.kf + len(b.v)])), nan=0)
    sec = hat[:, 1] < 1.47
    uz = np.where(sec, np.maximum(uz, r + 0.026), uz)
    hat = o + birim(d) * uz[:, None]
    hat = np.stack([np.convolve(np.pad(hat[:, e], 3, mode="edge"), np.ones(7) / 7, "valid") for e in range(3)], 1)
    t = birim(np.gradient(hat, axis=0))
    n = birim(np.cross(t, X))
    y = np.cross(t, n)
    s = np.linspace(0, 1, 60)
    kal = 0.0105 * (1 - 0.45 * s)
    w = bas_boyun_ag(m, 1.58, 1.46)
    for i in range(3):
        f = s * 30 + i * TAU / 3
        c = hat + y * (np.sin(f) * kal * 0.75)[:, None] + n * (np.sin(2 * f) * kal * 0.45)[:, None]
        v, fc, uv, sr = supur(c, kal * 0.78, 6)
        g = np.where((c[:, 1] < 1.44)[:, None], b.ag(c), w(c))
        g = np.stack([np.convolve(np.pad(g[:, e], 4, mode="edge"), np.ones(9) / 9, "valid") for e in range(g.shape[1])], 1)
        m.ekle(v, fc, uv * [1, 20], g[sr], "Sac")
    v, fc, uv, sr = supur(hat[-5:] - Y * np.linspace(0, 0.012, 5)[:, None], 0.0075, 8)
    m.ekle(v, fc, uv, b.ag(hat[-5:])[sr], "Pusi")


def lacik(m, b):
    """Saçı örten beyaz tülbent, üstüne dolanan puşi."""
    p = ortu(m, b, [(1.30, 1.45), (1.46, 1.30), (1.52, 1.22), (1.58, 1.12), (1.64, 0.98), (1.685, 0.72), (1.712, 0.30), (1.722, 0.0), (1.80, 0.0)], "Duz")
    w = bas_boyun_ag(m, 1.56, 1.45)
    oya(m, p[-1], w, boy=0.012)
    bas_bagi(m, 1.698, 1.742, "Pusi", 0.016)


def yazma(m, b):
    """Enseden bağlanan çiçekli yazma, kenarı oyalı; altından saç ve belikler görünür."""
    k, n = 81, 30
    u, t = np.linspace(-1, 1, k)[None], np.linspace(0, 1, n)[:, None]
    a = u * np.pi
    kenar = 1.709 - 0.121 * yumusak(0.18, 0.95, np.abs(u)) ** 1.05
    y = 1.762 + (kenar - 1.762) * np.sin(t * np.pi / 2) ** 1.4
    h = np.clip((y - 1.655) / 0.107, 0, 1)
    r = np.sqrt(np.clip(1 - h ** 2.6, 0, 1))
    q = oval(a, y, KB[0], KB[1], KB[2], 0.013)
    q[..., 0] *= r
    q[..., 2] = KB[2] + (q[..., 2] - KB[2]) * r
    ense = yumusak(1.64, 1.59, y) * yumusak(0.55, 1.0, np.abs(u))
    q[..., 2] += 0.022 * ense
    q += birim(q - np.array([0, 1.66, KB[2]])) * (0.0022 * np.sin(u * 23 + 5 * t) * yumusak(0.35, 0.9, np.abs(u)))[..., None]
    q[:, -1] = q[:, 0]
    bas = lambda v: m.ag(len(v), Head=1)
    orgu(m, q, "Cicek", bas, uv=np.stack(np.broadcast_arrays(np.sin(a) * (0.3 + t) * 0.12, -np.cos(a) * (0.3 + t) * 0.14), -1).reshape(-1, 2) / BOY["Cicek"])
    oya(m, q[-1], bas, boy=0.010)
    # Ensedeki düğüm ve uçları
    ag = bas_boyun_ag(m, 1.60, 1.47)
    v, f, uv, _ = supur([[-0.018, 1.588, -0.146], [-0.008, 1.590, -0.156], [0.008, 1.590, -0.156], [0.018, 1.588, -0.146]], np.array([0.008, 0.014, 0.014, 0.008]), 12)
    m.ekle(v, f, uv * [0.3, 1.5], bas(v), "Cicek")
    zl = [(0, -0.148), (0.3, -0.172), (0.7, -0.176), (1, -0.186)]
    sarkan_uc(m, "Cicek", -0.012, 1.586, 0.13, 0.030, zl, ag, -0.022, 0.012, 0.5, 12, 9)
    sarkan_uc(m, "Cicek", 0.012, 1.586, 0.11, 0.028, zl, ag, 0.026, 0.012, 2.5, 12, 9)
    on_sac(m)
    for yan in (1, -1):
        belik(m, b, yan)


def kofi(m, b):
    """Fese benzeyen başlık: çevresinde puşi, alnında altın dizisi, arkasında tülbent."""
    n, k = 22, 73
    a = halka(k)[None]
    bas = lambda v: m.ag(len(v), Head=1)
    prof = np.array([(1.700, 1.10), (1.730, 1.10), (1.758, 1.09), (1.782, 1.06), (1.794, 1.03), (1.800, 0.97), (1.802, 0.70), (1.803, 0.35), (1.803, 0.0)])
    s = np.linspace(0, len(prof) - 1, n)
    y, r = np.interp(s, np.arange(len(prof)), prof[:, 0])[:, None], np.interp(s, np.arange(len(prof)), prof[:, 1])[:, None]
    p = oval(a, y - 0.018 * (1 - np.cos(a)) / 2 * np.clip((1.80 - y) / 0.1, 0, 1), KB[0], KB[1], KB[2])
    p[..., 0] *= r
    p[..., 2] = KB[2] + (p[..., 2] - KB[2]) * r
    p[:, -1] = p[:, 0]
    orgu(m, p, "Astar", bas)
    bas_bagi(m, 1.700, 1.748, "Pusi", 0.018, 2.0, tohum=1.0)
    # Tülbent kofinin tepesinden arkaya iner
    tul = ortu(m, b, [(1.30, 1.90), (1.50, 1.95), (1.58, 1.95), (1.66, 1.85), (1.78, 1.70)], "Duz", k=71, n=44, tepe=1.768, bosluk=0.014, arka_y=1.22, yan_y=1.44, duz=True)
    oya(m, tul[-1], bas_boyun_ag(m, 1.56, 1.45), boy=0.012)
    # Alın altınları ve yandan sarkan diziler
    for y0, adet, r_ in ((1.704, 19, 0.0068), (1.692, 18, 0.0056)):
        ac = np.linspace(-1.05, 1.05, adet)
        c = oval(ac, y0 - 0.010 * np.sin(ac) ** 2, KB[0], KB[1], KB[2], 0.0165 if adet == 19 else 0.0135)
        d = birim((c - np.array([0, 0, KB[2]])) * [1, 0, 1])
        for q, e in zip(c, d):
            v, f, uv, _ = supur([q - e * 0.0008, q + e * 0.0008], r_, 10)
            m.ekle(v, f, uv * 0.3, bas(v), "Altin")
    for yan in (1, -1):
        for i in range(6):
            q = oval(np.array([yan * 1.22]), np.array([1.690 - 0.0125 * i]), KB[0], KB[1], KB[2], 0.013 - 0.0008 * i)[0]
            e = birim(np.array([yan, 0, 0.35]))
            v, f, uv, _ = supur([q - e * 0.0008, q + e * 0.0008], 0.0058, 10)
            m.ekle(v, f, uv * 0.3, bas(v), "Altin")
    on_sac(m)
    for yan in (1, -1):
        belik(m, b, yan, 1.22)


def kadin():
    m = Giysiler("halk_kadin.glb")
    b = Beden(m, ("Female_Peasant_Body",), ("Female_Peasant_Arms",), ("Female_Peasant_Legs",), ((0.7, -0.045), (0.95, -0.045), (1.1, -0.020), (1.25, -0.022), (1.40, -0.062), (1.50, -0.070)))
    for ad, islev in (("fistan", fistan), ("fistan_cocuk", fistan_cocuk), ("kusak_kadin", kusak_kadin), ("onluk", onluk), ("lacik", lacik), ("yazma", yazma), ("kofi", kofi)):
        m.basla(ad)
        islev(m, b)
    for tur in ("carik", "yemeni"):
        m.basla(tur + "_kadin"); ayakkabi(m, True, tur)
    return m


if __name__ == "__main__":
    for is_ in sys.argv[1:] or ("doku", "erkek", "kadin"):
        if is_ == "doku":
            doku()
        else:
            globals()[is_]().yaz_giysiler(os.path.join(KOK, f"kiyafet_{is_}.glb"))
