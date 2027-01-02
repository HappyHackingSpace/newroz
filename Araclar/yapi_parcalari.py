"""
Şehrin yapı parçalarını kurar (#301): köşe taşı, pencere, kapı, kemer taşları, silme, konsol, cumba, dam...
Çıktı Kaynaklar/Modeller/yapi/*.glb; oyuna Araclar/yapi_kur.py aktarır, Source/Newroz/SurCity.cpp dizer.

  pip install numpy
  python Araclar/yapi_parcalari.py

Ölçüler metre. x sağ, y yukarı, z yapının dışına doğru: haritadaki yerel eksenlerin aynısı. Duvara takılan parçanın
arkası z = 0'da, altı y = 0'dadır. Duvarlar dolu küp olduğu için pencere ve kapı içeri oyulmaz: sövesi dışarı taşar,
ahşabı ve camı geride kalır, gölge aradaki derinliği verir.
"""
import json
import math
import os
import struct

import numpy as np

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CIKTI = os.path.join(KOK, "Kaynaklar", "Modeller", "yapi")
# Kesme bazalt dokusunun (stone_wall_05) bir sırası: 2,055 m'de sekiz sıra
SIRA = 2.055 / 8
# Dokunun bir tekrarı kaç metre
TEKRAR = {"Bazalt": 2.0, "Tas": 2.0, "Ahsap": 1.6, "Acik": 1.6, "Toprak": 2.6, "Bez": 0.4, "Kerpic": 1.4, "Kilim": 1.0}


# Aynı çizim çağrısına giren yüzeyler: (malzeme yuvası, köşe renginin mavisi). Mavi, yuvanın içinde hangi yüzey olduğunu söyler.
# Her yuva her parçada ayrı bir çizim demek; telefonda sayıları parçaların üçgeninden pahalıdır.
YUVA = {"Bazalt": ("Tas", 0.0), "Tas": ("Tas", 1.0), "Ahsap": ("Ahsap", 0.0), "Acik": ("Ahsap", 1.0),
        "Cam": ("Duz", 0.0), "Demir": ("Duz", 1 / 3), "Comlek": ("Duz", 2 / 3), "Bakir": ("Duz", 1.0)}


def birim(v):
    return v / max(np.linalg.norm(v), 1e-12)


class Parca:
    def __init__(self, ad, tohum=1):
        self.ad = ad
        self.r = np.random.default_rng(tohum)
        self.agi = {}
        self.ton = 0.5

    # ------------------------------------------------------------ temel
    def yuz(self, mal, noktalar, normal=None, golge=1.0, damar=None, kay=None):
        """Dışbükey düz yüz. normal yüzün baktığı yandır; damar dokunun x eksenidir (ahşabın lifi)."""
        p = np.asarray(noktalar, float)
        n = np.zeros(3)
        for i in range(len(p)):
            n += np.cross(p[i], p[(i + 1) % len(p)])
        if np.linalg.norm(n) < 1e-10:
            return
        n = birim(n)
        g = np.broadcast_to(np.asarray(golge, float), len(p))
        if normal is not None and np.dot(n, normal) < 0:
            p, n, g = p[::-1], -n, g[::-1]
        if damar is None:
            damar = (1, 0, 0) if abs(n[0]) < 0.9 else (0, 0, 1)
        u = np.asarray(damar, float)
        u = u - n * np.dot(u, n)
        if np.linalg.norm(u) < 0.1:
            u = np.cross(n, (0.3, 1, 0.2))
        u = birim(u)
        w = np.cross(n, u)
        t = TEKRAR.get(mal, 1.0)
        kay = np.zeros(2) if kay is None else kay
        uv = np.stack([p @ u, -(p @ w)], 1) / t + kay
        self.ton = float(kay[0]) % 1 if kay.any() else 0.5
        self.ekle(mal, p, np.repeat(n[None], len(p), 0), uv, g, [(0, i, i + 1) for i in range(1, len(p) - 1)])

    def ekle(self, mal, p, n, uv, g, f):
        a = self.agi.setdefault(mal, [[], [], [], [], [], 0, []])
        for liste, x in zip(a[:4], (p, n, uv, g)):
            liste.append(np.asarray(x, float))
        a[6].append(np.full(len(p), self.ton))
        self.ton = 0.5
        a[4].append(np.asarray(f, int) + a[5])
        a[5] += len(p)

    def levha(self, mal, kose, z0, z1, pah=0.01, damar=None, dip=0.5, arka=False, oynat=0.0):
        """Duvara yapışık taş ya da tahta: xy'de dışbükey çokgen (saat yönünün tersi), önü pahlı."""
        k = np.asarray(kose, float)
        if np.cross(k[1] - k[0], k[2] - k[1]) < 0:
            k = k[::-1]
        z1 = z1 + (self.r.random() - 0.5) * 2 * oynat
        orta = k.mean(0)
        N = len(k)
        # Her kenar içeri pah kadar çekilir, köşe iki kenarın kesişimidir
        ic = []
        for i in range(N):
            a, b, c = k[i - 1], k[i], k[(i + 1) % N]
            d1, d2 = (b - a) / max(np.linalg.norm(b - a), 1e-9), (c - b) / max(np.linalg.norm(c - b), 1e-9)
            n1, n2 = np.array([-d1[1], d1[0]]), np.array([-d2[1], d2[0]])
            m = n1 + n2
            ic.append(b + m * pah / max(np.dot(m, n1), 0.35))
        ic = np.asarray(ic)
        kay = self.r.random(2)
        uc = lambda q, z: np.array([q[0], q[1], z])
        self.yuz(mal, [uc(q, z1) for q in ic], (0, 0, 1), 1.0, damar, kay)
        for i in range(N):
            j = (i + 1) % N
            yon = np.append((k[i] + k[j]) / 2 - orta, 0)
            self.yuz(mal, [uc(ic[i], z1), uc(ic[j], z1), uc(k[j], z1 - pah), uc(k[i], z1 - pah)], yon + (0, 0, 1e-3), (1, 1, .9, .9), damar, kay)
            self.yuz(mal, [uc(k[i], z1 - pah), uc(k[j], z1 - pah), uc(k[j], z0), uc(k[i], z0)], yon, (.9, .9, dip, dip), damar, kay)
        if arka:
            self.yuz(mal, [uc(q, z0) for q in k], (0, 0, -1), dip, damar, kay)

    def dik(self, mal, x0, y0, x1, y1, z0, z1, **s):
        self.levha(mal, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], z0, z1, **s)

    def blok(self, mal, a, b, pah=0.01, damar=None, golge=1.0, alt=True):
        """Bütün kenarları pahlı kutu: a ve b karşılıklı köşeler."""
        a, b = np.minimum(a, b).astype(float), np.maximum(a, b).astype(float)
        o, h = (a + b) / 2, (b - a) / 2
        pah = min(pah, h.min() * 0.6)
        kay = self.r.random(2)
        eks = np.eye(3)
        for i in range(3):
            j, k = (i + 1) % 3, (i + 2) % 3
            for s in (-1, 1):
                if not alt and i == 1 and s < 0:
                    continue
                c = o + eks[i] * s * h[i]
                u, v = eks[j] * (h[j] - pah), eks[k] * (h[k] - pah)
                self.yuz(mal, [c - u - v, c + u - v, c + u + v, c - u + v], eks[i] * s, golge, damar, kay)
            for s in (-1, 1):
                for t in (-1, 1):
                    u = eks[i] * (h[i] - pah)
                    p = o + eks[j] * s * h[j] + eks[k] * t * (h[k] - pah)
                    q = o + eks[j] * s * (h[j] - pah) + eks[k] * t * h[k]
                    self.yuz(mal, [p - u, p + u, q + u, q - u], eks[j] * s + eks[k] * t, golge, damar, kay)
        for s in np.array(np.meshgrid((-1, 1), (-1, 1), (-1, 1))).T.reshape(-1, 3):
            self.yuz(mal, [o + s * (h - pah * (1 - eks[i])) for i in range(3)], s, golge, damar, kay)

    def cekme(self, mal, kesit, x0, x1, uclar=True, golge=None):
        """Silme: (z, y) kesiti x boyunca çekilir. Kesit alttan yukarı, dış yüz boyunca verilir."""
        k = np.asarray(kesit, float)
        ic = np.array([k[:, 0].min() - 0.5, k[:, 1].mean()])
        g = np.ones(len(k)) if golge is None else np.asarray(golge, float)
        kay = self.r.random(2)
        for i in range(len(k) - 1):
            yon2 = np.array([k[i + 1][1] - k[i][1], -(k[i + 1][0] - k[i][0])])
            if np.dot(yon2, (k[i] + k[i + 1]) / 2 - ic) < 0:
                yon2 = -yon2
            a, b = k[i], k[i + 1]
            self.yuz(mal, [(x0, a[1], a[0]), (x1, a[1], a[0]), (x1, b[1], b[0]), (x0, b[1], b[0])], (0, yon2[1], yon2[0]), (g[i], g[i], g[i + 1], g[i + 1]), None, kay)
        if uclar:
            arka = k[:, 0].min()
            tam = [(arka, k[0][1])] + [tuple(q) for q in k] + [(arka, k[-1][1])]
            m = np.mean(tam, 0)
            for x, s in ((x0, -1), (x1, 1)):
                for i in range(len(tam)):
                    a, b = tam[i], tam[(i + 1) % len(tam)]
                    self.yuz(mal, [(x, m[1], m[0]), (x, a[1], a[0]), (x, b[1], b[0])], (s, 0, 0), .8, None, kay)

    def torna(self, mal, profil, orta=(0, 0, 0), n=16, golge=None, yumusak=40, oran=(1, 1)):
        """(yarıçap, y) profilini dikey eksende döndürür; yumusak dereceden keskin köşe sert kalır."""
        q = np.asarray(profil, float)
        g = np.ones(len(q)) if golge is None else np.asarray(golge, float)
        aci = np.linspace(0, 2 * np.pi, n + 1)
        d = np.diff(q, axis=0)
        egim = np.stack([d[:, 1], -d[:, 0]], 1) / np.maximum(np.linalg.norm(d, axis=1), 1e-9)[:, None]
        boy = np.r_[0, np.cumsum(np.linalg.norm(d, axis=1))]
        t = TEKRAR.get(mal, 1.0)
        cevre = max(1, round(2 * np.pi * q[:, 0].max() / t)) if q[:, 0].max() > 0.3 else 2 * np.pi * q[:, 0].max() / t
        for i in range(len(d)):
            if np.linalg.norm(d[i]) < 1e-9:
                continue
            nn = []
            for uc, kom in ((i, i - 1), (i + 1, i + 1)):
                e = egim[i].copy()
                if 0 <= kom < len(d) and np.dot(egim[i], egim[kom]) > math.cos(math.radians(yumusak)):
                    e = e + egim[kom]
                nn.append(e / np.linalg.norm(e))
            P, N, U, G = [], [], [], []
            for uc, e in ((i, nn[0]), (i + 1, nn[1])):
                for k, a in enumerate(aci):
                    P.append((orta[0] + q[uc, 0] * math.sin(a) * oran[0], orta[1] + q[uc, 1], orta[2] + q[uc, 0] * math.cos(a) * oran[1]))
                    N.append((math.sin(a) * e[0], e[1], math.cos(a) * e[0]))
                    U.append((k / n * cevre, -boy[uc] / t))
                    G.append(g[uc])
            m = n + 1
            F = []
            for k in range(n):
                F += [(k, k + 1, m + k + 1), (k, m + k + 1, m + k)]
            P, N = np.array(P), np.array(N)
            # Alınlık: yüz dışarı bakmıyorsa çevir
            a, b, c = F[0] if q[i, 0] > 1e-6 else F[1]
            if np.dot(np.cross(P[b] - P[a], P[c] - P[a]), N[a] + N[b] + N[c]) < 0:
                F = [(x, z, y) for x, y, z in F]
            self.ekle(mal, P, N, U, G, F)

    def cubuk(self, mal, a, b, r, n=6, golge=1.0):
        """İki nokta arasında ince yuvarlak çubuk."""
        a, b = np.asarray(a, float), np.asarray(b, float)
        e = birim(b - a)
        u = birim(np.cross(e, (0.31, 0.2, 0.93) if abs(e[2]) < 0.9 else (1, 0, 0)))
        v = np.cross(e, u)
        P, N, U = [], [], []
        for uc, t in ((a, 0), (b, np.linalg.norm(b - a))):
            for k in range(n + 1):
                d = u * math.cos(2 * math.pi * k / n) + v * math.sin(2 * math.pi * k / n)
                P.append(uc + d * r), N.append(d), U.append((t, k / n * 0.1))
        F = []
        for k in range(n):
            F += [(k, k + 1, n + 1 + k + 1), (k, n + 1 + k + 1, n + 1 + k)]
        P, N = np.array(P), np.array(N)
        if np.dot(np.cross(P[F[0][1]] - P[F[0][0]], P[F[0][2]] - P[F[0][0]]), N[0]) < 0:
            F = [(x, z, y) for x, y, z in F]
        self.ekle(mal, P, N, U, np.full(len(P), golge), F)
        for uc, s in ((a, -1), (b, 1)):
            self.yuz(mal, [uc + (u * math.cos(2 * math.pi * k / n) + v * math.sin(2 * math.pi * k / n)) * r for k in range(n)], e * s, golge)

    def ortu(self, mal, f, nx, nz, x0, x1, z0, z1, golge=None, cift=False):
        """y = f(x, z) yüzeyi, yumuşak gölgeli. cift: altı da çizilir."""
        X, Z = np.meshgrid(np.linspace(x0, x1, nx + 1), np.linspace(z0, z1, nz + 1))
        Y = f(X, Z)
        e = 1e-3
        N = np.stack([-(f(X + e, Z) - f(X - e, Z)) / (2 * e), np.ones_like(X), -(f(X, Z + e) - f(X, Z - e)) / (2 * e)], -1)
        N /= np.linalg.norm(N, axis=-1, keepdims=True)
        t = TEKRAR.get(mal, 1.0)
        P, U = np.stack([X, Y, Z], -1).reshape(-1, 3), np.stack([X, Z], -1).reshape(-1, 2) / t
        G = np.ones(len(P)) if golge is None else golge(X, Z).ravel()
        F = []
        for j in range(nz):
            for i in range(nx):
                a = j * (nx + 1) + i
                F += [(a, a + nx + 1, a + nx + 2), (a, a + nx + 2, a + 1)]
        self.ekle(mal, P, N.reshape(-1, 3), U, G, F)
        if cift:
            self.ekle(mal, P - (0, 0.01, 0), -N.reshape(-1, 3), U, G * 0.8, [(a, c, b) for a, b, c in F])

    # ------------------------------------------------------------ çıktı
    def yaz(self):
        ikili, gor, eri, prim, mal = b"", [], [], [], []
        def koy(x, tur, hedef, tip, sinir=False):
            nonlocal ikili
            b = x.tobytes()
            gor.append({"buffer": 0, "byteOffset": len(ikili), "byteLength": len(b), "target": hedef})
            ikili += b + b"\0" * (-len(b) % 4)
            e = {"bufferView": len(gor) - 1, "componentType": tur, "count": len(x) if x.ndim > 1 else x.size, "type": tip}
            if sinir:
                e["min"], e["max"] = x.min(0).tolist(), x.max(0).tolist()
            eri.append(e)
            return len(eri) - 1
        ucgen = 0
        yuvalar = {}
        for ad, (p, n, uv, g, f, _, ton) in self.agi.items():
            p, n, uv, g, f, ton = (np.concatenate(x) for x in (p, n, uv, g, f, ton))
            if ad in ("Ahsap", "Acik"):
                uv = uv[:, ::-1]  # rough_wood'un lifi dokuda dikey uzanır
            yuva, mavi = YUVA.get(ad, (ad, 0.0))
            # Kırmızı ortam gölgesi, yeşil taşın ya da tahtanın kendi tonu, mavi yuvadaki yüzey
            renk = np.stack([g, ton, np.full_like(g, mavi), np.ones_like(g)], 1)
            y = yuvalar.setdefault(yuva, [[], [], [], [], [], 0])
            for liste, x in zip(y[:4], (p, n, uv, renk)):
                liste.append(x)
            y[4].append(f + y[5])
            y[5] += len(p)
        for ad, y in yuvalar.items():
            p, n, uv, renk, f = (np.concatenate(x) for x in y[:5])
            # Motorun içe aktarması (x, y, z) -> (x, z, y): plandaki yerel +z, Unreal'da +y olur
            mal.append({"name": ad})
            prim.append({"attributes": {"POSITION": koy(p.astype("<f4"), 5126, 34962, "VEC3", True), "NORMAL": koy(n.astype("<f4"), 5126, 34962, "VEC3"),
                                        "TEXCOORD_0": koy(uv.astype("<f4"), 5126, 34962, "VEC2"), "COLOR_0": koy(renk.astype("<f4"), 5126, 34962, "VEC4")},
                         "indices": koy(f.astype("<u4").ravel(), 5125, 34963, "SCALAR"), "material": len(mal) - 1})
            ucgen += len(f)
        belge = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": self.ad}],
                 "meshes": [{"name": self.ad, "primitives": prim}], "materials": mal, "accessors": eri, "bufferViews": gor, "buffers": [{"byteLength": len(ikili)}]}
        j = json.dumps(belge, separators=(",", ":")).encode()
        j += b" " * (-len(j) % 4)
        with open(os.path.join(CIKTI, self.ad + ".glb"), "wb") as d:
            d.write(struct.pack("<4sII", b"glTF", 2, 28 + len(j) + len(ikili)) + struct.pack("<I4s", len(j), b"JSON") + j + struct.pack("<I4s", len(ikili), b"BIN\0") + ikili)
        tum = np.concatenate([np.concatenate(a[0]) for a in self.agi.values()])
        print(f"{self.ad:16s} {ucgen:5d} üçgen  {np.round(tum.min(0), 2)} {np.round(tum.max(0), 2)}  {' '.join(yuvalar)}")


# ---------------------------------------------------------------- kemer
# Source/Newroz/SurKit.h'deki SurPart::ArchRise ile aynı eğri
KEMER = 0.625


def kemer_egrisi(n, en=1.0):
    """Sivri kemerin soldan sağa iç çizgisi; en genişlik, üzengi y = 0."""
    yari = []
    for t in np.linspace(0, 1, n + 1):
        x = (1 - t) ** 2 * 0.5 + 2 * (1 - t) * t * 0.5
        y = 2 * (1 - t) * t * (KEMER - 0.1) + t * t * KEMER
        yari.append((x, y))
    sol = [(-x, y) for x, y in yari]
    return np.array(sol + yari[::-1][1:]) * en


def basik_egri(n, en, yuk):
    """Basık yay kemer."""
    R = (en * en / 4 + yuk * yuk) / (2 * yuk)
    a = math.asin(en / 2 / R)
    return np.array([(R * math.sin(t), R * math.cos(t) - (R - yuk)) for t in np.linspace(-a, a, n + 1)])


def disari(egri, kal):
    """Eğriyi dikine kal kadar dışarı öteler; sivri tepenin ucu birleşik kalır."""
    d = np.gradient(egri, axis=0)
    n = np.stack([-d[:, 1], d[:, 0]], 1)
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    return egri + n * kal


def kemer_taslari(m, egri, kal, z0, z1, mallar, tas, pah=0.008, aralik=0.003, oynat=0.004, kilit=None):
    """Eğriyi izleyen kemer taşları. Taş sayısı tek olur, ortadaki kilit taşıdır."""
    boy = np.r_[0, np.cumsum(np.linalg.norm(np.diff(egri, axis=0), axis=1))]
    dis = disari(egri, kal)
    al = lambda E, s: np.array([np.interp(s, boy, E[:, 0]), np.interp(s, boy, E[:, 1])])
    for i in range(tas):
        a, b = boy[-1] * i / tas + aralik, boy[-1] * (i + 1) / tas - aralik
        ara = [s for s in boy if a + 1e-4 < s < b - 1e-4]
        ara = ara[:: max(1, len(ara) // 2)] if tas > 5 else ara
        orta = i == tas // 2
        alt = [al(egri, s) for s in [a] + ara + [b]]
        ust = [al(dis, s) for s in [b] + ara[::-1] + [a]]
        mal = mallar[i % len(mallar)]
        # Çokgen içbükey olmasın diye taş dilimlere bölünmez; iç yüzün eğriliği taş boyunda önemsizdir
        # Kilit taşının altı sivri uçta içe girer: yelpaze o köşeden açılır ki üçgenler ters dönmesin
        kose = [alt[0], alt[-1], ust[0], ust[-1]] if not orta else [al(egri, boy[-1] / 2), alt[-1], ust[0], al(dis, boy[-1] / 2) + (0, kal * 0.12), ust[-1], alt[0]]
        m.levha(mal, kose, z0, z1 + (0.02 if orta and kilit else 0), pah=pah, oynat=oynat)


# ---------------------------------------------------------------- ahşap ve demir
def cerceve(m, x0, y0, x1, y1, z0, kal=0.05, en=0.06, orta=True, yatay=2):
    """Pencerenin ahşap çerçevesi, kayıtları ve camı."""
    for a, b, c, d in ((x0, y0, x0 + en, y1), (x1 - en, y0, x1, y1)):
        m.dik("Ahsap", a, b, c, d, z0, z0 + kal, pah=0.006, damar=(0, 1, 0))
    for a, b, c, d in ((x0 + en, y0, x1 - en, y0 + en), (x0 + en, y1 - en, x1 - en, y1)):
        m.dik("Ahsap", a, b, c, d, z0, z0 + kal, pah=0.006)
    if orta:
        x = (x0 + x1) / 2
        m.dik("Ahsap", x - en * 0.55, y0 + en, x + en * 0.55, y1 - en, z0, z0 + kal + 0.008, pah=0.006, damar=(0, 1, 0))
    for i in range(1, yatay + 1):
        y = y0 + (y1 - y0) * i / (yatay + 1)
        m.dik("Ahsap", x0 + en, y - 0.014, x1 - en, y + 0.014, z0, z0 + kal - 0.012, pah=0.004)
    m.yuz("Cam", [(x0, y0, z0 + 0.012), (x1, y0, z0 + 0.012), (x1, y1, z0 + 0.012), (x0, y1, z0 + 0.012)], (0, 0, 1), .8)


def cita(m, mal, x0, y0, x1, y1, z0, z1):
    """Kafes çıtası: yalnız görünen üç yüzü."""
    dik = y1 - y0 > x1 - x0
    damar = (0, 1, 0) if dik else (1, 0, 0)
    kay = m.r.random(2)
    m.yuz(mal, [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)], (0, 0, 1), 1, damar, kay)
    for s in (0, 1):
        if dik:
            x = (x0, x1)[s]
            m.yuz(mal, [(x, y0, z0), (x, y1, z0), (x, y1, z1), (x, y0, z1)], (2 * s - 1, 0, 0), (.5, .5, .9, .9), damar, kay)
        else:
            y = (y0, y1)[s]
            m.yuz(mal, [(x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)], (0, 2 * s - 1, 0), (.5, .5, .9, .9), damar, kay)


def parmaklik(m, x0, y0, x1, y1, z, ara=0.16, r=0.009):
    """Lokmalı demir parmaklık: çubukların kesiştiği yerde boğum."""
    nx, ny = max(2, round((x1 - x0) / ara)), max(2, round((y1 - y0) / ara))
    X = [x0 + (x1 - x0) * i / nx for i in range(1, nx)]
    Y = [y0 + (y1 - y0) * i / ny for i in range(1, ny)]
    for x in X:
        m.cubuk("Demir", (x, y0, z), (x, y1, z), r, 4)
    for y in Y:
        m.cubuk("Demir", (x0, y, z), (x1, y, z), r, 4)
    for x in X:
        for y in Y:
            for sx in (-1, 1):
                for sy in (-1, 1):
                    m.yuz("Demir", [(x + sx * 0.026, y, z), (x, y + sy * 0.026, z), (x, y, z + 0.024)], (sx, sy, 1))


def tahtalar(m, x0, y0, x1, y1, z0, z1, n, mal="Ahsap", dikey=True, aralik=0.004, oynat=0.004, pah=0.006):
    """Yan yana çakılmış tahtalar."""
    for i in range(n):
        if dikey:
            a, b = x0 + (x1 - x0) * i / n + aralik, x0 + (x1 - x0) * (i + 1) / n - aralik
            m.dik(mal, a, y0, b, y1, z0, z1, pah=pah, damar=(0, 1, 0), oynat=oynat)
        else:
            a, b = y0 + (y1 - y0) * i / n + aralik, y0 + (y1 - y0) * (i + 1) / n - aralik
            m.dik(mal, x0, a, x1, b, z0, z1, pah=pah, damar=(1, 0, 0), oynat=oynat)


def sove(m, x, y0, y1, en, z, tas, mallar, sira=0):
    """Pencere ya da kapının iki yanındaki taşlar: bir uzun, bir kısa."""
    for yan in (-1, 1):
        for i in range(tas):
            uz = en * (1.35 if (i + sira) % 2 else 1.0)
            a, b = y0 + (y1 - y0) * i / tas + 0.003, y0 + (y1 - y0) * (i + 1) / tas - 0.003
            m.levha(mallar[i % len(mallar)], [(yan * x, a), (yan * (x + uz), a), (yan * (x + uz), b), (yan * x, b)], 0, z, oynat=0.005)


# ---------------------------------------------------------------- taş parçalar
def kose_tasi():
    """Duvarın köşesine sarılan sekiz taş; sıra yüksekliği duvar dokusununkiyle aynı. Köşe (0, 0)'da, yapı -x ve -z yanında."""
    m = Parca("Quoin", 3)
    s = SIRA
    for i in range(8):
        a, b = (0.62, 0.34) if i % 2 else (0.34, 0.62)
        t = 0.022 + 0.014 * m.r.random()
        y0, y1 = i * s + 0.004, (i + 1) * s - 0.004
        a, b = a + 0.06 * (m.r.random() - 0.5), b + 0.06 * (m.r.random() - 0.5)
        m.blok("Bazalt", (-a, y0, -b), (t, y1, t), 0.014)
    return m


SILME = [(0.0, 0.0), (0.035, 0.005), (0.045, 0.05), (0.075, 0.075), (0.115, 0.10), (0.13, 0.135), (0.13, 0.165), (0.165, 0.175), (0.165, 0.235), (0.155, 0.25), (0.0, 0.26)]


def silme():
    """Duvar boyunca çekilen profilli taş silme; x boyu ölçekle uzar."""
    m = Parca("Cornice")
    m.cekme("Tas", SILME, -0.5, 0.5, golge=[.5, .6, .7, .7, .75, .8, .9, .85, 1, 1, .9])
    return m


def konsollar():
    """Silmenin altındaki konsol taşları, 1 m'de iki tane, üstünde ince bir tabla."""
    m = Parca("Corbels", 5)
    for x in (-0.25, 0.25):
        k = [(0.0, 0.0), (0.05, 0.005), (0.11, 0.05), (0.15, 0.11), (0.165, 0.18), (0.165, 0.22)]
        m.cekme("Bazalt", k, x - 0.075, x + 0.075, golge=[.5, .6, .8, .9, .9, .7])
    m.cekme("Bazalt", [(0.0, 0.22), (0.19, 0.22), (0.205, 0.235), (0.205, 0.30), (0.19, 0.315), (0.0, 0.32)], -0.5, 0.5, golge=[.4, .8, .9, 1, 1, .9])
    return m


def supurgelik():
    """Duvar dibindeki eğimli bazalt sırası."""
    m = Parca("Plinth")
    m.cekme("Bazalt", [(0.10, 0.0), (0.095, 0.30), (0.085, 0.325), (0.035, 0.375), (0.0, 0.38)], -0.5, 0.5, golge=[.6, .95, 1, 1, .8])
    return m


def harpusta():
    """Duvar üstü taşları: 1 m, ortası sırtlı, iki yana taşkın. z ortada; kalınlık ölçekle değişir."""
    m = Parca("Coping", 7)
    x = -0.5
    for i, en in enumerate((0.36, 0.30, 0.34)):
        a, b = x + 0.003, x + en - 0.003
        h = 0.115 + 0.012 * m.r.random()
        t = 0.5
        for s in (-1, 1):
            k = [(0.0, -0.01), (t - 0.03, -0.01), (t, 0.02), (t, 0.07), (t - 0.05, 0.085), (0.0, h)]
            kay = m.r.random(2)
            for j in range(len(k) - 1):
                p, q = k[j], k[j + 1]
                n = (0, -1, 0) if j == 0 else (0, 0.2, s) if j < 4 else (0, 1, 0.1 * s)
                m.yuz("Tas", [(a, p[1], s * p[0]), (b, p[1], s * p[0]), (b, q[1], s * q[0]), (a, q[1], s * q[0])], n, .6 if j == 0 else 1, None, kay)
            for xx, y in ((a, -1), (b, 1)):
                m.yuz("Tas", [(xx, p[1], s * p[0]) for p in k], (y, 0, 0), .7)
        x += en
    return m


def kemer_halkasi():
    """ArchHead açıklığının çevresine dizilen bir siyah bir beyaz kemer taşları. En ve yükseklik birlikte ölçeklenir."""
    m = Parca("ArchRing", 9)
    kemer_taslari(m, kemer_egrisi(16), 0.15, 0.0, 0.05, ("Bazalt", "Tas"), 15, pah=0.005, aralik=0.0015, oynat=0.004, kilit=True)
    return m


def pencere():
    """Evin üst kat penceresi: kireçtaşı söve, basık kemer, ahşap kanat, lokmalı parmaklık. Açıklık 0,9 x 1,35."""
    m = Parca("Window", 11)
    x, h = 0.45, 1.22
    sove(m, x, 0.0, h, 0.17, 0.11, 4, ("Tas",))
    kemer_taslari(m, basik_egri(12, 2 * x, 0.13) + (0, h), 0.24, 0, 0.115, ("Tas", "Bazalt"), 7, kilit=True)
    m.blok("Tas", (-x - 0.30, -0.13, 0), (x + 0.30, 0.0, 0.17), 0.016)
    cerceve(m, -x, 0.0, x, h + 0.13, 0.012, yatay=3)
    return m


def pencere_demiri():
    """Window açıklığının lokmalı parmaklığı; uzaktan çizilmesin diye ayrı parça."""
    m = Parca("WindowBars", 11)
    parmaklik(m, -0.45, 0.0, 0.45, 1.30, 0.085)
    return m


def kucuk_pencere():
    """Sokağa bakan yüksek ve küçük pencere: düz lentolu, kalın parmaklıklı. Açıklık 0,55 x 0,75."""
    m = Parca("WindowSmall", 12)
    x, h = 0.275, 0.75
    sove(m, x, 0, h, 0.15, 0.09, 3, ("Bazalt",))
    m.dik("Tas", -x - 0.22, h + 0.003, x + 0.22, h + 0.21, 0, 0.105)
    m.blok("Bazalt", (-x - 0.20, -0.11, 0), (x + 0.20, 0, 0.13), 0.012)
    m.yuz("Cam", [(-x, 0, 0.01), (x, 0, 0.01), (x, h, 0.01), (-x, h, 0.01)], (0, 0, 1), .6)
    for a in (-0.14, 0, 0.14):
        m.cubuk("Demir", (a, 0, 0.06), (a, h, 0.06), 0.013, 6)
    for y in (0.25, 0.5):
        m.cubuk("Demir", (-x, y, 0.06), (x, y, 0.06), 0.011, 6)
    return m


def avlu_penceresi():
    """Avluya bakan uzun pencere: üstünde yuvarlak tepe penceresi, kenarında cas bezeme şeridi. Açıklık 1,0 x 1,8."""
    m = Parca("WindowTall", 13)
    x, h = 0.5, 1.7
    sove(m, x, 0, h, 0.16, 0.10, 5, ("Tas", "Bazalt"))
    kemer_taslari(m, kemer_egrisi(14, 2 * x) * (1, 0.55) + (0, h), 0.2, 0, 0.11, ("Tas", "Bazalt"), 9, kilit=True)
    m.blok("Tas", (-x - 0.28, -0.14, 0), (x + 0.28, 0, 0.18), 0.016)
    cerceve(m, -x, 0, x, h, 0.012, yatay=3)
    # Kemer aynası: düz taş üstüne cas rozet
    e = kemer_egrisi(10, 2 * x) * (1, 0.55) + (0, h)
    m.yuz("Tas", [(p[0], p[1], 0.03) for p in e], (0, 0, 1), .75)
    o = np.array([0, h + 0.15])
    for i in range(8):
        a, w = i * math.pi / 4, math.pi / 9
        u = lambda r, t: o + r * np.array([math.sin(t), math.cos(t)])
        m.levha("Tas", [u(0.025, a), u(0.075, a - w), u(0.115, a), u(0.075, a + w)], 0.03, 0.05, pah=0.008)
    m.dik("Ahsap", -x, h - 0.05, x, h + 0.02, 0.01, 0.08)
    return m


def kapi_gozu(m, en, yuk, bosluk=False):
    """Sokak kapısının taş çerçevesi: siyah beyaz söve, sivri kemer, üstünde silme. en açıklığın eni, yuk tepe yüksekliği."""
    x = en / 2
    uz = yuk - en * KEMER
    sove(m, x, 0.16, uz, 0.24, 0.16, 6, ("Bazalt", "Tas"))
    for s in (-1, 1):
        m.blok("Bazalt", (s * x, 0, 0), (s * (x + 0.36), 0.157, 0.2), 0.014)
    kemer_taslari(m, kemer_egrisi(16, en) + (0, uz), 0.25, 0, 0.165, ("Bazalt", "Tas"), 13, kilit=True)
    t = yuk + 0.36
    m.cekme("Tas", [(0, t), (0.06, t + 0.01), (0.09, t + 0.05), (0.17, t + 0.085), (0.17, t + 0.14), (0, t + 0.155)], -x - 0.5, x + 0.5, golge=[.5, .7, .8, .9, 1, .9])
    if not bosluk:
        m.blok("Bazalt", (-x - 0.02, 0, 0), (x + 0.02, 0.07, 0.30), 0.014)


def kanat(m, x0, x1, y0, ust, z0, tahta, ayna=1):
    """Kapı kanadı: dikey tahtalar, demir kuşaklar, kabara çiviler. ust(x) tahtanın bittiği yükseklik."""
    for i in range(tahta):
        a, b = x0 + (x1 - x0) * i / tahta + 0.003, x0 + (x1 - x0) * (i + 1) / tahta - 0.003
        m.levha("Ahsap", [(a, y0), (b, y0), (b, ust(b)), (a, ust(a))], z0, z0 + 0.05, pah=0.007, damar=(0, 1, 0), oynat=0.004)
    yuk = min(ust(x0), ust(x1))
    for y in (y0 + 0.22, y0 + (yuk - y0) * 0.52, yuk - 0.16):
        m.dik("Demir", x0 + 0.02, y - 0.032, x1 - 0.02, y + 0.032, z0 + 0.04, z0 + 0.062, pah=0.004)
        for i in range(tahta):
            x = x0 + (x1 - x0) * (i + 0.5) / tahta
            m.torna("Demir", [(0.024, 0), (0.014, 0.017), (0, 0.021)], n=5, yumusak=80)
            # Torna dikeydir; çivi başı duvara döndürülür
            a = m.agi["Demir"]
            for k in range(2):
                p, n = a[0][-1 - k], a[1][-1 - k]
                a[0][-1 - k] = np.stack([p[:, 0] + x, -p[:, 2] + y, p[:, 1] + z0 + 0.06], 1)
                a[1][-1 - k] = np.stack([n[:, 0], -n[:, 2], n[:, 1]], 1)


def tokmak(m, x, y, z):
    """Halka tokmak ve aynası."""
    m.blok("Demir", (x - 0.045, y - 0.06, z), (x + 0.045, y + 0.06, z + 0.012), 0.006)
    N = 12
    c = [(x + 0.055 * math.sin(2 * math.pi * i / N), y - 0.045 + 0.055 * math.cos(2 * math.pi * i / N), z + 0.026) for i in range(N + 1)]
    for a, b in zip(c, c[1:]):
        m.cubuk("Demir", a, b, 0.009, 5)


def kapi():
    """Kapalı sokak kapısı: açıklık 1,5 x 2,7, çift kanat."""
    m = Parca("Door", 15)
    en, yuk = 1.5, 2.7
    kapi_gozu(m, en, yuk)
    e = kemer_egrisi(16, en) + (0, yuk - en * KEMER)
    ust = lambda x: float(np.interp(x, e[:, 0], e[:, 1]))
    m.yuz("Cam", [(-en / 2, 0, 0.008), (en / 2, 0, 0.008)] + [(p[0], p[1], 0.008) for p in e[::-1]], (0, 0, 1), .3)
    for s in (-1, 1):
        a, b = sorted((s * 0.008, s * en / 2))
        kanat(m, a, b, 0.06, ust, 0.015, 4)
        tokmak(m, s * 0.16, 1.25, 0.07)
    m.dik("Ahsap", -0.035, 0.07, 0.035, yuk - 0.12, 0.05, 0.095, damar=(0, 1, 0))
    return m


def kapi_cercevesi():
    """Açık duran kapının yalnız taş çerçevesi; aynı açıklık."""
    m = Parca("DoorFrame", 15)
    kapi_gozu(m, 1.5, 2.7, True)
    return m


def kapi_kanadi():
    """Avlu duvarına yaslanmış açık kanat: 1,4 x 2,4."""
    m = Parca("DoorLeaf", 17)
    kanat(m, -0.7, 0.7, 0, lambda x: 2.4, 0.0, 7)
    tokmak(m, 0.5, 1.2, 0.055)
    return m


def oda_kanadi():
    """Çift kanatlı oda kapısının duvara yaslanmış bir kanadı: 0,68 x 2,4."""
    m = Parca("DoorWing", 23)
    kanat(m, -0.34, 0.34, 0, lambda x: 2.4, 0.0, 4)
    tokmak(m, 0.2, 1.2, 0.055)
    return m


def ev_kapisi():
    """Küçük evin kapısı: 1,1 x 2,1, ahşap hatıllı, düz lentolu, tek kanat."""
    m = Parca("DoorSmall", 19)
    x, h = 0.55, 2.1
    sove(m, x, 0.0, h, 0.2, 0.12, 6, ("Bazalt",))
    m.dik("Tas", -x - 0.32, h + 0.003, x + 0.32, h + 0.28, 0, 0.14, pah=0.014)
    kemer_taslari(m, basik_egri(10, 1.2, 0.17) + (0, h + 0.285), 0.2, 0, 0.11, ("Bazalt", "Tas"), 7)
    m.yuz("Bazalt", [(p[0], p[1], 0.035) for p in basik_egri(10, 1.2, 0.17) + (0, h + 0.285)], (0, 0, 1), .6)
    m.blok("Bazalt", (-x - 0.1, 0, 0), (x + 0.1, 0.08, 0.34), 0.016)
    m.yuz("Cam", [(-x, 0, 0.008), (x, 0, 0.008), (x, h, 0.008), (-x, h, 0.008)], (0, 0, 1), .3)
    for s in (-1, 1):
        m.dik("Ahsap", min(s * x, s * (x - 0.07)), 0.08, max(s * x, s * (x - 0.07)), h, 0.01, 0.075, damar=(0, 1, 0))
    m.dik("Ahsap", -x + 0.07, h - 0.08, x - 0.07, h, 0.01, 0.075)
    kanat(m, -x + 0.075, x - 0.075, 0.09, lambda q: h - 0.085, 0.012, 6)
    tokmak(m, 0.3, 1.1, 0.066)
    return m


def oluk():
    """Çörten: dam suyunu sokağa atan yontma taş oluk. Duvardan 0,65 m çıkar."""
    m = Parca("Spout", 21)
    for a, b in (((-0.10, 0, -0.1), (0.10, 0.07, 0.62)), ((-0.10, 0.07, -0.1), (-0.055, 0.16, 0.65)), ((0.055, 0.07, -0.1), (0.10, 0.16, 0.65))):
        m.blok("Bazalt", a, b, 0.012)
    m.blok("Bazalt", (-0.085, -0.14, 0), (0.085, 0.0, 0.16), 0.02)
    m.blok("Bazalt", (-0.07, -0.07, 0.15), (0.07, 0.0, 0.30), 0.02)
    return m


# ---------------------------------------------------------------- ahşap
def sacak():
    """Ahşap saçak: 1 m, mertek uçları, altta kaplama, kenarda alın tahtası. Duvardan 0,55 m çıkar."""
    m = Parca("Eave", 23)
    for x in (-0.25, 0.25):
        m.cekme("Ahsap", [(0.0, -0.17), (0.34, -0.15), (0.42, -0.10), (0.47, -0.04), (0.47, 0.0)], x - 0.05, x + 0.05, golge=[.4, .7, .8, .9, .7])
    for i in range(4):
        z = i * 0.137
        m.blok("Ahsap", (-0.5, 0.0, z + 0.003), (0.5, 0.028, z + 0.134), 0.006, damar=(1, 0, 0), golge=.75)
    m.blok("Ahsap", (-0.5, -0.03, 0.548), (0.5, 0.11, 0.578), 0.008, damar=(1, 0, 0))
    return m


def cumba():
    """Sokağa taşan ahşap cumba: 4,4 m en, 2,5 m yükseklik, 1,05 m çıkma. Altında eliböğründeler, önünde kafesli üç pencere."""
    m = Parca("BayWindow", 25)
    W, H, D = 2.2, 2.5, 1.05
    alt, pen, ustu = 0.18, 0.85, 2.15
    # Eliböğründeler ve taşıdıkları kiriş
    for x in (-1.75, -0.6, 0.6, 1.75):
        m.blok("Ahsap", (x - 0.06, -0.95, 0), (x + 0.06, 0.0, 0.10), 0.01, damar=(0, 1, 0), golge=.8)
        for i in range(6):
            a, b = i / 6, (i + 1) / 6
            e = lambda t: (0.08 + (D - 0.2) * (1 - math.cos(t * math.pi / 2)), -0.88 + 0.84 * math.sin(t * math.pi / 2))
            (z0, y0), (z1, y1) = e(a), e(b)
            t = np.array([-(y1 - y0), z1 - z0]) / math.hypot(y1 - y0, z1 - z0) * 0.055
            k = [(z0 + t[0], y0 + t[1]), (z1 + t[0], y1 + t[1]), (z1 - t[0], y1 - t[1]), (z0 - t[0], y0 - t[1])]
            o = np.mean(k, 0)
            for p, q in zip(k, k[1:] + k[:1]):
                yon = (np.add(p, q) / 2 - o)
                if abs(np.dot(yon, (z1 - z0, y1 - y0))) > 0.02 * 0.05 and i not in (0, 5):
                    continue
                m.yuz("Ahsap", [(x - 0.05, p[1], p[0]), (x + 0.05, p[1], p[0]), (x + 0.05, q[1], q[0]), (x - 0.05, q[1], q[0])], (0, yon[1], yon[0]), .85, (0, 1, 0.5))
            for s in (-1, 1):
                m.yuz("Ahsap", [(x + s * 0.05, p[1], p[0]) for p in k], (s, 0, 0), .8, (0, 1, 0.5))
    m.blok("Ahsap", (-W - 0.04, 0, 0), (W + 0.04, alt - 0.04, D + 0.03), 0.014, damar=(1, 0, 0), golge=.8)
    m.blok("Ahsap", (-W - 0.07, alt - 0.04, 0), (W + 0.07, alt, D + 0.065), 0.01, damar=(1, 0, 0))
    # Gövde: karanlık iç, üstüne dikmeler ve tahtalar
    m.blok("Cam", (-W + 0.05, alt, 0), (W - 0.05, H, D - 0.06), 0.0005, golge=.5)
    def cephe(x0, x1, pencereler, yaz):
        """Bir yüzü xy düzleminde çizer; yaz son eklenenleri yerine taşır."""
        say = {k: len(v[0]) for k, v in m.agi.items()}
        tahtalar(m, x0, alt, x1, pen - 0.06, -0.05, -0.018, max(3, round((x1 - x0) / 0.19)), "Acik")
        tahtalar(m, x0, ustu + 0.06, x1, H, -0.05, -0.018, max(3, round((x1 - x0) / 0.19)), "Acik")
        kenar = sorted({x0, x1} | {q for p in pencereler for q in p})
        for a, b in zip(kenar, kenar[1:]):
            if (a, b) in pencereler:
                n = max(4, round((b - a) / 0.085))
                for i in range(1, n):
                    x = a + (b - a) * i / n
                    cita(m, "Acik", x - 0.011, pen + 0.5, x + 0.011, ustu, -0.045, -0.022)
                for i in range(1, 9):
                    y = pen + 0.5 + (ustu - pen - 0.5) * i / 9
                    cita(m, "Acik", a, y - 0.009, b, y + 0.009, -0.05, -0.030)
                m.dik("Ahsap", a, pen + 0.46, b, pen + 0.51, -0.05, -0.005, pah=0.006)
                x = (a + b) / 2
                m.dik("Ahsap", x - 0.018, pen, x + 0.018, pen + 0.46, -0.05, -0.012, pah=0.005, damar=(0, 1, 0))
            else:
                tahtalar(m, a, pen, b, ustu, -0.05, -0.018, max(1, round((b - a) / 0.16)), "Acik")
        for y in (pen - 0.03, ustu + 0.03):
            m.dik("Ahsap", x0, y - 0.045, x1, y + 0.045, -0.05, 0.012, pah=0.01)
        m.dik("Ahsap", x0, alt, x1, alt + 0.07, -0.05, 0.004, pah=0.01)
        m.dik("Ahsap", x0, H - 0.08, x1, H, -0.05, 0.012, pah=0.01)
        for x in kenar:
            m.dik("Ahsap", x - 0.045, alt, x + 0.045, H, -0.05, 0.006, pah=0.01, damar=(0, 1, 0))
        for k, v in m.agi.items():
            for i in range(say.get(k, 0), len(v[0])):
                v[0][i], v[1][i] = yaz(v[0][i]), yaz(v[1][i], True)
    def one(p, yon=False):
        return p if yon else p + (0, 0, D)
    cephe(-W, W, [(-1.95, -0.85), (-0.55, 0.55), (0.85, 1.95)], one)
    def yana(s):
        def f(p, yon=False):
            q = np.stack([s * p[:, 2], p[:, 1], -s * p[:, 0]], 1)
            return q if yon else q + (s * W, 0, D / 2)
        return f
    for s in (-1, 1):
        cephe(-D / 2, D / 2, [(-0.28, 0.28)], yana(s))
    # Kendi küçük saçağı
    m.blok("Ahsap", (-W - 0.24, H, 0), (W + 0.24, H + 0.05, D + 0.26), 0.012, damar=(1, 0, 0), golge=.85)
    m.cekme("Toprak", [(D + 0.24, H + 0.05), (D + 0.22, H + 0.11), (D * 0.5, H + 0.19), (0.0, H + 0.26)], -W - 0.22, W + 0.22)
    return m


# ---------------------------------------------------------------- dam
def dalga(x, z, t):
    return (math.sin(1) * np.sin(x * 2.1 + t) * np.cos(z * 1.7 - t) + 0.6 * np.sin(x * 4.3 - z * 3.1 + 2 * t) + 0.35 * np.sin(x * 9.1 + z * 7.7 + t)) / 2


def toprak_dam():
    """Sıkıştırılmış toprak dam: 1 x 1, yapının enine ve boyuna ölçeklenir; kenarı aşınmış, ortası az bombeli."""
    m = Parca("EarthRoof", 27)
    def f(x, z):
        k = np.minimum(0.5 - np.abs(x), 0.5 - np.abs(z))
        return 0.02 + 0.10 * np.clip(k / 0.16, 0, 1) ** 0.6 + 0.022 * dalga(x * 5, z * 5, 1.3)
    m.ortu("Toprak", f, 14, 14, -0.5, 0.5, -0.5, 0.5, golge=lambda x, z: 0.72 + 0.28 * np.clip(np.minimum(0.5 - np.abs(x), 0.5 - np.abs(z)) / 0.08, 0, 1))
    # Doku gerçek ölçüde kalsın: parça ortalama 7 m'ye gerilir
    a = m.agi["Toprak"]
    a[2] = [u * 7 for u in a[2]]
    return m


def log():
    """Loğ taşı: toprak damı sıkıştıran silindir taş ve ahşap çekeceği. Ekseni x boyunca."""
    m = Parca("RoofRoller", 29)
    m.torna("Bazalt", [(0, -0.42), (0.145, -0.42), (0.17, -0.395), (0.172, 0.395), (0.145, 0.42), (0, 0.42)], n=18)
    a = m.agi["Bazalt"]
    for i in range(len(a[0])):
        p, n = a[0][i], a[1][i]
        a[0][i], a[1][i] = np.stack([p[:, 1], -p[:, 0] + 0.17, p[:, 2]], 1), np.stack([n[:, 1], -n[:, 0], n[:, 2]], 1)
    for s in (-1, 1):
        m.cubuk("Ahsap", (s * 0.40, 0.17, 0), (s * 0.50, 0.17, 0), 0.03)
        m.cubuk("Ahsap", (s * 0.48, 0.16, 0), (s * 0.30, 0.10, 0.95), 0.022)
    m.cubuk("Ahsap", (-0.36, 0.10, 0.93), (0.36, 0.10, 0.93), 0.024)
    return m


def baca():
    """Taş baca: gövde, silme, dört yanı açık başlık."""
    m = Parca("Chimney", 31)
    for i in range(4):
        d = 0.012 * m.r.random()
        m.blok("Bazalt", (-0.30 - d, i * 0.25, -0.26 - d), (0.30 + d, (i + 1) * 0.25 - 0.006, 0.26 + d), 0.014)
    m.blok("Tas", (-0.37, 1.0, -0.33), (0.37, 1.09, 0.33), 0.02)
    for x in (-0.25, 0.25):
        for z in (-0.21, 0.21):
            m.blok("Bazalt", (x - 0.06, 1.09, z - 0.06), (x + 0.06, 1.32, z + 0.06), 0.01)
    m.blok("Cam", (-0.2, 1.09, -0.16), (0.2, 1.3, 0.16), 0.001, golge=.2)
    m.torna("Tas", [(0.46, 1.32), (0.46, 1.38), (0.2, 1.56), (0.0, 1.60)], n=4, yumusak=5)
    for l in m.agi["Tas"][:2]:
        for i in range(-3, 0):
            p = l[i]
            c = math.sqrt(0.5)
            l[i] = np.stack([(p[:, 0] + p[:, 2]) * c, p[:, 1], (p[:, 2] - p[:, 0]) * c], 1)
    return m


# ---------------------------------------------------------------- avlu ve sokak
def sarkan(m, x, ust, alt, z, pay):
    """Örtünün önden sarkan ucu: desenin kendi kenarı altta biter. pay, desenin bu uca düşen bölümü."""
    m.yuz("Kilim", [(-x, ust, z), (x, ust, z), (x, alt, z + 0.02), (-x, alt, z + 0.02)], (0, 0, 1), .9)
    a = m.agi["Kilim"]
    p = a[0][-1]
    a[2][-1] = np.stack([(p[:, 0] + x) / (2 * x), 1 - pay * (p[:, 1] - alt) / (ust - alt)], 1)


def sedir():
    """Eyvan altındaki ahşap sedir: kilim örtü, arkada yastıklar. 2,4 x 0,8."""
    m = Parca("Bench", 33)
    for x in (-1.1, 0, 1.1):
        for z in (-0.33, 0.33):
            m.blok("Ahsap", (x - 0.045, 0, z - 0.045), (x + 0.045, 0.36, z + 0.045), 0.008, damar=(0, 1, 0))
    for i in range(5):
        z = -0.4 + i * 0.16
        m.blok("Ahsap", (-1.2, 0.34, z + 0.004), (1.2, 0.385, z + 0.156), 0.008, damar=(1, 0, 0))
    f = lambda x, z: 0.425 + 0.03 * np.sqrt(np.clip(1 - (np.abs(x) / 1.17) ** 6, 0, 1)) + 0.006 * np.sin(x * 9) * np.cos(z * 11)
    m.ortu("Kilim", f, 20, 6, -1.16, 1.16, -0.38, 0.40)
    a = m.agi["Kilim"]
    a[2] = [(np.stack([(p[:, 0] + 1.16) / 2.32, (p[:, 2] + 0.38) / 0.78], 1)) for p in a[0]]
    sarkan(m, 1.16, 0.43, 0.22, 0.40, 0.30)
    for x in (-0.78, 0, 0.78):
        t = np.linspace(-1, 1, 9)
        m.torna("Bez", [(0, -0.34)] + [(0.155 * (1 - abs(q) ** 5) ** 0.5 + 0.004, 0.33 * q) for q in t] + [(0, 0.34)], n=12, yumusak=80)
        for i in range(-10, 0):
            b = m.agi["Bez"]
            if -i <= len(b[0]):
                p, n = b[0][i], b[1][i]
                b[0][i], b[1][i] = np.stack([p[:, 1] + x, -p[:, 0] * 0.95 + 0.585, p[:, 2] * 0.75 - 0.25], 1), np.stack([n[:, 1], -n[:, 0], n[:, 2]], 1)
    return m


def kuyu():
    """Avlu kuyusu: yontma taş bilezik, ahşap kapak, çıkrık direkleri, kova."""
    m = Parca("CourtWell", 35)
    n = 9
    for s in range(2):
        for i in range(n):
            a0, a1 = 2 * math.pi * (i + 0.5 * s) / n + 0.01, 2 * math.pi * (i + 1 + 0.5 * s) / n - 0.01
            y0, y1 = s * 0.33, s * 0.33 + 0.325
            q = lambda r, a, y: (r * math.sin(a), y, r * math.cos(a))
            r0, r1 = 0.36, 0.54 + 0.012 * m.r.random()
            mid = (a0 + a1) / 2
            d = (math.sin(mid), 0, math.cos(mid))
            m.yuz("Bazalt", [q(r1, a0, y0), q(r1, a1, y0), q(r1, a1, y1 - .012), q(r1, a0, y1 - .012)], d, (.7, .7, 1, 1))
            m.yuz("Bazalt", [q(r1, a0, y1 - .012), q(r1, a1, y1 - .012), q(r1 - .014, a1, y1), q(r1 - .014, a0, y1)], (d[0], 1, d[2]))
            m.yuz("Bazalt", [q(r1 - .014, a0, y1), q(r1 - .014, a1, y1), q(r0, a1, y1), q(r0, a0, y1)], (0, 1, 0))
            m.yuz("Bazalt", [q(r0, a0, y0), q(r0, a1, y0), q(r0, a1, y1), q(r0, a0, y1)], (-d[0], 0, -d[2]), (.2, .2, .7, .7))
    # Derzlerin arkasında koyu harç
    m.torna("Bazalt", [(0.515, 0.0), (0.515, 0.64), (0.375, 0.64), (0.375, 0.0)], n=18, golge=[.35, .4, .4, .2], yumusak=10)
    m.yuz("Cam", [(0.38 * math.sin(a), 0.25, 0.38 * math.cos(a)) for a in np.linspace(0, 2 * math.pi, 12)[:-1]], (0, 1, 0), .2)
    for x in (-0.47, 0.47):
        m.blok("Ahsap", (x - 0.05, 0.60, -0.05), (x + 0.05, 1.75, 0.05), 0.01, damar=(0, 1, 0))
    m.cubuk("Ahsap", (-0.60, 1.62, 0), (0.60, 1.62, 0), 0.055, 10)
    m.cubuk("Demir", (0.60, 1.62, 0), (0.60, 1.42, 0.06), 0.013)
    m.cubuk("Bez", (0.04, 1.58, 0.05), (0.04, 1.02, 0.02), 0.011)
    m.torna("Ahsap", [(0.0, 0.76), (0.105, 0.76), (0.125, 1.0), (0.112, 1.0), (0.095, 0.80), (0, 0.80)], orta=(0.04, 0, 0.02), n=12)
    return m


def tandir():
    """Kerpiç tandır: karnı geniş, ağzı is karası."""
    m = Parca("Tandir", 37)
    m.torna("Kerpic", [(0.60, 0.0), (0.585, 0.16), (0.53, 0.38), (0.45, 0.54), (0.40, 0.60), (0.345, 0.625), (0.30, 0.60)], n=18, golge=[.6, .85, 1, 1, .9, .7, .3])
    m.torna("Cam", [(0.30, 0.60), (0.32, 0.35), (0.0, 0.30)], n=18, golge=[.3, .1, .1])
    return m


def dam_yatagi():
    """Damdaki tahtırevan: ahşap sedir, korkuluk, üstünde döşek ve yorgan. 2,2 x 1,5."""
    m = Parca("RoofBed", 39)
    for x in (-1.05, 1.05):
        for z in (-0.7, 0.7):
            m.blok("Ahsap", (x - 0.05, 0, z - 0.05), (x + 0.05, 0.72, z + 0.05), 0.01, damar=(0, 1, 0))
    tahtalar_z = 8
    for i in range(tahtalar_z):
        z = -0.7 + 1.4 * i / tahtalar_z
        m.blok("Ahsap", (-1.1, 0.30, z + 0.004), (1.1, 0.34, z + 1.4 / tahtalar_z - 0.004), 0.008, damar=(1, 0, 0))
    for z in (-0.7, 0.7):
        m.blok("Ahsap", (-1.02, 0.60, z - 0.02), (1.02, 0.66, z + 0.02), 0.008, damar=(1, 0, 0))
        for i in range(1, 9):
            x = -1.05 + 2.1 * i / 9
            if z < 0 or abs(x) > 0.4:
                m.cubuk("Ahsap", (x, 0.34, z), (x, 0.6, z), 0.014, 6)
    yum = lambda x, z: np.clip(1 - (np.abs(x) / 0.98) ** 8, 0, 1) ** 0.5 * np.clip(1 - (np.abs(z) / 0.62) ** 8, 0, 1) ** 0.5
    m.ortu("Kilim", lambda x, z: 0.345 + 0.15 * yum(x, z) + 0.012 * np.sin(7 * x + 2 * z) * yum(x, z), 18, 12, -0.98, 0.98, -0.62, 0.62)
    a = m.agi["Kilim"]
    a[2] = [np.stack([(p[:, 0] + 0.98) / 1.96, (p[:, 2] + 0.62) / 1.24], 1) for p in a[0]]
    m.ortu("Bez", lambda x, z: 0.44 + 0.13 * np.clip(1 - ((x + 0.72) / 0.2) ** 4, 0, 1) ** 0.5 * np.clip(1 - (np.abs(z) / 0.45) ** 6, 0, 1) ** 0.5, 10, 14, -0.92, -0.52, -0.45, 0.45)
    return m


def tente():
    """Çarşı tezgâhının gerilmiş bez tentesi: 3,8 x 2,8, direklerin arasında sarkar, önünde dilimli saçak."""
    m = Parca("Awning", 41)
    X, Z = 1.9, 1.4
    f = lambda x, z: -0.20 * (1 - (x / X) ** 2) * (0.35 + 0.65 * (1 - (z / Z) ** 2)) - 0.16 * (z / Z) + 0.012 * np.sin(x * 7) * np.cos(z * 5)
    m.ortu("Tente", f, 20, 10, -X, X, -Z, Z, cift=True)
    a = m.agi["Tente"]
    a[2] = [np.stack([(p[:, 0] + X) / (2 * X), (p[:, 2] + Z) / (2 * Z)], 1) for p in a[0]]
    dil = 12
    for s, z in ((1, Z), (-1, -Z)):
        for i in range(dil):
            x0, x1 = -X + 2 * X * i / dil, -X + 2 * X * (i + 1) / dil
            c = (x0 + x1) / 2
            alt = [(c + (x1 - x0) / 2 * math.cos(t), -0.13 - 0.07 * math.sin(t)) for t in np.linspace(0, math.pi, 5)]
            for yon in (1, -1):
                kose = [(x0, float(f(x0, z)), z), (x1, float(f(x1, z)), z)] + [(x, float(f(x, z)) + y, z + s * 0.02) for x, y in alt]
                say = len(a[0])
                m.yuz("Tente", kose, (0, 0, yon), .95)
                u = (np.asarray(a[0][say])[:, 0] + X) / (2 * X)
                a[2][say] = np.stack([u, np.full(len(u), 0.5)], 1)
    for x in (-1.72, 1.72):
        for z in (-1.15, 1.15):
            m.cubuk("Ahsap", (x, -2.72, z), (x * 1.01, float(f(x, z)) + 0.05, z), 0.045, 7)
        m.cubuk("Ahsap", (x, float(f(x, -1.15)) - 0.03, -1.3), (x, float(f(x, 1.15)) - 0.03, 1.3), 0.032, 6)
    return m


def tezgah():
    """Çarşı tezgâhı: çatkı, tahta tabla, önünde kumaş, üstünde sepet, çömlek ve bakır. 3,1 x 1,0 x 0,86."""
    m = Parca("Counter", 43)
    for x in (-1.45, 0, 1.45):
        for z in (-0.4, 0.4):
            m.blok("Ahsap", (x - 0.05, 0, z - 0.05), (x + 0.05, 0.8, z + 0.05), 0.01, damar=(0, 1, 0))
    tahtalar(m, -1.5, 0.12, 1.5, 0.78, 0.43, 0.465, 4, dikey=False)
    for i in range(6):
        z = -0.5 + i / 6
        m.blok("Ahsap", (-1.57, 0.8, z + 0.004), (1.57, 0.85, z + 1 / 6 - 0.004), 0.01, damar=(1, 0, 0))
    m.ortu("Kilim", lambda x, z: 0.862 + 0.005 * np.sin(x * 12) * np.cos(z * 9), 14, 6, -0.72, 0.72, -0.44, 0.50)
    a = m.agi["Kilim"]
    a[2] = [np.stack([(p[:, 0] + 0.72) / 1.44, (p[:, 2] + 0.44) / 0.94], 1) for p in a[0]]
    sarkan(m, 0.72, 0.862, 0.5, 0.5, 0.35)
    # Sepetler: örgüsü halkalarla; içinde kuruyemiş ve tahıl öbeği
    for x, z, r, dolu in ((-1.15, -0.05, 0.26, "Tahil"), (1.16, 0.12, 0.24, "Acik"), (1.13, -0.28, 0.17, "Bez")):
        hal = []
        for i in range(7):
            y = 0.86 + i * 0.026
            hal += [(r * (0.80 + 0.03 * i), y), (r * (0.84 + 0.03 * i), y + 0.013)]
        m.torna("Acik", hal + [(r * 0.92, hal[-1][1] + 0.01), (r * 0.9, hal[-1][1] - 0.04)], orta=(x, 0, z), n=14, yumusak=10)
        ust = hal[-1][1]
        m.torna(dolu, [(r * 0.93, ust - 0.03), (r * 0.7, ust + 0.03), (r * 0.35, ust + 0.065), (0, ust + 0.075)], orta=(x, 0, z), n=14, yumusak=60)
    for x, z, s in ((-0.45, -0.1, 1.0), (0.02, -0.2, 1.25), (0.42, 0.05, 0.9)):
        pro = np.array([(0, 0), (0.075, 0), (0.125, 0.06), (0.14, 0.13), (0.115, 0.20), (0.065, 0.245), (0.06, 0.28), (0.085, 0.30), (0.07, 0.30), (0.05, 0.26), (0, 0.24)]) * s
        m.torna("Bakir" if s != 1.25 else "Comlek", pro + (0, 0.866), orta=(x, 0, z), n=16, yumusak=50)
    return m


def cuval():
    """Ağzı kıvrılmış, içi tahıl dolu çuval."""
    m = Parca("Sack", 51)
    m.torna("Bez", [(0.0, 0.0), (0.24, 0.0), (0.30, 0.07), (0.325, 0.22), (0.31, 0.38), (0.265, 0.50), (0.275, 0.53), (0.305, 0.50), (0.315, 0.53), (0.30, 0.57), (0.265, 0.58), (0.245, 0.53)], n=16, golge=[.5, .5, .75, .95, 1, .85, .7, .7, .9, 1, 1, .7], yumusak=75)
    a = m.agi["Bez"]
    for p in a[0]:
        t = np.arctan2(p[:, 0], p[:, 2])
        k = 1 + (0.045 * np.sin(3 * t + 0.6) + 0.02 * np.sin(7 * t)) * np.clip(p[:, 1] / 0.2, 0, 1)
        p[:, 0] *= k
        p[:, 2] *= k
    m.torna("Tahil", [(0.27, 0.53), (0.2, 0.575), (0.1, 0.61), (0, 0.62)], n=16, yumusak=80)
    return m


def cesme():
    """Sokak çeşmesi: kesme taş gövde, kemerli niş, lüle, yalak, silme. 2,8 x 3,3; önü z = 0,25'ten öne taşar."""
    m = Parca("Fountain", 45)
    # Ön yüz: iki ayak ve kemer taşları; niş arkada koyu
    for s in (-1, 1):
        for i in range(9):
            y0, y1 = i * 0.3, (i + 1) * 0.3
            a, b = (0.72, 1.32) if i % 2 else (0.66, 1.36)
            m.levha(("Bazalt", "Tas")[i % 2], [(s * 0.66, y0 + .003), (s * b, y0 + .003), (s * b, y1 - .003), (s * 0.66, y1 - .003)], 0.25, 0.42, oynat=0.006, pah=0.012)
    e = kemer_egrisi(16, 1.32) + (0, 1.45)
    kemer_taslari(m, e, 0.24, 0.25, 0.47, ("Bazalt", "Tas"), 11, kilit=True)
    m.yuz("Bazalt", [(-0.66, 0, 0.27), (0.66, 0, 0.27)] + [(p[0], p[1], 0.27) for p in e[::-1]], (0, 0, 1), (.45, .45) + tuple(np.linspace(.6, .6, len(e))))
    # Ayna taşı
    m.dik("Tas", -0.38, 0.72, 0.38, 1.34, 0.27, 0.33, pah=0.02)
    for i in range(8):
        a = i * math.pi / 4
        u = lambda r, t: np.array([0, 1.14]) + r * np.array([math.sin(t), math.cos(t)])
        m.levha("Tas", [u(0.02, a), u(0.07, a - .33), u(0.12, a), u(0.07, a + .33)], 0.33, 0.352, pah=0.008)
    m.cubuk("Bakir", (0, 0.92, 0.30), (0, 0.90, 0.52), 0.026, 10)
    m.cubuk("Bakir", (0, 0.905, 0.50), (0, 0.85, 0.53), 0.022, 8)
    m.cubuk("Su", (0, 0.86, 0.53), (0, 0.44, 0.56), 0.010, 6)
    # Yalak
    for a, b in (((-1.15, 0, 0.45), (1.15, 0.16, 1.20)), ((-1.15, 0.16, 1.06), (1.15, 0.56, 1.20)), ((-1.15, 0.16, 0.45), (-1.01, 0.56, 1.06)), ((1.01, 0.16, 0.45), (1.15, 0.56, 1.06))):
        m.blok("Bazalt", a, b, 0.018)
    m.yuz("Su", [(-1.01, 0.44, 0.42), (1.01, 0.44, 0.42), (1.01, 0.44, 1.06), (-1.01, 0.44, 1.06)], (0, 1, 0))
    m.blok("Bazalt", (-1.3, 0, 1.28), (1.3, 0.10, 1.85), 0.02)
    # Tepe silmesi dört yanda
    z0, z1 = -0.25, 0.47
    m.blok("Tas", (-1.42, 2.72, z0 - 0.04), (1.42, 2.84, z1 + 0.03), 0.02)
    m.blok("Tas", (-1.50, 2.84, z0 - 0.10), (1.50, 2.98, z1 + 0.10), 0.03)
    m.blok("Bazalt", (-1.36, 2.98, z0), (1.36, 3.12, z1), 0.05)
    return m


def fener():
    """Sokak feneri: döküm direk, kıvrık kol, camlı fener. Işık veren bölüm ayrı malzeme."""
    m = Parca("LampPost", 47)
    m.torna("Demir", [(0.15, 0), (0.15, 0.10), (0.11, 0.14), (0.085, 0.30), (0.095, 0.34), (0.06, 0.40), (0.048, 1.6), (0.062, 1.64), (0.062, 1.70), (0.042, 1.74), (0.036, 3.05), (0.055, 3.09), (0.055, 3.13), (0.0, 3.16)], n=10)
    for s in (-1, 1):
        N = 7
        c = [(s * 0.13 * math.sin(t), 2.86 + 0.13 * (1 - math.cos(t)), 0) for t in np.linspace(0, math.pi * 0.8, N)]
        for a, b in zip(c, c[1:]):
            m.cubuk("Demir", a, b, 0.010, 5)
    y0, y1, a, b = 3.18, 3.56, 0.115, 0.165
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.cubuk("Demir", (sx * a, y0, sz * a), (sx * b, y1, sz * b), 0.011, 5)
    for i in range(4):
        c, s = math.cos(i * math.pi / 2), math.sin(i * math.pi / 2)
        d = lambda x, y, z: (x * c + z * s, y, -x * s + z * c)
        m.yuz("Fener", [d(-a, y0, a - .004), d(a, y0, a - .004), d(b, y1, b - .004), d(-b, y1, b - .004)], d(0, 0, 1))
        m.cubuk("Demir", d(0, y0, a), d(0, y1, b), 0.006, 4)
        m.yuz("Demir", [d(-b - .03, y1, b + .03), d(b + .03, y1, b + .03), d(0.03, y1 + 0.15, 0.03), d(-0.03, y1 + 0.15, 0.03)], d(0, .5, 1))
    m.blok("Demir", (-a - .015, y0 - .03, -a - .015), (a + .015, y0, a + .015), 0.006)
    m.blok("Demir", (-b - .03, y1 - .012, -b - .03), (b + .03, y1 + .002, b + .03), 0.004)
    m.torna("Demir", [(0.032, y1 + 0.14), (0.04, y1 + 0.17), (0.015, y1 + 0.2), (0.022, y1 + 0.225), (0, y1 + 0.26)], n=8)
    return m


def bakirlar():
    """Bakırcı dükkânının duvar rafı: kazan, tepsi, ibrik, güğüm. 3,2 m; duvar z = 0."""
    m = Parca("CopperShelf", 49)
    def dik_daire(x, y, z, pro, n=20):
        m.torna("Bakir", pro, n=n, yumusak=50)
        a = m.agi["Bakir"]
        for i in range(-(len(pro) - 1), 0):
            p, q = a[0][i], a[1][i]
            a[0][i], a[1][i] = np.stack([p[:, 0] + x, -p[:, 2] + y, p[:, 1] + z], 1), np.stack([q[:, 0], -q[:, 2], q[:, 1]], 1)
    for y in (1.0, 1.75):
        m.blok("Ahsap", (-1.6, y, 0), (1.6, y + 0.045, 0.36), 0.008, damar=(1, 0, 0))
        for x in (-1.3, 0, 1.3):
            m.cekme("Ahsap", [(0.0, y - 0.24), (0.05, y - 0.22), (0.26, y - 0.03), (0.28, y)], x - 0.025, x + 0.025)
    guGum = np.array([(0, 0), (0.10, 0), (0.14, 0.08), (0.15, 0.17), (0.11, 0.27), (0.055, 0.34), (0.05, 0.40), (0.075, 0.43), (0.05, 0.43), (0, 0.41)])
    kazan = np.array([(0, 0), (0.12, 0.01), (0.19, 0.08), (0.20, 0.17), (0.215, 0.19), (0.195, 0.19), (0.18, 0.09), (0, 0.03)])
    for x, y, p, s in ((-1.35, 1.05, guGum, 1), (-0.95, 1.05, kazan, 1), (-0.5, 1.05, guGum, .8), (-0.1, 1.05, kazan, .8), (0.4, 1.05, guGum, 1.1), (0.85, 1.05, kazan, 1.0), (1.3, 1.05, guGum, .9),
                       (-1.2, 1.80, kazan, .9), (-0.6, 1.80, guGum, .9), (0.1, 1.80, kazan, 1.0), (0.7, 1.80, guGum, 1), (1.2, 1.80, kazan, .8)):
        m.torna("Bakir", p * s + (0, y), orta=(x, 0, 0.19), n=16, yumusak=50)
    for x, r in ((-1.1, 0.30), (-0.4, 0.36), (0.38, 0.33), (1.12, 0.28)):
        dik_daire(x, 2.62, 0.02, [(r, 0.05), (r * 0.97, 0.06), (r * 0.86, 0.02), (r * 0.5, 0.025), (r * 0.2, 0.03), (0, 0.045)])
    return m


PARCALAR = (kose_tasi, silme, konsollar, supurgelik, harpusta, kemer_halkasi, pencere, pencere_demiri, kucuk_pencere, avlu_penceresi, kapi, kapi_cercevesi, kapi_kanadi, oda_kanadi, ev_kapisi, oluk, sacak,
            cumba, toprak_dam, log, baca, sedir, kuyu, tandir, dam_yatagi, tente, tezgah, cuval, cesme, fener, bakirlar)


if __name__ == "__main__":
    os.makedirs(CIKTI, exist_ok=True)
    for islev in PARCALAR:
        islev().yaz()
