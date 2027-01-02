"""Kuşların dokuları: her tüy tek tek çizilir, alttan üste kiremit gibi dizilir.

python Araclar/kuslar/doku.py <çıktı klasörü>      (numpy ve opencv-python gerekir)
"""

import math
import os
import sys

import cv2
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import olcu

rng = np.random.default_rng(45)
TH, TW = 384, 96


def yumusak(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def renk(*c):
    return np.array(c, np.float32) / 255


def tuy_kalibi(uc, tohum):
    """Tek tüyün saydamlığı, gölgesi ve yüksekliği. Kök altta. uc: ucun sivriliği (küçük: küt)."""
    r = np.random.default_rng(tohum)
    v = np.linspace(0, 1, TH)[:, None] * np.ones((1, TW))
    u = np.linspace(-1, 1, TW)[None] * np.ones((TH, 1))
    en = 0.93 * np.sqrt(np.clip(1 - np.clip((v - (1 - uc)) / uc, 0, 1) ** 2.2, 0, 1)) * (0.35 + 0.65 * yumusak(0, 0.22, v))
    kenar = np.abs(u) / np.maximum(en, 1e-3)
    tel = 0.5 + 0.5 * np.sin((v * TH - np.abs(u) * TW * 0.55) * 0.55)
    ince = cv2.resize(r.random((TH // 3, 10)).astype(np.float32), (TW, TH), interpolation=cv2.INTER_CUBIC)
    alfa = np.clip((1 - kenar) * en * TW * 0.5, 0, 1)
    golge = (0.90 + 0.07 * tel + 0.09 * ince) * (1 - 0.20 * np.clip(kenar, 0, 1) ** 5)
    sap = np.clip(1.6 - np.abs(u) * TW * 0.5, 0, 1) * (v < 0.95)
    golge = golge * (1 - 0.18 * sap)
    yuk = 0.6 - 0.35 * np.clip(kenar, 0, 1) ** 2 + 0.25 * sap + 0.06 * tel
    return alfa.astype(np.float32), golge.astype(np.float32), yuk.astype(np.float32), v.astype(np.float32), u.astype(np.float32)


KUT = [tuy_kalibi(0.16, 10 + i) for i in range(3)]
SIVRI = [tuy_kalibi(0.5, 20 + i) for i in range(3)]


class Tuval:
    """Dokunun bir bölmesi; içine metre ölçüsüyle tüy çizilir. x sağa, y aşağıya büyür."""

    def __init__(self, boy, bolme, x0, x1, y0, y1, zemin, dolu):
        self.w = int(round((bolme[2] - bolme[0]) * boy))
        self.h = int(round((bolme[3] - bolme[1]) * boy))
        self.x0, self.y0 = x0, y0
        self.sx, self.sy = self.w / (x1 - x0), self.h / (y1 - y0)
        self.renk = np.ones((self.h, self.w, 3), np.float32) * zemin
        self.alfa = np.full((self.h, self.w), 1.0 if dolu else 0.0, np.float32)
        self.yuk = np.full((self.h, self.w), 0.4, np.float32)

    def tuy(self, x, y, yon, boy, en, boya, sivri=False, golge=0.35):
        """(x, y): kök; yon: ucun gittiği yön (radyan, 0 = +x, 90° = +y). boya(v, u): renk."""
        alfa, isik, yuk, v, u = (SIVRI if sivri else KUT)[rng.integers(3)]
        ileri = np.array([math.cos(yon) * self.sx, math.sin(yon) * self.sy]) * boy / (TH - 1)
        yan = np.array([-math.sin(yon) * self.sx, math.cos(yon) * self.sy]) * en / (TW - 1)
        kok = np.array([(x - self.x0) * self.sx, (y - self.y0) * self.sy]) - yan * (TW - 1) / 2
        M = np.array([[yan[0], ileri[0], kok[0]], [yan[1], ileri[1], kok[1]]], np.float32)
        # Yalnız tüyün kapladığı pencere işlenir
        kose = M @ np.array([[0, TW, 0, TW], [0, 0, TH, TH], [1, 1, 1, 1]], np.float32)
        a0, b0 = np.floor(kose.min(1)).astype(int) - 3
        a1, b1 = np.ceil(kose.max(1)).astype(int) + 4
        a0, b0, a1, b1 = max(a0, 0), max(b0, 0), min(a1, self.w), min(b1, self.h)
        if a1 <= a0 or b1 <= b0:
            return
        M[:, 2] -= (a0, b0)
        kucuk = max(1.0, 1 / max(1e-6, np.linalg.norm(ileri)) * 0.5)
        r = np.clip(boya(v, u), 0, 1) * isik[..., None]
        R = np.dstack([r * alfa[..., None], alfa, yuk * alfa]).astype(np.float32)
        if kucuk > 1.2:
            R = cv2.GaussianBlur(
                R.reshape(TH, TW, 5)[..., :4], (0, 0), sigmaX=max(0.3, 0.35 / max(1e-6, np.linalg.norm(yan))), sigmaY=kucuk * 0.7
            )
            R = np.dstack([R, yuk * R[..., 3]])
        P = np.dstack(
            [
                cv2.warpAffine(R[..., :4], M, (a1 - a0, b1 - b0), flags=cv2.INTER_LINEAR),
                cv2.warpAffine(R[..., 4], M, (a1 - a0, b1 - b0), flags=cv2.INTER_LINEAR),
            ]
        )
        A = P[..., 3]
        dilim = np.s_[b0:b1, a0:a1]
        # Üstteki tüy alttakine hafif gölge düşürür
        if golge:
            G = cv2.GaussianBlur(A, (0, 0), max(1.0, en * self.sy * 0.10)) * golge
            self.renk[dilim] *= (1 - G * (1 - A))[..., None]
        self.renk[dilim] = self.renk[dilim] * (1 - A[..., None]) + P[..., :3]
        self.yuk[dilim] = self.yuk[dilim] * (1 - A) + P[..., 4]
        self.alfa[dilim] = np.maximum(self.alfa[dilim], A)


def duz(c):
    return lambda v, u: np.ones(v.shape + (3,), np.float32) * c


def kar(a, b, t):
    return a * (1 - t[..., None]) + b * t[..., None]


def uclu(kok, uc, nereden, nereye=1.0):
    """Kökten uca renk değiştiren tüy."""
    return lambda v, u: kar(np.ones(v.shape + (3,), np.float32) * kok, uc, yumusak(nereden, nereye, v))


def bantli(zemin, bant, a, b, uc=None):
    """Ortasında enine bant olan tüy (güvercinin kanat çubuğu, kuyruk ucu)."""

    def f(v, u):
        r = kar(
            np.ones(v.shape + (3,), np.float32) * zemin,
            bant,
            yumusak(a - 0.03, a + 0.02, v) * (1 - yumusak(b - 0.02, b + 0.03, v)),
        )
        return r if uc is None else kar(r, uc, yumusak(b, b + 0.05, v))

    return f


def govde_ciz(tur, ad, G, govde, boya, sik):
    """Gövdenin yarısı: x kuyruktan gagaya (0-1), y sırttan (0) karna (1). Tüyler geriye yatar."""
    uz = [0.0]
    for a, b in zip(govde, govde[1:]):
        uz.append(uz[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    top = uz[-1]
    cevre = [(u / top, math.pi * math.sqrt((k[2] ** 2 + k[3] ** 2) / 2)) for u, k in zip(uz, govde)]
    T = Tuval(G, olcu.GOVDE, 0, 1, 0, 1, boya(0.5, 0.5), True)
    # Zemin
    yy, xx = np.mgrid[0 : T.h, 0 : T.w]
    kucuk = np.array([[boya(x, y) for x in np.linspace(0, 1, 128)] for y in np.linspace(0, 1, 32)], np.float32)
    T.renk = cv2.resize(kucuk, (T.w, T.h), interpolation=cv2.INTER_LINEAR) * 0.85
    sx, sy = T.sx, T.sy
    x = 0.0
    while x < 0.985:
        c = olcu.ara(cevre, x)
        bas = yumusak(0.70, 0.86, x)
        boy = sik * (1 - 0.72 * float(bas))
        en = boy * 0.62
        n = max(6, int(c / (en * 0.62)))
        for i in range(n + 1):
            y = (i + rng.random() * 0.5) / n
            X = min(1.0, x + rng.uniform(-0.2, 0.2) * boy / top)
            r = np.asarray(boya(min(1, max(0, X - 0.4 * boy / top)), min(1, y)), np.float32) * rng.uniform(0.93, 1.06)
            # Bölme kare değil: çizimi metreyle yapabilmek için ölçek yerel çevreye göre kurulur
            T.sx, T.sy = sx / top, sy / c
            T.tuy(
                X * top, y * c, math.pi + rng.uniform(-0.12, 0.12), boy, en, uclu(r * 0.93, r * 1.05, 0.3), sivri=True, golge=0.16
            )
            T.sx, T.sy = sx, sy
        x += boy * 0.42 / top
    return T


def kanat_ciz(tur, G, kanat, boya, alt):
    on, arka = olcu.kanat_siniri(kanat)
    T = Tuval(
        G,
        olcu.KANAT_ALT if alt else olcu.KANAT_UST,
        0,
        kanat["acik"] * 1.02,
        on,
        arka,
        boya("kol", 0.5, alt)(np.zeros((1, 1)), np.zeros((1, 1)))[0, 0],
        False,
    )
    tuyler = olcu.telekler(kanat)
    el = [t for t in tuyler if t[0] == "el"]
    kol = [t for t in tuyler if t[0] == "kol"]
    ortu = [t for t in tuyler if t[0].startswith("ortu")]
    # Üstten bakınca iç tüy dıştakini örter
    sirali = (el[::-1] + kol[::-1] if not alt else kol + el) + (ortu if not alt else [t for t in ortu if t[0] != "ortu0"])
    for sira, s, geri, aci, boy, en in sirali:
        # Dokuda x açıklık, y geri; açı 0 dümdüz geriye
        T.tuy(
            s,
            geri,
            math.pi / 2 - aci,
            boy,
            en,
            boya(sira, s / kanat["acik"], alt),
            sivri=sira == "el" or kanat["acik"] < 0.25,
            golge=0.30,
        )
    return T


def kapali_ciz(tur, G, boya, uzun, en, uclar):
    """Kapalı kanat, yandan: x omuzdan (0) uca, y üst kenardan (0) alta."""
    T = Tuval(G, olcu.KAPALI, 0, uzun, 0, en, boya("ortu1", 0.3, False)(np.zeros((1, 1)), np.zeros((1, 1)))[0, 0], False)
    # Uçta katlanmış el telekleri, üstüne kol telekleri, sonra örtüler
    for i in range(uclar)[::-1]:
        T.tuy(
            uzun * (0.50 - 0.016 * i),
            en * (0.46 + 0.030 * i),
            math.radians(-7 + 1.0 * i),
            uzun * (0.49 - 0.022 * i),
            en * 0.17,
            boya("el", 0.9, False),
            sivri=True,
        )
    for i in range(9)[::-1]:
        T.tuy(
            uzun * (0.30 - 0.004 * i),
            en * (0.20 + 0.074 * i),
            math.radians(-3 + 1.0 * i),
            uzun * (0.44 - 0.013 * i),
            en * 0.20,
            boya("kol", 0.3, False),
        )
    for k, (x, boy, n) in enumerate([(0.31, 0.27, 9), (0.20, 0.22, 10), (0.11, 0.18, 11), (0.03, 0.15, 11), (-0.02, 0.10, 11)]):
        for i in range(n):
            y = 0.12 + 0.76 * (i + 0.5 * (k % 2)) / n
            yuv = 1 - 0.20 * abs(y - 0.5) * 2
            T.tuy(
                uzun * (x + 0.05 * (1 - (2 * y - 1) ** 2)),
                en * y,
                rng.uniform(-0.06, 0.06),
                uzun * boy * yuv,
                en * 0.17,
                boya(f"ortu{min(k, 3)}", 0.3, False),
            )
    return T


def kuyruk_ciz(G, K, boya, alt):
    n, boy, en, yay = K["tuy"], K["boy"], K["en"], math.radians(K["yay"])
    gen = math.sin(yay) * boy + en
    T = Tuval(
        G,
        olcu.KUYRUK_ALT if alt else olcu.KUYRUK_UST,
        -gen,
        gen,
        0,
        boy * 1.03 * (1 + K.get("catal", 0) * 0.4),
        boya(alt)(np.zeros((1, 1)), np.zeros((1, 1)))[0, 0],
        False,
    )
    sira = sorted(range(n), key=lambda i: -abs(i - (n - 1) / 2) if not alt else abs(i - (n - 1) / 2))
    for i in sira:
        f = (i - (n - 1) / 2) / ((n - 1) / 2)
        b = boy * (1 + K.get("catal", 0) * (abs(f) - 0.6) if "catal" in K else 1 - 0.07 * abs(f))
        T.tuy(f * en * 0.35, 0, math.pi / 2 - f * yay, b, en, boya(alt), sivri="catal" in K)
    return T


def gaga_ciz(G, c, uc):
    T = Tuval(G, olcu.GAGA, 0, 1, 0, 1, c, True)
    x = np.linspace(0, 1, T.w)[None, :, None]
    T.renk = np.repeat(c * (1 - yumusak(0.6, 1, x)) + uc * yumusak(0.6, 1, x), T.h, 0).astype(np.float32) * (
        0.92 + 0.12 * rng.random((T.h, 1, 1)).astype(np.float32)
    )
    return T


def pul_ciz(G, bolme, c):
    T = Tuval(G, bolme, 0, 1, 0, 1, c, True)
    y, x = np.mgrid[0 : T.h, 0 : T.w]
    p = np.abs(np.sin(x * 0.42)) ** 0.5
    T.renk = T.renk * (0.72 + 0.34 * p)[..., None].astype(np.float32)
    return T


def goz_ciz(G, iris, cevre):
    T = Tuval(G, olcu.GOZ, -1, 1, -1, 1, cevre, True)
    y, x = np.mgrid[-1 : 1 : T.h * 1j, -1 : 1 : T.w * 1j]
    d = np.sqrt(x * x + y * y)
    r = kar(np.ones(d.shape + (3,), np.float32) * cevre, iris, 1 - yumusak(0.74, 0.80, d))
    T.renk = kar(r, renk(6, 6, 8), 1 - yumusak(0.40, 0.46, d)).astype(np.float32)
    return T


# --- Türlerin renkleri. boya(x, y): x kuyruktan gagaya, y sırttan karna


def katman(x, *d):
    return olcu.ara([(a, tuple(c)) for a, c in d], x)


def guvercin():
    gri, koyu, acik, yesil, mor = (
        renk(118, 125, 138),
        renk(74, 79, 91),
        renk(150, 156, 166),
        renk(70, 104, 96),
        renk(106, 86, 108),
    )
    siyah, ak = renk(36, 37, 43), renk(214, 216, 219)

    def govde(x, y):
        c = np.array(
            katman(
                x,
                (0, gri * 0.8),
                (0.10, gri),
                (0.20, ak if y < 0.45 else gri),
                (0.30, ak if y < 0.45 else gri),
                (0.38, acik),
                (0.55, gri),
                (0.62, gri * 0.92),
                (0.68, mor),
                (0.76, yesil * 0.6 + mor * 0.4),
                (0.82, yesil),
                (0.87, koyu),
                (1.0, koyu * 1.05),
            )
        )
        return c * (1.0 + 0.04 * math.sin(y * 9))

    def kanat(sira, s, alt):
        if alt:
            return uclu(renk(200, 204, 209), renk(120, 124, 132), 0.62) if sira in ("el", "kol") else duz(renk(208, 212, 216))
        if sira == "el":
            return uclu(acik * 0.86, koyu * 0.85, 0.35, 0.8)
        if sira == "kol":
            return bantli(acik * 0.95, siyah, 0.70, 0.90, gri * 0.9) if s < 0.42 else uclu(acik * 0.9, koyu, 0.5)
        if sira == "ortu0":
            return bantli(acik, siyah, 0.52, 0.90, acik * 0.9) if s < 0.36 else duz(acik * 0.93)
        return duz(acik * (1.0 if sira != "ortu3" else 0.95))

    def kuyruk(alt):
        return bantli(gri * (0.86 if not alt else 1.0), siyah, 0.76, 0.95, gri * 0.7)

    return dict(
        govde=govde,
        kanat=kanat,
        kuyruk=kuyruk,
        gaga=(renk(62, 58, 62), renk(38, 36, 40)),
        bacak=renk(178, 72, 70),
        ayak=renk(172, 66, 64),
        goz=(renk(226, 118, 34), renk(150, 150, 156)),
        sik=0.021,
    )


def leylek():
    ak, siyah = renk(232, 229, 220), renk(30, 29, 33)

    def govde(x, y):
        c = ak * (0.93 + 0.07 * min(1, abs(x - 0.35) * 3)) * (1 - 0.10 * y)
        # Göz çevresi çıplak ve koyu
        return c

    def kanat(sira, s, alt):
        if sira in ("el", "kol"):
            return uclu(siyah * 1.1, siyah, 0.3)
        if sira == "ortu0" and not alt:
            return duz(siyah * 1.25) if s > 0.42 else uclu(ak * 0.96, ak, 0.2)
        return duz(ak * (0.98 if not alt else 0.92))

    return dict(
        govde=govde,
        kanat=kanat,
        kuyruk=lambda alt: duz(ak * (0.98 if not alt else 0.9)),
        gaga=(renk(196, 48, 28), renk(178, 40, 24)),
        bacak=renk(196, 58, 36),
        ayak=renk(186, 52, 34),
        goz=(renk(40, 30, 28), renk(38, 32, 34)),
        sik=0.055,
    )


def akbalikcil():
    ak = renk(240, 240, 236)

    def govde(x, y):
        return ak * (1 - 0.07 * y) if x < 0.965 else renk(120, 128, 122)

    return dict(
        govde=govde,
        kanat=lambda sira, s, alt: uclu(ak * 0.97, ak * (0.99 if not alt else 0.93), 0.2),
        kuyruk=lambda alt: duz(ak * 0.97),
        gaga=(renk(38, 38, 42), renk(24, 24, 28)),
        bacak=renk(32, 32, 32),
        ayak=renk(202, 172, 44),
        goz=(renk(228, 206, 90), renk(130, 136, 126)),
        sik=0.030,
    )


def camurcun_erkek():
    gri, kestane, yesil, krem = renk(152, 151, 149), renk(112, 62, 38), renk(38, 88, 68), renk(222, 206, 168)
    siyah = renk(30, 28, 28)

    def govde(x, y):
        if x > 0.80:
            # Kestane baş; gözden enseye krem kenarlı yeşil leke
            t = (x - 0.80) / 0.20
            orta = 0.36 - 0.06 * t
            d = abs(y - orta) / (0.17 - 0.06 * t)
            if t < 0.62 and d < 1:
                return yesil if d < 0.78 else krem
            return kestane * (1 - 0.15 * t)
        if x > 0.58:
            return krem * 0.94 if y > 0.35 else gri * 0.85
        if x < 0.17:
            return krem * renk(250, 214, 140) * 1.05 if 0.42 < y < 0.88 and x > 0.05 else siyah
        return gri * (0.86 if y < 0.35 else 1.0) if y < 0.8 else renk(226, 222, 212)

    def kanat(sira, s, alt):
        if sira == "kol":
            return bantli(renk(96, 92, 88), renk(24, 92, 64), 0.55, 0.88, renk(214, 200, 170))
        return uclu(renk(112, 106, 100), renk(84, 78, 74), 0.4)

    return dict(
        govde=govde,
        kanat=kanat,
        kuyruk=lambda alt: uclu(renk(96, 88, 80), renk(150, 138, 122), 0.7),
        gaga=(renk(48, 48, 52), renk(34, 34, 38)),
        bacak=renk(90, 92, 88),
        ayak=renk(90, 92, 88),
        goz=(renk(48, 30, 22), kestane * 0.8),
        sik=0.022,
    )


def camurcun_disi():
    koyu, acik = renk(84, 66, 48), renk(176, 150, 116)

    def govde(x, y):
        if x > 0.72:
            return acik * 0.80 if y > 0.45 else koyu * 0.95
        return acik * (0.72 + 0.35 * y)

    def kanat(sira, s, alt):
        if sira == "kol":
            return bantli(renk(104, 88, 70), renk(24, 92, 64), 0.55, 0.88, renk(214, 200, 170))
        return lambda v, u: kar(
            np.ones(v.shape + (3,), np.float32) * koyu, acik, yumusak(0.6, 0.95, np.clip(np.abs(u) * 0.8 + v * 0.35, 0, 1))
        )

    return dict(
        govde=govde,
        kanat=kanat,
        kuyruk=lambda alt: uclu(koyu, acik, 0.7),
        gaga=(renk(84, 80, 70), renk(56, 54, 50)),
        bacak=renk(110, 108, 96),
        ayak=renk(110, 108, 96),
        goz=(renk(44, 28, 20), koyu * 0.8),
        sik=0.024,
        benek=True,
    )


def ebabil():
    is_, bogaz = renk(52, 46, 42), renk(168, 158, 146)

    def govde(x, y):
        return bogaz if x > 0.80 and y > 0.72 else is_ * (1.0 + 0.10 * y)

    return dict(
        govde=govde,
        kanat=lambda sira, s, alt: duz(
            is_ * ((0.86 if sira == "el" else 1.0) if not alt else (1.25 if sira in ("el", "kol") else 0.95))
        ),
        kuyruk=lambda alt: duz(is_ * (0.92 if not alt else 1.15)),
        gaga=(renk(26, 24, 24), renk(18, 17, 17)),
        bacak=is_,
        ayak=is_,
        goz=(renk(24, 18, 16), renk(20, 17, 16)),
        sik=0.0095,
    )


DOKULAR = [
    ("guvercin", "guvercin", guvercin),
    ("leylek", "leylek", leylek),
    ("akbalikcil", "akbalikcil", akbalikcil),
    ("camurcun", "camurcun", camurcun_erkek),
    ("camurcun", "camurcun_disi", camurcun_disi),
    ("ebabil", "ebabil", ebabil),
]


def yap(tur, ad, renkler, cikti):
    K = olcu.KUSLAR[tur]
    G = K["doku"]
    R = renkler()
    poz = K.get("duran") or K["ucan"]
    boya = R["govde"]
    if R.get("benek"):
        # Dişinin kahverengi benekleri
        n = cv2.resize(np.random.default_rng(3).random((10, 46)).astype(np.float32), (256, 64), interpolation=cv2.INTER_CUBIC)
        asil = boya
        boya = lambda x, y: np.asarray(asil(x, y)) * (0.62 + 0.62 * float(n[int(min(y, 0.999) * 64), int(min(x, 0.999) * 256)]))
    parcalar = [
        (olcu.GOVDE, govde_ciz(tur, ad, G, poz["govde"], boya, R["sik"])),
        (olcu.KUYRUK_UST, kuyruk_ciz(G, K["kuyruk"], R["kuyruk"], False)),
        (olcu.KUYRUK_ALT, kuyruk_ciz(G, K["kuyruk"], R["kuyruk"], True)),
        (olcu.GAGA, gaga_ciz(G, *R["gaga"])),
        (olcu.BACAK, pul_ciz(G, olcu.BACAK, R["bacak"])),
        (olcu.AYAK, pul_ciz(G, olcu.AYAK, R["ayak"])),
        (olcu.GOZ, goz_ciz(G, *R["goz"])),
    ]
    if "ucan" in K:
        parcalar += [
            (olcu.KANAT_UST, kanat_ciz(tur, G, K["kanat"], R["kanat"], False)),
            (olcu.KANAT_ALT, kanat_ciz(tur, G, K["kanat"], R["kanat"], True)),
        ]
    if "duran" in K:
        o, u = poz["omuz"], poz["uc"]
        parcalar.append((olcu.KAPALI, kapali_ciz(tur, G, R["kanat"], math.hypot(o[0] - u[0], o[1] - u[1]), poz["kapaliEn"], 8)))
    A = np.zeros((G, G, 4), np.float32)
    H = np.full((G, G), 0.4, np.float32)
    A[..., :3] = np.asarray(boya(0.4, 0.5))
    for (u0, v0, u1, v1), T in parcalar:
        x, y = int(round(u0 * G)), int(round((1 - v1) * G))
        r = T.renk
        if T.alfa.min() < 0.5:
            # Saydam yerlere komşu renk sızar; uzaktan bakınca kenar koyulaşmasın
            m = T.alfa[..., None]
            bulanik = cv2.GaussianBlur(r * m, (0, 0), 10) / np.maximum(cv2.GaussianBlur(T.alfa, (0, 0), 10), 1e-3)[..., None]
            r = r * m + np.where(cv2.GaussianBlur(T.alfa, (0, 0), 10)[..., None] > 1e-3, bulanik, r) * (1 - m)
        h, w = min(T.h, G - y), min(T.w, G - x)
        A[y : y + h, x : x + w, :3], A[y : y + h, x : x + w, 3], H[y : y + h, x : x + w] = (
            r[:h, :w],
            T.alfa[:h, :w],
            T.yuk[:h, :w],
        )
    A = np.clip(A, 0, 1)
    cv2.imwrite(os.path.join(cikti, f"T_{ad}.png"), (A[..., [2, 1, 0, 3]] * 255 + 0.5).astype(np.uint8))
    g = cv2.GaussianBlur(H, (0, 0), 0.7)
    n = np.dstack([-cv2.Sobel(g, cv2.CV_32F, 1, 0) * 1.1, cv2.Sobel(g, cv2.CV_32F, 0, 1) * 1.1, np.ones_like(g)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    # Unreal'ın beklediği yön: yeşil aşağı
    n[..., 1] *= -1
    cv2.imwrite(os.path.join(cikti, f"T_{ad}_N.png"), ((n[..., ::-1] * 0.5 + 0.5) * 255 + 0.5).astype(np.uint8))


def dal_ciz(cikti):
    """Yuvanın kuru dalları: boyuna lifli kabuk; en alt şerit çukurun koyu dibi."""
    G = 256
    lif = cv2.resize(rng.random((G // 2, 12)).astype(np.float32), (G, G), interpolation=cv2.INTER_CUBIC)
    ince = cv2.resize(rng.random((G, G // 4)).astype(np.float32), (G, G), interpolation=cv2.INTER_LINEAR)
    ton = cv2.resize(rng.random((9, 1)).astype(np.float32), (G, G), interpolation=cv2.INTER_LINEAR)
    r = (
        kar(np.ones((G, G, 3), np.float32) * renk(96, 82, 66), renk(158, 143, 122), np.clip(ton, 0, 1))
        * (0.62 + 0.45 * lif + 0.18 * ince)[..., None]
    )
    r[int(G * 0.92) :] = renk(52, 43, 32) * (0.7 + 0.5 * ince[int(G * 0.92) :, :, None])
    cv2.imwrite(os.path.join(cikti, "T_dal.png"), (np.clip(r[..., ::-1], 0, 1) * 255 + 0.5).astype(np.uint8))


if __name__ == "__main__":
    os.makedirs(sys.argv[1], exist_ok=True)
    dal_ciz(sys.argv[1])
    for tur, ad, renkler in DOKULAR:
        yap(tur, ad, renkler, sys.argv[1])
        print(ad)
