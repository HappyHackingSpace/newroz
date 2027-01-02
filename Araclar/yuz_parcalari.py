"""
Halkın yüzlerini kurar (#94): hazır halk kitinin kafasından genç, orta yaşlı, yaşlı ve çocuk yüzleri; tel tel kaş,
kirpik, bıyık ve sakal; gözeneği, kırışığı ve kirli sakalı olan ten dokuları.

  python Araclar/yuz_parcalari.py

Çıktı: Kaynaklar/Modeller/yuz_erkek.glb, yuz_kadin.glb ve Kaynaklar/Modeller/yuz/*.png. Oyuna Araclar/yuz_aktar.py taşır.
"""
import os

import cv2
import numpy as np

from hikaye_karakterleri import KOK
from karakter_parcalari import birim, normaller, yumusak
from kiyafet_parcalari import Giysiler

B = 1024
# Yüzün önemli noktaları (m; x sağ-sol, y yukarı, z ön)
NOKTA = {
    "erkek": dict(goz=(0.0337, 1.6986, 0.0660), kas=1.7082, kok=(1.6969, 0.0916), uc=(1.6569, 0.1152), alt=(1.6430, 0.0950), ust_dudak=(1.6305, 0.0954), agiz=(1.6233, 0.0900),
                  alt_dudak=(1.6153, 0.0912), cene=(1.5940, 0.0861), agiz_en=0.0250, kafa="Sphere.005_Retopology.004", tepe=1.81, boyun=1.5750),
    "kadin": dict(goz=(0.0345, 1.6393, 0.0072), kas=1.6560, kok=(1.6381, 0.0358), uc=(1.6014, 0.0587), alt=(1.5875, 0.0390), ust_dudak=(1.5776, 0.0430), agiz=(1.5703, 0.0343),
                  alt_dudak=(1.5660, 0.0367), cene=(1.5412, 0.0295), agiz_en=0.0235, kafa="Superhero_Female", tepe=1.751, boyun=1.5250),
}

# ---------------------------------------------------------------- yüz biçimleri (mm)
YUZLER = {
    "erkek": {
        "yuz_e_genc1": dict(doku="genc", burun_kemer=0.8, yuz_en=-1.5, asim=1),
        "yuz_e_genc2": dict(doku="genc", burun_boy=1.5, burun_en=1.2, cene_en=2.0, dudak=0.8, yanak=1.5, kulak=2.0, asim=2),
        "yuz_e_olgun1": dict(doku="olgun", burun_kemer=2.8, burun_boy=3.0, yuz_en=-2.5, elmacik=1.2, yanak=-2.0, cene_boy=2.5, kas_sirti=1.0, asim=3),
        "yuz_e_olgun2": dict(doku="olgun", burun_en=2.6, burun_boy=1.5, yuz_en=2.5, yanak=4.0, gerdan=5.0, cene_en=3.0, sarkma=1.5, dudak=0.6, asim=4),
        "yuz_e_olgun3": dict(doku="olgun", burun_kemer=1.2, burun_boy=2.2, burun_en=1.2, cene_boy=1.0, kas_sirti=1.6, goz_kapak=0.8, cene_en=1.5, kulak=2.5, asim=5),
        "yuz_e_yasli1": dict(doku="yasli", burun_kemer=3.0, burun_boy=5.0, burun_en=2.0, yuz_en=-2.5, yanak=-4.5, elmacik=2.5, sakak=-2.0, goz_kapak=1.6, goz=-0.05, sarkma=2.0, kulak=5.0, dudak=-1.2, cene_boy=1.5, asim=6),
        "yuz_e_yasli2": dict(doku="yasli", burun_boy=3.8, burun_en=3.6, yuz_en=1.5, yanak=2.0, gerdan=6.0, sarkma=4.0, goz_kapak=1.8, goz=-0.06, kulak=5.0, dudak=-0.8, kas_sirti=1.0, asim=7),
        "yuz_e_cocuk": dict(doku="cocuk", cocuk=1.0, kulak=2.5, asim=8),
        # Demirci Kawa: çıkık kaş, kemerli burun, geniş çene
        "yuz_e_kawa": dict(doku="olgun", burun_kemer=2.2, burun_boy=2.0, burun_en=1.0, cene_en=3.2, cene_boy=1.6, kas_sirti=2.2, elmacik=1.2, yanak=0.5, goz_kapak=1.3, goz=-0.03, kulak=1.0, asim=9),
    },
    "kadin": {
        "yuz_k_genc1": dict(doku="genc", asim=11),
        "yuz_k_genc2": dict(doku="genc", burun_kemer=1.2, burun_boy=1.6, yuz_en=1.5, yanak=2.0, dudak=-0.5, cene_en=1.0, asim=12),
        "yuz_k_olgun1": dict(doku="olgun", burun_kemer=2.2, burun_boy=2.4, yuz_en=-1.5, elmacik=1.2, yanak=-1.2, cene_boy=2.0, asim=13),
        "yuz_k_olgun2": dict(doku="olgun", burun_en=2.0, burun_boy=1.2, yuz_en=2.0, yanak=3.6, gerdan=4.0, sarkma=1.2, asim=14),
        "yuz_k_yasli1": dict(doku="yasli", burun_kemer=1.8, burun_boy=4.2, burun_en=1.5, yuz_en=-1.0, yanak=-3.0, elmacik=1.5, sakak=-1.5, goz_kapak=1.5, goz=-0.06, sarkma=2.2, kulak=3.5, dudak=-1.4, asim=15),
        "yuz_k_yasli2": dict(doku="yasli", burun_boy=3.0, burun_en=2.6, yuz_en=1.5, yanak=2.4, gerdan=4.5, sarkma=3.0, goz_kapak=1.6, goz=-0.05, kulak=3.0, dudak=-1.0, asim=16),
        "yuz_k_cocuk": dict(doku="cocuk", cocuk=1.0, asim=17),
    },
}


def tepe(p, c, r):
    """İki yana bakışık yumuşak tümsek: merkezde 1, r uzakta 0,37."""
    q = np.column_stack([np.abs(p[:, 0]), p[:, 1], p[:, 2]])
    return np.exp(-(((q - np.array(c)) / np.array(r)) ** 2).sum(1))


def bicimle(p, N, b):
    """Noktaları yüz biçimine göre kaydırır. Alın üstü, şakağın arkası ve boyun yerinde kalır: başlık ve yaka otursun."""
    p = p.copy()
    mm = {k: v / 1000.0 for k, v in b.items() if k not in ("doku", "asim", "goz", "cocuk")}
    al = lambda k: mm.get(k, 0.0)
    isaret = np.sign(p[:, 0]) * yumusak(0.0, 0.006, np.abs(p[:, 0]))
    gx, gy, gz = N["goz"]
    uy, uz = N["uc"]
    ky, kz = N["kok"]
    ay, az = N["agiz"]
    cy, cz = N["cene"]
    q = p.copy()
    d = np.zeros_like(p)
    on = yumusak(gz - 0.050, gz - 0.010, q[:, 2])
    # Burun
    d[:, 2] += al("burun_kemer") * tepe(q, (0, ky * 0.55 + uy * 0.45, kz + 0.006), (0.009, 0.0135, 0.030))
    m = tepe(q, (0, uy, uz - 0.004), (0.017, 0.015, 0.024))
    d[:, 2] += 0.55 * al("burun_boy") * m
    d[:, 1] -= 0.85 * al("burun_boy") * m
    d[:, 0] += al("burun_en") * isaret * tepe(q, (0.013, uy - 0.004, uz - 0.020), (0.010, 0.011, 0.020))
    # Yanak, elmacık, şakak: yüzeyin dışına doğru
    dis = birim(np.column_stack([q[:, 0] * 1.3, 0 * q[:, 0], q[:, 2] - (gz - 0.075)]))
    d += al("yanak") * tepe(q, (0.046, ay + 0.010, gz - 0.016), (0.019, 0.022, 0.032))[:, None] * dis
    d += al("elmacik") * tepe(q, (0.050, gy - 0.021, gz - 0.008), (0.016, 0.010, 0.026))[:, None] * dis
    d += al("sakak") * tepe(q, (0.066, gy + 0.014, gz - 0.022), (0.014, 0.018, 0.018))[:, None] * dis
    # Yüzün alt yarısının eni
    alt = yumusak(gy, gy - 0.035, q[:, 1]) * yumusak(N["boyun"] - 0.004, cy + 0.004, q[:, 1])
    d[:, 0] += al("yuz_en") * isaret * alt * on * yumusak(0.0, 0.05, np.abs(q[:, 0]))
    d[:, 0] += al("cene_en") * isaret * tepe(q, (0.054, cy + 0.022, gz - 0.046), (0.022, 0.020, 0.034))
    m = tepe(q, (0, cy, cz - 0.006), (0.026, 0.017, 0.032))
    d[:, 1] -= al("cene_boy") * m
    d[:, 2] += 0.5 * al("cene_boy") * m
    d[:, 1] -= al("gerdan") * tepe(q, (0, cy - 0.006, cz - 0.040), (0.036, 0.014, 0.024))
    d[:, 2] += 0.5 * al("gerdan") * tepe(q, (0, cy - 0.014, cz - 0.036), (0.034, 0.014, 0.024))
    m = tepe(q, (0.036, cy + 0.006, gz - 0.018), (0.012, 0.014, 0.026))
    d[:, 1] -= al("sarkma") * m
    d[:, 0] += 0.6 * al("sarkma") * isaret * m
    d[:, 2] += al("kas_sirti") * tepe(q, (0.026, N["kas"] - 0.001, kz - 0.006), (0.024, 0.006, 0.020))
    # Dudak
    for (dy, dz), yon in ((N["ust_dudak"], 1), (N["alt_dudak"], -1)):
        m = tepe(q, (0, dy, dz), (0.018, 0.0045, 0.012))
        d[:, 2] += al("dudak") * m
        d[:, 1] += 0.5 * al("dudak") * yon * m
    # Kitin ağzı asık: uçları biraz kalkar
    d[:, 1] += (0.0009 + 0.0011 * b.get("cocuk", 0.0)) * tepe(q, (N["agiz_en"], ay, az - 0.008), (0.009, 0.007, 0.016))
    # Kitin gözü faltaşı gibi açık: üst kapak herkeste biraz iner, alt kapak çok az kalkar
    d[:, 1] -= (0.0021 - 0.0006 * b.get("cocuk", 0.0) + al("goz_kapak")) * tepe(q, (gx + 0.002, gy + 0.0088, gz + 0.016), (0.015, 0.0042, 0.016))
    d[:, 1] += 0.0008 * tepe(q, (gx, gy - 0.0085, gz + 0.014), (0.013, 0.0035, 0.016))
    # Kulak: başın yanında dışarı taşan yer
    kulak = yumusak(0.071, 0.082, np.abs(q[:, 0])) * yumusak(gy - 0.050, gy - 0.038, q[:, 1]) * yumusak(gy + 0.030, gy + 0.016, q[:, 1])
    d[:, 0] += 0.6 * al("kulak") * isaret * kulak
    d[:, 1] -= al("kulak") * kulak * yumusak(gy + 0.01, gy - 0.03, q[:, 1])
    # Kimsenin iki yanı bir değil
    rg = np.random.RandomState(b.get("asim", 0))
    for _ in range(5):
        c = np.array([rg.uniform(-0.05, 0.05), rg.uniform(cy, gy + 0.01), gz + rg.uniform(-0.01, 0.02)])
        d += rg.uniform(-0.0009, 0.0009, 3) * np.exp(-(((q - c) / 0.022) ** 2).sum(1))[:, None]
    p = p + d
    if b.get("cocuk"):
        k = b["cocuk"]
        # Yüzün altı kısa, burun ve çene küçük, yanaklar dolgun, boyun ince
        kisa = yumusak(N["boyun"] - 0.012, cy - 0.002, q[:, 1])
        t = np.clip((gy - q[:, 1]) / (gy - cy), 0, 1.0)
        p[:, 1] += 0.0165 * k * t * kisa * yumusak(gz - 0.10, gz - 0.03, q[:, 2])
        m = tepe(q, (0, uy + 0.004, uz), (0.017, 0.022, 0.026)) * k
        p[:, 2] -= (0.0095 if cz < 0.06 else 0.0125) * m * yumusak(kz - 0.004, uz, q[:, 2])
        p[:, 1] += 0.0035 * m
        p[:, 0] -= 0.0025 * isaret * tepe(q, (0.013, uy - 0.004, uz - 0.020), (0.010, 0.012, 0.020)) * k
        p[:, 2] -= 0.0060 * k * tepe(q, (0, cy, cz), (0.030, 0.016, 0.020))
        p[:, 2] -= 0.0040 * k * tepe(q, (0.020, N["kas"], kz), (0.040, 0.010, 0.020))
        p += 0.0035 * k * tepe(q, (0.042, ay + 0.014, gz - 0.006), (0.020, 0.018, 0.030))[:, None] * dis
        p[:, 0] -= (0.0045 if cz < 0.06 else 0.0085) * k * isaret * tepe(q, (0.054, cy + 0.018, gz - 0.046), (0.022, 0.022, 0.040))
        p[:, 0] -= 0.20 * k * q[:, 0] * tepe(q, (0.012, ay, az), (0.022, 0.014, 0.026))
        # Ensede daha yukarıdan başlar, yoksa saçın altında çıkıntı kalır
        boyun = yumusak(cy + 0.004 + 0.040 * yumusak(gz - 0.085, gz - 0.130, q[:, 2]), N["boyun"] - 0.004, q[:, 1])
        dar = 0.16 if cz < 0.06 else 0.27
        p[:, 0] *= 1 - dar * k * boyun
        p[:, 2] = p[:, 2] + (gz - 0.085 - p[:, 2]) * dar * k * boyun
    # Gözler: kapaklarıyla birlikte büyür ya da küçülür
    buyu = b.get("goz", 0.0) + 0.15 * b.get("cocuk", 0.0)
    if buyu:
        for s in (-1, 1):
            c = np.array([s * gx, gy, gz])
            r = np.linalg.norm((p - c) * (1, 1, 0.6), axis=1)
            p += (p - c) * (1, 1, 0.5) * (buyu * yumusak(0.030, 0.015, r))[:, None]
    return p


# ---------------------------------------------------------------- ağ
def incelt(v, f, bolge):
    """Bölgedeki üçgenleri dörde böler, yeni noktaları Loop kuralıyla yumuşatır; kenarda delik kalmaz.

    Her nokta için eski noktaların ağırlıklarını da verir (kemik ağırlığı için)."""
    n = len(v)
    kenar = {}
    for t, (a, b, c) in enumerate(f):
        for x, y, z in ((a, b, c), (b, c, a), (c, a, b)):
            kenar.setdefault((min(x, y), max(x, y)), []).append(z)
    bol = {k for k in kenar if bolge[k[0]] and bolge[k[1]]}
    A = [dict([(i, 1.0)]) for i in range(n)]
    komsu = [set() for _ in range(n)]
    acik = np.zeros(n, bool)
    for (a, b), z in kenar.items():
        komsu[a].add(b)
        komsu[b].add(a)
        if len(z) == 1:
            acik[[a, b]] = True
    ic = np.array([bolge[i] and not acik[i] and all(bolge[j] for j in komsu[i]) for i in range(n)])
    for i in np.nonzero(ic)[0]:
        k = len(komsu[i])
        be = 3 / 16 if k == 3 else 3 / (8 * k)
        A[i] = {i: 1 - k * be, **{j: be for j in komsu[i]}}
    yeni = {}
    for (a, b) in bol:
        z = kenar[(a, b)]
        yeni[(a, b)] = len(A)
        A.append({a: 3 / 8, b: 3 / 8, z[0]: 1 / 8, z[1]: 1 / 8} if len(z) == 2 else {a: 0.5, b: 0.5})
    g, kok = [], []
    for t, (a, b, c) in enumerate(f):
        o = [yeni.get((min(x, y), max(x, y))) for x, y in ((a, b), (b, c), (c, a))]
        k = [a, b, c]
        if None not in o:
            u = [(a, o[0], o[2]), (o[0], b, o[1]), (o[2], o[1], c), (o[0], o[1], o[2])]
        elif o == [None] * 3:
            u = [(a, b, c)]
        else:
            # Çokgeni bir yeni noktadan yelpaze gibi böl
            cok = []
            for i in range(3):
                cok.append(k[i])
                if o[i] is not None:
                    cok.append(o[i])
            s = next(i for i, q in enumerate(cok) if q >= n)
            cok = cok[s:] + cok[:s]
            u = [(cok[0], cok[i], cok[i + 1]) for i in range(1, len(cok) - 1)]
        g += u
        kok += [t] * len(u)
    return A, np.array(g), np.array(kok), yeni


def uygula(A, d):
    return np.array([sum(w * d[i] for i, w in a.items()) for a in A])


class Kafa:
    """Kitin kafası: kaynaklı ağ, yüzü inceltilmiş, doku alanı yüze ayrılmış."""

    def __init__(self, m, N):
        self.N = N
        v, f, w, uv = m.mesh(N["kafa"])
        _, ilk, ix = np.unique(np.round(v, 5), axis=0, return_index=True, return_inverse=True)
        ix = ix.ravel()
        V, W, F = v[ilk], w[ilk], ix[f]
        tamam = (F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])
        F, f = F[tamam], f[tamam]
        gz, cy = N["goz"][2], N["cene"][0]
        bolge = (V[:, 2] > gz - 0.052) & (V[:, 1] > cy - 0.030) & (V[:, 1] < N["kas"] + 0.050)
        A, G, kok, yeni = incelt(V, F, bolge)
        self.v, self.f = uygula(A, V), G
        self.w = uygula(A, W)
        # Köşe başına doku yeri: yeni noktalar kenarın ortasında
        kuv = np.zeros((len(G), 3, 2))
        ters = {y: k for k, y in yeni.items()}
        for i, (t, u) in enumerate(zip(kok, G)):
            kose = {F[t][j]: uv[f[t][j]] for j in range(3)}
            for j in range(3):
                kuv[i, j] = kose[u[j]] if u[j] in kose else (kose[ters[u[j]][0]] + kose[ters[u[j]][1]]) / 2
        self.kuv = kuv
        self.paketle()
        self.yakaya_in()

    def paketle(self):
        """Yüz adası dokunun çoğunu alır, yanlar ve boyun altta kalan şeride sığar."""
        par = {}

        def bul(a):
            while par.setdefault(a, a) != a:
                par[a] = par[par[a]]
                a = par[a]
            return a

        anahtar = np.round(self.kuv * 4096).astype(int)
        for t in anahtar:
            k = [bul(tuple(q)) for q in t]
            par[k[1]] = k[0]
            par[bul(k[2])] = bul(k[0])
        ada = np.array([hash(bul(tuple(t[0]))) for t in anahtar])
        adalar = []
        for a in np.unique(ada):
            s = ada == a
            q = self.kuv[s].reshape(-1, 2)
            adalar.append((int(s.sum()), s, q.min(0), q.max(0)))
        adalar.sort(key=lambda x: -np.prod(x[3] - x[2]))
        self.adalar = adalar
        self.eski = self.kuv.copy()
        yuz = max(adalar, key=lambda x: x[0])
        pay, yeni = 6 / B, np.zeros_like(self.kuv)
        en, boy = yuz[3] - yuz[2]
        k = min((1 - 2 * pay) / en, 0.70 / boy)
        yeni[yuz[1]] = (self.kuv[yuz[1]] - yuz[2]) * k + pay
        x, y, sira, k2 = pay, pay * 3 + boy * k, 0.0, None
        oteki = [a for a in adalar if a is not yuz]
        kalan = 1 - y - pay
        # Sığan en büyük ölçek
        for k2 in np.linspace(k, 0.1, 200):
            xx, yy, s, sig = pay, y, 0.0, True
            yer = []
            for a in oteki:
                e, h = (a[3] - a[2]) * k2
                if xx + e > 1 - pay:
                    xx, yy, s = pay, yy + s + pay * 2, 0.0
                if yy + h > 1 - pay or xx + e > 1 - pay:
                    sig = False
                    break
                yer.append((xx, yy))
                xx, s = xx + e + pay * 2, max(s, h)
            if sig:
                break
        for a, (xx, yy) in zip(oteki, yer):
            yeni[a[1]] = (self.kuv[a[1]] - a[2]) * k2 + (xx, yy)
        self.kuv = yeni
        # Oyun ağı: doku dikişinde nokta ikiye ayrılır
        kose = np.column_stack([self.f.ravel(), np.round(yeni.reshape(-1, 2) * 65536).astype(int)])
        _, ilk, ters = np.unique(kose, axis=0, return_index=True, return_inverse=True)
        self.nokta, self.uv, self.of = self.f.ravel()[ilk], yeni.reshape(-1, 2)[ilk], ters.reshape(-1, 3)

    def kapak_uzak(self, p):
        """Göz açıklığının kenarına uzaklık (m)."""
        q, en_az = np.stack([np.abs(p[..., 0]), p[..., 1]], -1), np.full(p.shape[:2], 1.0)
        for hat in (self.kapak_ust[:, :2], self.kapak_alt[:, :2]):
            for a, b in zip(hat[:-1], hat[1:]):
                t = np.clip(((q - a) @ (b - a)) / max((b - a) @ (b - a), 1e-12), 0, 1)
                en_az = np.minimum(en_az, np.linalg.norm(q - a - t[..., None] * (b - a), axis=-1))
        return np.where(p[..., 2] > self.N["goz"][2] - 0.02, en_az, 1.0)

    def yakaya_in(self):
        """Kitin boynu yakanın hemen altında kesik: kenarı gömleğin içine uzatılır, yukarıdan bakınca boşluk görünmez."""
        say = {}
        for a, b, c in self.of:
            for x, y in ((a, b), (b, c), (c, a)):
                say.setdefault(tuple(sorted((self.nokta[x], self.nokta[y]))), []).append((x, y))
        kenar = [q[0] for q in say.values() if len(q) == 1 and self.v[self.nokta[q[0][0]], 1] < self.N["boyun"]]
        nokta = sorted({i for k in kenar for i in k})
        sira = {}
        v, w, uv = [], [], []
        for i in nokta:
            p = self.v[self.nokta[i]]
            sira[i] = len(self.nokta) + len(v)
            v.append(p * (0.86, 1, 1) + (0, -0.055, 0.14 * (-0.035 - p[2])))
            w.append(self.w[self.nokta[i]])
            uv.append(self.uv[i])
        ilk = len(self.v)
        self.v, self.w, self.uv = np.vstack([self.v, v]), np.vstack([self.w, w]), np.vstack([self.uv, uv])
        self.nokta = np.concatenate([self.nokta, np.arange(ilk, ilk + len(v))])
        ek = np.array([t for x, y in kenar for t in ((y, x, sira[x]), (y, sira[x], sira[y]))])
        self.of = np.vstack([self.of, ek])
        self.f = self.nokta[self.of]

    def haritalar(self):
        """Doku pikseli başına: yüzeydeki yer (bükülmemiş kafada), eski doku yeri, dolu mu."""
        yer, eski, dolu = np.zeros((B, B, 3)), np.zeros((B, B, 2)), np.zeros((B, B), bool)
        for t in range(len(self.kuv)):
            q = self.kuv[t] * B - 0.5
            a, b = np.floor(q.min(0)).astype(int) - 1, np.ceil(q.max(0)).astype(int) + 2
            a, b = np.maximum(a, 0), np.minimum(b, B)
            X, Y = np.meshgrid(np.arange(a[0], b[0]), np.arange(a[1], b[1]))
            D = (q[1, 0] - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[2, 0] - q[0, 0]) * (q[1, 1] - q[0, 1])
            if abs(D) < 1e-9:
                continue
            s = ((X - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[2, 0] - q[0, 0]) * (Y - q[0, 1])) / D
            r = ((q[1, 0] - q[0, 0]) * (Y - q[0, 1]) - (X - q[0, 0]) * (q[1, 1] - q[0, 1])) / D
            ic = (s > -0.02) & (r > -0.02) & (s + r < 1.02)
            o = np.stack([1 - s - r, s, r], -1)[ic]
            yer[Y[ic], X[ic]], eski[Y[ic], X[ic]], dolu[Y[ic], X[ic]] = o @ self.v[self.f[t]], o @ self.eski[t], True
        return yer, eski, dolu


def doku_oku(m, ad):
    """Kitin derisinin dokusu; aynı dosyada kıyafetin, saçın ve gözün de Normal haritası var."""
    j = m.j
    for im in j["images"]:
        if "Superhero" in im.get("name", "") and ad in im["name"]:
            bv = j["bufferViews"][im["bufferView"]]
            o = bv.get("byteOffset", 0)
            return cv2.imdecode(np.frombuffer(bytes(m.b[o:o + bv["byteLength"]]), np.uint8), cv2.IMREAD_COLOR)[:, :, ::-1] / 255.0
    raise KeyError(ad)


# ---------------------------------------------------------------- yüzün bölgeleri (bükülmemiş kafadaki yere göre)
def aci(p, N):
    return np.degrees(np.arctan2(np.abs(p[..., 0]), p[..., 2] - (N["goz"][2] - 0.075)))


def kulak_mi(p, N):
    gy = N["goz"][1]
    return yumusak(0.0765, 0.0800, np.abs(p[..., 0])) * yumusak(gy - 0.050, gy - 0.044, p[..., 1]) * yumusak(gy + 0.024, gy + 0.018, p[..., 1])


def sac_bolgesi(p, N, acilma=0.0):
    """Saç çizgisinin üstünde 1. acilma: alnın iki yanında saçın ne kadar çekildiği (m)."""
    a, k = aci(p, N), N["kas"]
    cizgi = np.interp(a, (0, 22, 38, 50, 58, 64, 70, 84, 88, 98, 106, 130, 180), np.array((50, 50 + 1000 * acilma * 0.5, 47 + 1000 * acilma, 30 + 800 * acilma, 14, 4, -24, -32, -16, -20, -50, -68, -72)) / 1000.0)
    return (p[..., 1] - k - cizgi) * 1000.0


def dudak_mi(p, N):
    ay, az = N["agiz"]
    u = np.clip(np.abs(p[..., 0]) / N["agiz_en"], 0, 1)
    ust, alt = N["ust_dudak"][0] - ay, ay - N["alt_dudak"][0]
    h = np.where(p[..., 1] > ay, ust * 1.05 * (1 - u ** 2.2), alt * 1.35 * (1 - u ** 2.0)) + 1e-5
    return yumusak(1.15, 0.85, np.abs(p[..., 1] - ay) / h) * (np.abs(p[..., 0]) < N["agiz_en"]) * (p[..., 2] > az - 0.022)


def sakal_bolgesi(p, N):
    """(sakal, bıyık): sıklık 0-1."""
    a, ay, cy = aci(p, N), N["agiz"][0], N["cene"][0]
    x, y = np.abs(p[..., 0]), p[..., 1]
    ust = np.interp(a, (0, 14, 22, 30, 42, 56, 68, 76, 84, 92), np.array((-11, -12, -7, 3, 9, 16, 30, 46, 46, 20)) / 1000.0) + ay
    alt = np.interp(a, (0, 40, 70, 90, 100), np.array((-28, -26, -12, 4, 12)) / 1000.0) + cy
    s = yumusak(ust + 0.003, ust - 0.005, y) * yumusak(alt - 0.006, alt + 0.006, y) * yumusak(96, 86, a)
    by = yumusak(N["alt"][0] + 0.001, N["alt"][0] - 0.003, y) * yumusak(N["ust_dudak"][0] + 0.0005, N["ust_dudak"][0] + 0.002, y + np.clip(x - 0.010, 0, 1) * 0.30) * yumusak(N["agiz_en"] + 0.007, N["agiz_en"] + 0.001, x)
    yan = yumusak(0.0065, 0.0035, np.abs(x - N["agiz_en"] - 0.0035)) * yumusak(cy, cy + 0.012, y) * yumusak(ay + 0.008, ay + 0.001, y)
    d = 1 - dudak_mi(p, N)
    k = 1 - kulak_mi(p, N)
    return np.maximum(s, 0.9 * yan) * d * k, by * d * (p[..., 2] > N["agiz"][1] - 0.02)


def kas_egrisi(N, kadin):
    """Kaşın alt-orta çizgisi: |x|'e göre yükseklik ve kalınlık (m)."""
    k = N["kas"] + (0.0035 if kadin else 0.0015)
    return (lambda x: k + np.interp(x, (0.009, 0.020, 0.036, 0.046, 0.058), np.array((-1.5, 0.3, 2.6, 2.2, -2.4)) / 1000),
            lambda x: np.interp(x, (0.008, 0.012, 0.024, 0.040, 0.050, 0.059), np.array((0.6, 2.7, 3.0, 2.4, 1.5, 0.4) if not kadin else (0.5, 2.1, 2.4, 2.0, 1.3, 0.4)) / 1000))


# ---------------------------------------------------------------- ten dokuları
def gur(tohum, hucre, oktav=3):
    """Ortalaması 0, sapması 1 olan pürüz; hucre piksel."""
    rg, t, g = np.random.RandomState(tohum), np.zeros((B, B), np.float32), 1.0
    for _ in range(oktav):
        n = max(2, int(round(B / max(hucre, 1.0))))
        t += g * cv2.resize(rg.randn(n, n).astype(np.float32), (B, B), interpolation=cv2.INTER_CUBIC)
        hucre, g = hucre / 2, g * 0.55
    return (t - t.mean()) / t.std()


def cizik(p, noktalar, en, derin):
    """Yüzdeki bir kırışık: noktalardan (|x|, y; mm) geçen çizginin iki ucu sığlaşan oyuğu."""
    q = np.array(noktalar, float) / 1000
    x, y = np.abs(p[..., 0]), p[..., 1]
    en_az, pay = np.full(x.shape, 1.0), np.zeros(x.shape)
    boy = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))])
    for i in range(len(q) - 1):
        d = q[i + 1] - q[i]
        t = np.clip(((x - q[i, 0]) * d[0] + (y - q[i, 1]) * d[1]) / (d @ d), 0, 1)
        u = np.hypot(x - q[i, 0] - t * d[0], y - q[i, 1] - t * d[1])
        s = (boy[i] + t * (boy[i + 1] - boy[i])) / boy[-1]
        yakin = u < en_az
        en_az, pay = np.where(yakin, u, en_az), np.where(yakin, np.clip(4 * np.minimum(s, 1 - s), 0, 1) ** 0.7, pay)
    return -derin * pay * np.exp(-((en_az * 1000 / en) ** 2))


def kil_izi(tohum, yogun, boy, yon, en=0.7):
    """Doku üstünde kısa kıl izleri (0-1): yogun, piksel başına kıl sayısı."""
    rg, k = np.random.RandomState(tohum), 2
    im = np.zeros((B * k, B * k), np.uint8)
    for y, x in zip(*np.nonzero(rg.rand(B, B) < yogun)):
        a = yon[y, x] + rg.normal(0, 0.30)
        r = boy * rg.uniform(0.6, 1.3) * k
        cv2.line(im, (x * k, y * k), (int(x * k + np.cos(a) * r), int(y * k + np.sin(a) * r)), int(rg.uniform(150, 255)), max(1, int(round(en * k))), cv2.LINE_AA)
    return cv2.resize(im, (B, B), interpolation=cv2.INTER_AREA) / 255.0


def ten(k, m, cins, yas):
    """Renk (A: saç ve kaş) ile yüzey (RG normal, B pürüzlülük, A: kirli sakal) dokuları."""
    N, kadin = k.N, cins == "kadin"
    yer, eski, dolu = k.haritalar()
    al = lambda ad: cv2.remap(doku_oku(m, ad).astype(np.float32), (eski[..., 0] * 1024 - 0.5).astype(np.float32), (eski[..., 1] * 1024 - 0.5).astype(np.float32), cv2.INTER_CUBIC)
    kenar = np.uint8(~dolu)
    renk, nor = al("Dark"), al("Normal") * 2 - 1
    p = yer
    x, y, z = np.abs(p[..., 0]), p[..., 1], p[..., 2]
    gx, gy, gz = N["goz"]
    uy, ay, cy = N["uc"][0], N["agiz"][0], N["cene"][0]
    t = {"cocuk": 0.0, "genc": 0.15, "olgun": 0.55, "yasli": 1.0}[yas]
    tohum = {"cocuk": 1, "genc": 2, "olgun": 3, "yasli": 4}[yas] * 10 + kadin
    leke = lambda c, r: tepe(p.reshape(-1, 3), c, r).reshape(B, B)
    yuz = (z > gz - 0.06) & (x < 0.078)

    # Kitin boyalı gölgeleri hafifler; rengi yerinde kalır
    agir = cv2.GaussianBlur(np.where(dolu[..., None], renk, 0), (0, 0), 60) / np.maximum(cv2.GaussianBlur(dolu.astype(np.float32), (0, 0), 60), 1e-3)[..., None]
    dudak = dudak_mi(p, N)
    goz_ici = yumusak(0.0165, 0.0135, np.hypot(x - gx, (y - gy) * 1.35)) * (z > gz - 0.03)
    c = renk * 0.38 + agir * 0.62
    c = c * (1 - 0.55 * dudak[..., None]) + renk * 0.55 * dudak[..., None]
    gri = c.mean(-1, keepdims=True)
    c = gri + (c - gri) * 0.60
    # Kan: yanak, burun ucu, kulak, göz altı; alın daha sarı
    kan = 0.55 * leke((0.046, gy - 0.032, gz), (0.020, 0.016, 0.040)) + 0.75 * leke((0.006, uy - 0.002, N["uc"][1]), (0.015, 0.012, 0.03)) + 0.8 * kulak_mi(p, N) + 0.25 * leke((0, cy, N["cene"][1]), (0.014, 0.008, 0.03))
    kan *= (0.8, 0.55, 0.65, 0.85)[("cocuk", "genc", "olgun", "yasli").index(yas)] * (1 + 0.25 * gur(tohum, 60))
    c *= 1 + np.clip(kan, 0, 1.3)[..., None] * np.array([0.05, -0.13, -0.15])
    c *= 1 + (leke((0.0, N["kas"] + 0.022, gz + 0.03), (0.05, 0.022, 0.06)) * 0.05)[..., None] * np.array([0.6, 0.6, -0.8])
    c *= 1 - (leke((gx, gy - 0.0125, gz + 0.012), (0.015, 0.0045, 0.03)) * (0.05 + 0.13 * t))[..., None] * np.array([0.9, 1.15, 0.9])
    c *= 1 + (0.030 * gur(tohum + 1, 90) + 0.018 * gur(tohum + 2, 16) + 0.018 * gur(tohum + 3, 3.5, 2))[..., None] * np.array([0.8, 1.0, 1.1])
    # Çil, ben ve yaşlılık lekeleri
    rg = np.random.RandomState(tohum)
    nokta = np.zeros((B, B), np.float32)
    ys, xs = np.nonzero(dolu & (dudak < 0.1))
    for boy, sayi, guc in ((1.6, 90, 0.16), (2.6, 14, 0.45)) + (((9, 22 if t > 0.9 else 4, 0.20), (5, 50 if t > 0.9 else 12, 0.16)) if t > 0.5 else ()):
        for i in rg.randint(0, len(ys), sayi):
            r = boy * rg.uniform(0.6, 1.4)
            cv2.ellipse(nokta, ((float(xs[i]), float(ys[i])), (2 * r, 2 * r * rg.uniform(0.6, 1)), rg.uniform(0, 180)), float(guc * rg.uniform(0.5, 1)), -1, cv2.LINE_AA)
    c *= 1 - cv2.GaussianBlur(nokta, (0, 0), 0.9)[..., None] * np.array([0.55, 0.85, 1.0])

    # Kabartı (mm): gözenek ve ince çizgiler, sonra kırışıklar
    h = np.zeros((B, B))
    gozenek = np.clip(gur(tohum + 4, 4.2, 2), 0.2, 3) * (0.35 + 0.9 * leke((0.012, uy, N["uc"][1]), (0.03, 0.02, 0.05)) + 0.5 * leke((0.03, gy - 0.03, gz), (0.03, 0.02, 0.05)) + 0.35 * leke((0, N["kas"] + 0.025, gz + 0.03), (0.05, 0.02, 0.05)))
    h -= 0.040 * gozenek * (0.25, 0.7, 1.0, 1.15)[("cocuk", "genc", "olgun", "yasli").index(yas)] * (1 - dudak)
    h += 0.018 * gur(tohum + 5, 7, 2)
    h -= 0.07 * dudak * np.clip(gur(tohum + 6, 5, 1) * 0.3 + np.sin(p[..., 0] * 1000 * 3.4 + 2 * gur(tohum + 7, 30, 1)), 0, 1) * (0.6 + t)
    mm = 1000.0
    dalga = gur(tohum + 8, 120, 2)
    if t > 0.1:
        K, GY, GX, AY, CY, UY = N["kas"] * mm, gy * mm, gx * mm, ay * mm, cy * mm, uy * mm
        kat = (t - 0.05) * (0.85 if kadin else 1.0)
        # Alın: kaşın yayını izleyen, kırık kırık çizgiler
        for i, (yy, d) in enumerate(((13, 0.34), (20, 0.42), (27, 0.34), (34, 0.22))):
            hat = (y * mm - K - yy + 4.0 * (x / 0.05) ** 2 + 0.9 * dalga + 0.5 * i * np.sin(p[..., 0] * 90 + i))
            h -= d * kat * np.exp(-(hat / (0.75 + 0.5 * t)) ** 2) * yumusak(0.050, 0.026, x) * np.clip(0.7 + 0.5 * gur(tohum + 20 + i, 50, 1), 0, 1.3) * (z > gz)
        h += cizik(p, ((3.6, K - 4), (4.6, K + 3), (4.2, K + 11)), 0.9, 0.42 * kat)
        # Kaz ayağı
        for a, u, d in ((28, 15, 0.26), (12, 18, 0.34), (-5, 19, 0.36), (-22, 17, 0.30), (-38, 14, 0.2)):
            r = np.radians(a + 3 * (kadin - 0.5))
            b0 = np.array((GX + 17.5, GY - 0.5))
            h += cizik(p, (b0 + 1.5 * np.array((np.cos(r), np.sin(r))), b0 + u * 0.6 * np.array((np.cos(r), np.sin(r))), b0 + u * np.array((np.cos(r * 1.25), np.sin(r * 1.25)))), 0.75, d * kat)
        # Göz altı torbası, burun-dudak çizgisi, ağız kenarı, çene üstü
        h += cizik(p, ((GX - 16, GY - 7), (GX - 7, GY - 13), (GX + 4, GY - 14.5), (GX + 14, GY - 10)), 1.3, 0.50 * kat)
        h += 0.30 * kat * leke((gx - 0.001, gy - 0.0105, gz + 0.01), (0.013, 0.0024, 0.03))
        h += cizik(p, ((GX - 10, GY - 10), (GX, GY - 18), (GX + 10, GY - 23)), 0.9, 0.22 * kat * t)
        h += cizik(p, ((15, UY + 2), (20, UY - 6), (25.5, AY + 9), (29.5, AY - 1), (30.5, AY - 9)), 1.7, (0.95 if kadin else 1.05) * kat)
        h += cizik(p, ((N["agiz_en"] * mm + 1.5, AY - 1), (N["agiz_en"] * mm + 4.5, AY - 9), (N["agiz_en"] * mm + 5.0, AY - 19)), 1.2, 0.60 * kat)
        h += cizik(p, ((0, AY - 15.5), (7, AY - 15), (13, AY - 17.5)), 1.5, 0.35 * kat)
        if t > 0.9:
            for i in range(6):
                h += cizik(p, ((2 + i * 3.6, AY + 5.5), (2.6 + i * 3.9, AY + 11.5)), 0.5, 0.22)
            for i in range(5):
                h += cizik(p, ((36 + i * 6 + 1.5 * (i % 2), GY - 30 + i * 4), (41 + i * 5, AY + 12 - i), (38 + i * 4.5, AY - 4 - 2 * i)), 1.8, 0.16) * np.clip(0.8 + 0.5 * dalga, 0, 1.4)
            # Çapraz ince kırışıklar
            ag = np.minimum(np.abs(np.sin(p[..., 0] * 1500 + y * 900 + dalga * 2.2)), np.abs(np.sin(p[..., 0] * 1100 - y * 1300 + dalga * 2.0)))
            h -= 0.055 * yumusak(0.30, 0.0, ag) * yumusak(0.020, 0.045, x) * (1 - kulak_mi(p, N))
        for i in range(3):
            h -= 0.26 * kat * np.exp(-(((y - cy) * mm + 20 + i * 10 + 2.5 * dalga) / 1.5) ** 2) * np.clip(0.6 + 0.6 * gur(tohum + 40 + i, 60, 1), 0, 1.2)
    h *= 1 - 0.9 * goz_ici
    c *= np.clip(1 + 0.36 * np.minimum(h + 0.03, 0), 0.76, 1)[..., None] * np.array([1.0, 0.985, 0.97]) ** (np.clip(-h, 0, 1)[..., None] * 3)

    # Saç çizgisi, kaş ve kirli sakal
    s = sac_bolgesi(p, N, {"cocuk": 0.0, "genc": 0.002, "olgun": 0.007, "yasli": 0.014}[yas] * (not kadin))
    kenar_s = yumusak(-1.2, 3.5, s + 1.1 * gur(tohum + 30, 7, 2)) * (1 - kulak_mi(p, N))
    yon = np.where(yuz, -np.pi / 2 + 0.25, np.pi / 2) + 0.5 * gur(tohum + 31, 70, 1) * 0.5
    iz = kil_izi(tohum + 32, 0.060, 7.0, yon)
    sac = kenar_s * np.clip(0.66 + 0.50 * iz + 0.10 * yumusak(2, 9, s), 0, 1)
    sac = np.maximum(sac, 0.85 * iz * yumusak(-3.5, 0.5, s) * (1 - kulak_mi(p, N)))
    ke, kk = kas_egrisi(N, kadin)
    kas = yumusak(1.35, 0.35, np.abs(y - ke(x)) / kk(x)) * (x > 0.007) * (x < 0.060) * (z > gz - 0.02)
    surme = yumusak(0.0021 if kadin else 0.0014, 0.0003, k.kapak_uzak(p)) * (0.85 if kadin and yas != "cocuk" else 0.5)
    c *= 1 - surme[..., None] * np.array([0.80, 0.86, 0.88])
    kas_iz = kil_izi(tohum + 33, 0.085, 6.0, np.where(p[..., 0] > 0, -0.35, np.pi + 0.35))
    sac = np.maximum(sac, kas * np.clip(0.62 + 0.45 * kas_iz, 0, 1))
    sa, bi = sakal_bolgesi(p, N)
    kirli = np.maximum(sa, bi * 1.05)
    golge = 0.34 * yumusak(0, 0.9, kirli)
    iz2 = kil_izi(tohum + 34, 0.055, 2.3, np.full((B, B), np.pi / 2), 0.6)
    kirli = np.clip(golge + 0.95 * iz2 * yumusak(0.05, 0.6, kirli), 0, 1) if not kadin and yas != "cocuk" else np.zeros((B, B))

    # Kabartıdan normal: piksel başına mm adanın ölçeğinden
    adim = np.where(yuz, 0.25, 0.40)
    dx, dy = cv2.Sobel(h, cv2.CV_64F, 1, 0, ksize=3) / 8 / adim, cv2.Sobel(h, cv2.CV_64F, 0, 1, ksize=3) / 8 / adim
    ic = cv2.erode(np.uint8(dolu), np.ones((5, 5))) > 0
    # Kitin normal haritası göz, burun ve ağız için; alında ve yanda kendi çizgilerimiz kalır
    eskisi = 0.85 * np.where(yuz, yumusak(58, 40, aci(p, N)) * yumusak(N["kas"] + 0.012, N["kas"] - 0.002, y), 0.6)
    nx, ny = nor[..., 0] * eskisi - dx * 1.15 * ic, nor[..., 1] * eskisi + dy * 1.15 * ic
    u = np.maximum(1, np.hypot(nx, ny) / 0.95)
    nx, ny = nx / u, ny / u
    puruz = 0.60 - 0.13 * leke((0.004, uy + 0.008, N["uc"][1]), (0.016, 0.03, 0.05)) - 0.08 * leke((0, N["kas"] + 0.02, gz + 0.03), (0.035, 0.02, 0.05)) - 0.16 * dudak - 0.25 * goz_ici + 0.06 * t + 0.02 * gur(tohum + 9, 5, 2) + 0.05 * (h < -0.15)
    puruz = puruz * (1 - 0.6 * sac) + 0.72 * 0.6 * sac
    R = np.dstack([np.clip(c, 0, 1), np.clip(sac, 0, 1)])
    Y = np.dstack([nx * 0.5 + 0.5, 0.5 - ny * 0.5, np.clip(puruz, 0.2, 1), np.clip(kirli, 0, 1)])
    # Ada dışını komşu renkle doldur: uzakta dikiş görünmesin
    _, et = cv2.distanceTransformWithLabels(kenar, cv2.DIST_L2, 5, labelType=cv2.DIST_LABEL_PIXEL)
    ys, xs = np.nonzero(kenar == 0)
    sira = np.zeros(et.max() + 1, int)
    sira[et[ys, xs]] = np.arange(len(ys))
    yk = sira[et]
    return R[ys[yk], xs[yk]], Y[ys[yk], xs[yk]]


def goz_dokusu(b=256):
    """Göz akı, iris ve göz bebeği; A irisin yeri (rengi oyunda verilir)."""
    X, Y = np.meshgrid((np.arange(b) + 0.5) / b * 2 - 1, (np.arange(b) + 0.5) / b * 2 - 1)
    r, a = np.hypot(X, Y), np.arctan2(Y, X)
    rg = np.random.RandomState(5)
    tel = sum(rg.uniform(0.3, 1) * np.cos(a * n + rg.uniform(0, 6)) for n in rg.randint(18, 90, 14)) / 6
    R = 0.45
    ak = np.array([0.72, 0.675, 0.63]) * (1 - 0.40 * yumusak(0.45, 0.95, r) - 0.45 * yumusak(0.05, -0.55, Y))[..., None]
    damar = np.zeros((b, b), np.float32)
    for _ in range(26):
        q, ac = np.array([np.cos(s := rg.uniform(0, 6.28)), np.sin(s)]) * 0.98, s + np.pi
        for _ in range(7):
            ac += rg.normal(0, 0.35)
            w = q + 0.065 * np.array([np.cos(ac), np.sin(ac)])
            cv2.line(damar, tuple(int(v) for v in (q * 0.5 + 0.5) * b), tuple(int(v) for v in (w * 0.5 + 0.5) * b), 1.0, 1, cv2.LINE_AA)
            q = w
    ak *= 1 - cv2.GaussianBlur(damar, (0, 0), 0.7)[..., None] * np.array([0.05, 0.22, 0.22]) * yumusak(0.45, 0.8, r)[..., None]
    iris = (0.62 + 0.34 * tel + 0.35 * yumusak(0.30, 0.17, r)) * yumusak(R + 0.01, R - 0.07, r) * (0.75 + 0.55 * yumusak(-0.1, 0.35, Y)) + 0.05
    iris = iris * yumusak(0.155, 0.19, r) + 0.012
    m = yumusak(R + 0.02, R - 0.02, r)[..., None]
    return np.dstack([np.clip(ak * (1 - m) + np.clip(iris, 0, 1)[..., None] * m, 0, 1), m[..., 0]])


# ---------------------------------------------------------------- kıllar
class Kil:
    """Yüzeye ekilen, ucu sivrilen ince şeritler. uv: (kök-uç, kılın tonu)."""

    def __init__(self, v, f, w, tohum):
        self.v, self.f, self.w, self.rg = v, f, w, np.random.RandomState(tohum)
        self.n = normaller(v, f)
        self.p, self.pf, self.pn, self.puv, self.pw = [], [], [], [], []

    def ek(self, sayi, siklik):
        """siklik: nokta başına 0-1. Yüzeyde alan ve sıklığa göre kök yerleri."""
        a, b, c = (self.v[self.f[:, i]] for i in range(3))
        alan = np.linalg.norm(np.cross(b - a, c - a), axis=1) * np.clip(siklik[self.f].mean(1), 0, None)
        t = self.rg.choice(len(self.f), sayi, p=alan / alan.sum())
        u = self.rg.rand(sayi, 2)
        u = np.where((u.sum(1) > 1)[:, None], 1 - u, u)
        o = np.column_stack([1 - u.sum(1), u])
        topla = lambda d: (d[self.f[t]] * o[..., None]).sum(1)
        return topla(self.v), birim(topla(self.n)), topla(self.w), t, o

    def cizgi(self, kok, n, w, yon, boy, en, kavis, parca=2, golge_n=0.75, koyu=False):
        """yon: kılın çıkış yönü; kavis: ucun eklenen sapması (m)."""
        k = len(kok)
        yan = birim(np.cross(yon, n) + self.rg.normal(0, 0.35, (k, 3)))
        # Kirpik saçla ağarmaz: tonu 2 olan kıl hep koyu
        ton = np.full(k, 2.0) if koyu else self.rg.rand(k)
        bas = sum(len(q) for q in self.p)
        sira = parca * 2 + 1
        P, U = np.zeros((k, sira, 3)), np.zeros((k, sira, 2))
        for i in range(parca):
            s = i / parca
            q = kok + yon * (boy * s)[:, None] + kavis * s ** 2
            e = (en * (1 - 0.35 * s) / 2)[:, None] * yan
            P[:, 2 * i], P[:, 2 * i + 1] = q - e, q + e
            U[:, 2 * i:2 * i + 2, 0] = s
        P[:, -1] = kok + yon * boy[:, None] + kavis
        U[:, -1, 0], U[:, :, 1] = 1, ton[:, None]
        F = [(2 * i, 2 * i + 1, 2 * i + 2) for i in range(parca)] + [(2 * i + 1, 2 * i + 3, 2 * i + 2) for i in range(parca - 1)]
        self.p.append(P.reshape(-1, 3))
        self.puv.append(U.reshape(-1, 2))
        self.pf.append((np.array(F)[None] + (np.arange(k) * sira)[:, None, None]).reshape(-1, 3) + bas)
        self.pn.append(np.repeat(birim(n * golge_n + birim(yon) * 0.15 + (0, 0.12, 0)), sira, 0))
        self.pw.append(np.repeat(w, sira, 0))

    def kabuk(self, v, maske, ton=0.15):
        """Sakalın altını dolduran kabuk: maskenin olduğu üçgenler, verilen yere taşınmış."""
        sec = (maske[self.f] > 0.52).all(1)
        f = self.f[sec]
        kul, f2 = np.unique(f, return_inverse=True)
        bas = sum(len(q) for q in self.p)
        self.p.append(v[kul])
        self.pf.append(f2.reshape(-1, 3) + bas)
        self.pn.append(normaller(v, self.f)[kul])
        self.puv.append(np.column_stack([np.full(len(kul), 0.25), np.full(len(kul), ton)]))
        self.pw.append(self.w[kul])

    def parca(self, malzeme="Kil"):
        return yap(np.vstack(self.p), np.vstack(self.pf), np.vstack(self.puv), np.vstack(self.pw), malzeme, np.vstack(self.pn))


class Parca:
    def __init__(self, v, f, uv, w, malzeme, n):
        self.v, self.f, self.uv, self.w, self.malzeme, self.n = v, f, uv, w, malzeme, n


def yap(v, f, uv, w, malzeme, n):
    return Parca(np.asarray(v, float), np.asarray(f), np.asarray(uv, float), np.asarray(w, float), malzeme, birim(np.asarray(n, float)))


def kas_kirpik(k, v, N, kadin, b):
    """Kaş ve kirpik telleri; kirpik hazır kitin kapak çizgisinden."""
    e = Kil(v, k.f, k.w, b.get("asim", 0) + 50)
    rg, q = e.rg, k.v
    x = np.abs(q[:, 0])
    ke, kk = kas_egrisi(N, kadin)
    yas = b["doku"]
    sik = yumusak(1.35, 0.55, np.abs(q[:, 1] - ke(x)) / np.maximum(kk(x), 1e-4)) * (x > 0.006) * (x < 0.062) * (q[:, 2] > N["goz"][2] - 0.02)
    # Ağ kaşa göre kaba: kökler çizgiden seçilir, yüzeye ışınla oturtulur
    sayi = {"cocuk": 70, "genc": 120, "olgun": 130, "yasli": 105}[yas] if not kadin else {"cocuk": 90, "genc": 150, "olgun": 140, "yasli": 90}[yas]
    on = np.nonzero(k.v[:, 2] > N["goz"][2] - 0.03)[0]
    for s in (-1, 1):
        u = 0.009 + 0.050 * rg.rand(sayi) ** 0.9
        yy = ke(u) + kk(u) * rg.uniform(-0.95, 0.95, sayi)
        # Bükülmemiş kafada en yakın yüzey noktası, sonra onun bükülmüş yeri
        agac = k.v[on][:, :2]
        kok, nn, ww = np.zeros((sayi, 3)), np.zeros((sayi, 3)), np.zeros((sayi, k.w.shape[1]))
        for i in range(sayi):
            d = ((agac - (s * u[i], yy[i])) ** 2).sum(1)
            y = on[np.argsort(d)[:4]]
            g = 1 / (np.sort(d)[:4] + 1e-8)
            g /= g.sum()
            # Köşelerin kayması + eldeki yer
            kok[i] = np.array((s * u[i], yy[i], g @ k.v[y][:, 2])) + g @ (v[y] - k.v[y])
            nn[i], ww[i] = g @ e.n[y], g @ k.w[y]
        nn = birim(nn)
        t = (u - 0.009) / 0.05
        yukari = np.interp(t, (0, 0.18, 0.5, 1), (1.3, 0.6, 0.15, -0.35)) + rg.normal(0, 0.16, sayi)
        yon = np.column_stack([np.full(sayi, s * 1.0), yukari, -0.2 - 0.5 * t])
        yon = birim(yon - nn * (yon * nn).sum(1, keepdims=True) + nn * 0.30)
        uzun = rg.uniform(0.0050, 0.0085, sayi) * np.interp(t, (0, 0.2, 0.8, 1), (0.7, 1, 0.95, 0.7)) * (1.25 if yas == "yasli" else 1.0) * (0.8 if kadin else 1.0)
        e.cizgi(kok - nn * 0.0003, nn, ww, yon, uzun, rg.uniform(0.00060, 0.00100, sayi), -nn * 0.0012)
    # Kirpik: kapağın dış kenarı boyunca
    gx, gy, gz = N["goz"]
    ust = k.kapak_ust
    for s in (-1, 1):
        for alt in (False, True):
            hat = k.kapak_alt if alt else ust
            n_ = (48 if kadin else 30) if not alt else 18
            t = (np.arange(n_) + rg.uniform(0.2, 0.8, n_)) / n_
            p = np.column_stack([np.interp(t, np.linspace(0, 1, len(hat)), hat[:, i]) for i in range(3)]) * (s, 1, 1)
            p = bicimle(p, N, b)
            dis = birim(np.column_stack([(p[:, 0] - s * gx) * 1.2, np.full(n_, -0.004 if alt else 0.003), np.full(n_, 0.013)]))
            uz = (0.0034 if alt else (0.0078 if kadin else 0.0056)) * rg.uniform(0.75, 1.15, n_) * np.interp(t, (0, 0.5, 1), (0.6, 0.95, 1.1))
            i = ((v[on] - p.mean(0)) ** 2).sum(1).argmin()
            e.cizgi(p, dis, np.repeat(k.w[on[i]][None], n_, 0), dis, uz, np.full(n_, (0.0010 if kadin else 0.0008) if not alt else 0.0005), np.array((0, -0.0012 if alt else 0.0030, 0)) * np.ones((n_, 1)), golge_n=0.2, koyu=True)
    return e.parca()


SAKALLAR = {
    # (bıyık teli, sakal teli, boy, kabuk): boy m
    "biyik": dict(biyik=950, boy_b=0.0100, kalin=0.75),
    "pala": dict(biyik=1150, boy_b=0.0195, kalin=0.85),
    "kisa": dict(biyik=700, sakal=1500, boy_b=0.0110, boy_s=0.011, kabuk=0.0024, kalin=0.95),
    "uzun": dict(biyik=700, sakal=1500, boy_b=0.0165, boy_s=0.036, kabuk=0.0050, kalin=1.1),
    "gur": dict(biyik=1000, sakal=2600, boy_b=0.0150, boy_s=0.024, kabuk=0.0030, kalin=0.95),
}


def sakal(k, v, N, tur, tohum):
    T = SAKALLAR[tur]
    e = Kil(v, k.f, k.w, tohum)
    rg = e.rg
    sa, bi = sakal_bolgesi(k.v, N)
    ay, az = N["agiz"]
    cy, cz = N["cene"]
    kok, n, w, t, o = e.ek(T["biyik"], bi ** 1.2 + 1e-9)
    s = np.sign(kok[:, 0] + rg.normal(0, 0.0012, len(kok)))
    u = np.clip(np.abs(kok[:, 0]) / 0.028, 0, 1)
    yon = np.column_stack([s * (0.45 + (1.0 if tur == "pala" else 0.85) * u), -0.90 + 0.20 * u, np.zeros(len(kok))])
    yon = birim(yon - n * np.clip((yon * n).sum(1, keepdims=True), None, 0) + n * 0.15 + rg.normal(0, 0.05, (len(kok), 3)))
    boy = T["boy_b"] * rg.uniform(0.55, 1.05, len(kok)) * (0.55 + 0.45 * u)
    kavis = np.column_stack([s * boy * 0.08, -boy * 0.22, -boy * 0.20])
    if tur == "pala":
        kavis[:, 1] = boy * (-0.25 + 0.55 * u)
    e.cizgi(kok, n, w, yon, boy, rg.uniform(0.0008, 0.0014, len(kok)) * T["kalin"], kavis, 3 if tur in ("pala", "uzun", "gur") else 2)
    if "sakal" in T:
        m = cv2_yumusat(k, sa)
        # Çenede uzun, yanakta kısa
        uz = lambda q: 0.35 + 0.65 * np.exp(-(((np.abs(q[:, 0])) / 0.034) ** 2)) * yumusak(ay + 0.004, cy + 0.004, q[:, 1])
        dolgu = np.maximum(m, 0.7 * cv2_yumusat(k, bi))
        asagi = T["boy_s"] * {"uzun": 0.55, "gur": 0.40}.get(tur, 0.15) * m * uz(k.v) * yumusak(ay, cy + 0.002, k.v[:, 1])
        ic = v + e.n * (T["kabuk"] * yumusak(0.55, 0.98, dolgu) - 0.0006 * yumusak(0.68, 0.54, dolgu))[:, None] - np.column_stack([v[:, 0] * asagi * 9, asagi, -0.15 * asagi])
        e.kabuk(ic, dolgu)
        kok, n, w, t, o = e.ek(T["sakal"], np.clip(sa, 0, 1) * (1 + 1.4 * yumusak(0.75, 0.45, dolgu)) + 1e-9)
        kok = (ic[k.f[t]] * o[..., None]).sum(1) * 0.6 + kok * 0.4
        q = (k.v[k.f[t]] * o[..., None]).sum(1)
        yon = np.column_stack([-kok[:, 0] * 4.0, np.full(len(kok), -1.0), np.full(len(kok), 0.10)])
        yon = birim(yon - n * np.clip((yon * n).sum(1, keepdims=True), None, 0) + n * {"kisa": 0.55, "gur": 0.30}.get(tur, 0.38) + rg.normal(0, 0.14, (len(kok), 3)))
        boy = T["boy_s"] * uz(q) * rg.uniform(0.6, 1.12, len(kok))
        kavis = np.column_stack([-kok[:, 0] * boy * 4, -boy * 0.30, -boy * 0.10])
        e.cizgi(kok, n, w, yon, boy, rg.uniform(0.0009, 0.0017, len(kok)) * T["kalin"], kavis, 3 if tur in ("uzun", "gur") else 2)
    return e.parca()


def cv2_yumusat(k, m, tur=3):
    """Maskeyi ağ üstünde komşulara yayar."""
    m = m.copy()
    for _ in range(tur):
        t, s = np.zeros_like(m), np.zeros_like(m)
        for i, j in ((0, 1), (1, 2), (2, 0)):
            np.add.at(t, k.f[:, i], m[k.f[:, j]])
            np.add.at(s, k.f[:, i], 1)
        m = 0.5 * m + 0.5 * t / np.maximum(s, 1)
    return m


def kapak_hatti(k, m, N, cins):
    """Göz açıklığının üst ve alt kenarı, içten dışa: göz küresinin derinin önünde kaldığı yerin sınırı."""
    gx, gy, gz = N["goz"]
    adim, n = 0.0002, 200
    x0, y0 = gx - 0.020, gy - 0.020

    def derinlik(v, f):
        d = np.full((n, n), -1.0)
        for a in v[f]:
            q = (a[:, :2] - (x0, y0)) / adim
            lo, hi = np.maximum(np.floor(q.min(0)).astype(int), 0), np.minimum(np.ceil(q.max(0)).astype(int) + 1, n)
            if (lo >= hi).any():
                continue
            X, Y = np.meshgrid(np.arange(lo[0], hi[0]), np.arange(lo[1], hi[1]))
            D = (q[1, 0] - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[2, 0] - q[0, 0]) * (q[1, 1] - q[0, 1])
            if abs(D) < 1e-9:
                continue
            s = ((X - q[0, 0]) * (q[2, 1] - q[0, 1]) - (q[2, 0] - q[0, 0]) * (Y - q[0, 1])) / D
            r = ((q[1, 0] - q[0, 0]) * (Y - q[0, 1]) - (X - q[0, 0]) * (q[1, 1] - q[0, 1])) / D
            z = np.where((s >= 0) & (r >= 0) & (s + r <= 1), a[0, 2] + s * (a[1, 2] - a[0, 2]) + r * (a[2, 2] - a[0, 2]), -1.0)
            d[lo[1]:hi[1], lo[0]:hi[0]] = np.maximum(d[lo[1]:hi[1], lo[0]:hi[0]], z)
        return d

    gv, gf, _, _ = m.mesh("Face.001" if cins == "erkek" else "Eyes")
    deri, kure = derinlik(k.v, k.f), derinlik(gv, gf)
    acik = np.uint8((kure > deri) & (kure > 0))
    _, et, ist, _ = cv2.connectedComponentsWithStats(acik)
    acik = et == 1 + np.argmax(ist[1:, 4])
    sut = np.nonzero(acik.any(0))[0]
    sec = np.unique(np.linspace(sut[0], sut[-1], 15).astype(int))
    hat = lambda uc: np.array([(x0 + i * adim, y0 + uc(np.nonzero(acik[:, i])[0]) * adim, max(deri[min(uc(np.nonzero(acik[:, i])[0]) + (1 if uc is max else -1), n - 1), i], kure[uc(np.nonzero(acik[:, i])[0]), i])) for i in sec])
    return hat(max), hat(min)


def goz(m, N, b, cins):
    ad = "Face.001" if cins == "erkek" else "Eyes"
    v, f, w, _ = m.mesh(ad)
    gx, gy, gz = N["goz"]
    uv, c = np.zeros((len(v), 2)), np.zeros_like(v)
    for s in (-1, 1):
        y = np.sign(v[:, 0]) == s
        o = (v[y].min(0) + v[y].max(0)) / 2
        r = (v[y][:, 1].max() - v[y][:, 1].min()) / 2
        uv[y] = np.column_stack([(v[y][:, 0] - o[0]) / (2 * r) * s + 0.5, 0.5 - (v[y][:, 1] - o[1]) / (2 * r)])
        kay = bicimle(np.array([[s * gx, gy, gz]]), N, {**b, "goz": 0.0, "cocuk": 0.0})[0] - (s * gx, gy, gz)
        k = 1 + b.get("goz", 0.0) * 0.5 + 0.13 * b.get("cocuk", 0.0)
        c[y] = o + (v[y] - o) * k + kay
    _, ix = np.unique(np.round(v, 5), axis=0, return_inverse=True)
    ix = ix.ravel()
    V = np.zeros((ix.max() + 1, 3))
    V[ix] = c
    return yap(c, f, uv, w, "Goz", normaller(V, ix[f])[ix])


# Yüz başına hangi sakallar: Veri/yuzler.json'daki adlarla aynı
SAKALI = {"yuz_e_genc1": ("biyik",), "yuz_e_genc2": ("biyik", "kisa"), "yuz_e_olgun1": ("biyik", "kisa"), "yuz_e_olgun2": ("pala", "kisa"), "yuz_e_olgun3": ("pala", "biyik"),
          "yuz_e_yasli1": ("uzun", "pala"), "yuz_e_yasli2": ("biyik", "uzun"), "yuz_e_kawa": ("gur",)}


def kur(cins):
    m, N = Giysiler(f"halk_{cins}.glb"), NOKTA[cins]
    k = Kafa(m, N)
    k.kapak_ust, k.kapak_alt = kapak_hatti(k, m, N, cins)
    klasor = os.path.join(KOK, "yuz")
    os.makedirs(klasor, exist_ok=True)
    for yas in ("cocuk", "genc", "olgun", "yasli"):
        for ad, d in zip(("Ten", "Yuzey"), ten(k, m, cins, yas)):
            cv2.imwrite(os.path.join(klasor, f"T_{ad}_{cins}_{yas}.png"), np.uint8(np.clip(d[:, :, [2, 1, 0, 3]] * 255 + 0.5, 0, 255)), [cv2.IMWRITE_PNG_COMPRESSION, 9])
    for ad, b in YUZLER[cins].items():
        v = bicimle(k.v, N, b)
        n = normaller(v, k.f)
        m.basla(ad)
        m.parcalar.append(yap(v[k.nokta], k.of, k.uv, k.w[k.nokta], f"Ten_{cins}_{b['doku']}", n[k.nokta]))
        m.parcalar.append(goz(m, N, b, cins))
        m.parcalar.append(kas_kirpik(k, v, N, cins == "kadin", b))
        for tur in SAKALI.get(ad, ()):
            m.basla(f"sakal_{ad[6:]}_{tur}")
            m.parcalar.append(sakal(k, v, N, tur, b["asim"] * 7 + len(tur)))
    m.yaz_giysiler(os.path.join(KOK, f"yuz_{cins}.glb"))


if __name__ == "__main__":
    for c in ("erkek", "kadin"):
        kur(c)
    cv2.imwrite(os.path.join(KOK, "yuz", "T_Goz.png"), np.uint8(goz_dokusu()[:, :, [2, 1, 0, 3]] * 255 + 0.5), [cv2.IMWRITE_PNG_COMPRESSION, 9])
