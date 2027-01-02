"""
Sîmir'i sıfırdan kurar: gövde, kemikler ve tek tek dizilmiş tüyler. Kaynaklar/Modeller/simir.glb'yi yazar.
Önce Araclar/simir_dokusu.py çalışmalı. X ileri, Y sol, Z yukarı, metre.

  blender -b --factory-startup -P Araclar/simir_modeli.py
"""

import math
import os
import random

import bpy
import numpy as np
from mathutils import Quaternion
from mathutils import Vector as V

PROJE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
K = os.path.join(PROJE, "Saved", "Simir")
random.seed(11)
bpy.ops.wm.read_factory_settings(use_empty=True)
VS, FS, UV, AG = [], [], [], []  # köşe, yüz, yüz uv, köşe ağırlığı {kemik:ağırlık}


def ekle(vs, fs, uvs, ags):
    o = len(VS)
    VS.extend(vs)
    AG.extend(ags)
    FS.extend([tuple(i + o for i in f) for f in fs])
    UV.extend(uvs)


def hucre(tip, u, v):
    return ((tip % 8 + min(max(u, 0.004), 0.996)) / 8, (tip // 8 + min(max(v, 0.003), 0.997)) / 2)


def lerp(a, b, t):
    return a + (b - a) * t


def egri(P, s):  # P: [(s,deger)] doğrusal değil, yumuşak ara değer
    if s <= P[0][0]:
        return P[0][1]
    for i in range(len(P) - 1):
        if s <= P[i + 1][0]:
            t = (s - P[i][0]) / (P[i + 1][0] - P[i][0])
            p1, p2 = P[i][1], P[i + 1][1]
            p0 = P[i - 1][1] if i else p1
            p3 = P[i + 2][1] if i + 2 < len(P) else p2
            return (
                p1
                + (p2 - p0) * 0.5 * t
                + (p0 * 1.0 - p1 * 2.5 + p2 * 2.0 - p3 * 0.5) * t * t
                + (p1 * 1.5 - p0 * 0.5 - p2 * 1.5 + p3 * 0.5) * t**3
            )
    return P[-1][1]


# --- kemikler (sol taraf; sağ aynası)
KM = {
    "govde": ((0, 0, 0), (1.2, 0, 0.05), None),
    "gogus": ((1.2, 0, 0.05), (2.1, 0, 0.25), "govde"),
    "boyun1": ((2.1, 0, 0.25), (2.75, 0, 0.62), "gogus"),
    "boyun2": ((2.75, 0, 0.62), (3.35, 0, 0.98), "boyun1"),
    "bas": ((3.35, 0, 0.98), (4.35, 0, 1.08), "boyun2"),
    "cene": ((3.72, 0, 0.92), (4.3, 0, 0.86), "bas"),
    "kuyruk1": ((-0.9, 0, 0.02), (-1.9, 0, 0.0), "govde"),
    "kuyruk2": ((-1.9, 0, 0.0), (-3.7, 0, -0.05), "kuyruk1"),
    "kuyruk3": ((-3.7, 0, -0.05), (-5.6, 0, -0.1), "kuyruk2"),
    "kuyruk4": ((-5.6, 0, -0.1), (-8.0, 0, -0.15), "kuyruk3"),
}
OM, DI, BI, UC = V((1.35, 0.62, 0.42)), V((0.55, 3.0, 0.62)), V((1.35, 5.6, 0.66)), V((0.75, 7.9, 0.62))
for y, e in ((1, "_l"), (-1, "_r")):
    m = lambda p: (p[0], p[1] * y, p[2])
    KM["omuz" + e] = (m(OM), m(DI), "gogus")
    KM["onkol" + e] = (m(DI), m(BI), "omuz" + e)
    KM["el" + e] = (m(BI), m(UC), "onkol" + e)
    KM["uc" + e] = (m(UC), m(UC + V((-0.3, 1.6, 0))), "el" + e)
    KM["but" + e] = (m((-0.15, 0.45, -0.45)), m((-0.75, 0.5, -0.95)), "govde")
    KM["bacak" + e] = (m((-0.75, 0.5, -0.95)), m((-1.65, 0.45, -0.72)), "but" + e)
    KM["pence" + e] = (m((-1.65, 0.45, -0.72)), m((-2.2, 0.45, -0.80)), "bacak" + e)
# --- omurga boyunca kesit: s -> merkez x,z, yarı en, yarı boy
MR = [
    (-1.6, V((-1.6, 0, 0))),
    (-0.9, V((-0.9, 0, 0.0))),
    (0, V((0, 0, -0.02))),
    (1.0, V((1.0, 0, 0.0))),
    (1.8, V((1.75, 0, 0.10))),
    (2.4, V((2.3, 0, 0.38))),
    (3.0, V((2.8, 0, 0.68))),
    (3.5, V((3.22, 0, 0.93))),
    (3.9, V((3.60, 0, 1.04))),
    (4.2, V((3.92, 0, 1.03))),
]
EN = [
    (-1.6, 0.16),
    (-0.9, 0.50),
    (0, 0.86),
    (1.0, 0.98),
    (1.8, 0.78),
    (2.4, 0.50),
    (3.0, 0.36),
    (3.5, 0.34),
    (3.9, 0.31),
    (4.2, 0.16),
]
BY = [
    (-1.6, 0.12),
    (-0.9, 0.38),
    (0, 0.70),
    (1.0, 0.84),
    (1.8, 0.72),
    (2.4, 0.48),
    (3.0, 0.36),
    (3.5, 0.35),
    (3.9, 0.31),
    (4.2, 0.17),
]


def kesit(s, a):
    """a=0 sol yan, 90 sırt."""
    m = egri(MR, s)
    t = (egri(MR, min(4.2, s + 0.02)) - egri(MR, max(-1.6, s - 0.02))).normalized()
    up = V((0, 1, 0)).cross(t) * -1
    up = t.cross(V((0, 1, 0)))
    e, b = egri(EN, s), egri(BY, s)
    c, q = math.cos(a), math.sin(a)
    alt = 1.12 if q < 0 else 0.92
    p = m + V((0, 1, 0)) * e * math.copysign(abs(c) ** 0.9, c) + up * b * q * alt
    n = (V((0, 1, 0)) * c / e + up * q / (b * alt)).normalized()
    return p, n, t


def govAg(s):
    D = [(-1.3, "kuyruk1"), (-0.2, "govde"), (1.3, "gogus"), (2.55, "boyun1"), (3.1, "boyun2"), (3.6, "bas")]
    if s <= D[0][0]:
        return {D[0][1]: 1}
    for i in range(len(D) - 1):
        if s <= D[i + 1][0]:
            t = (s - D[i][0]) / (D[i + 1][0] - D[i][0])
            t = t * t * (3 - 2 * t)
            return {D[i][1]: 1 - t, D[i + 1][1]: t}
    return {"bas": 1}


def loft(halkalar, tip, ags, vv=None, kapat=True):
    n = len(halkalar[0])
    vs = [p for h in halkalar for p in h]
    fs, uv = [], []
    M = len(halkalar)
    for i in range(M - 1):
        for j in range(n):
            k = (j + 1) % n
            fs.append((i * n + j, i * n + k, (i + 1) * n + k, (i + 1) * n + j))
            a, b = (vv[i], vv[i + 1]) if vv else (i / (M - 1), (i + 1) / (M - 1))
            uv.append([hucre(tip, j / n, a), hucre(tip, (j + 1) / n, a), hucre(tip, (j + 1) / n, b), hucre(tip, j / n, b)])
    if kapat:
        for r, h in ((0, -1), (M - 1, 1)):
            o = sum((V(p) for p in halkalar[r]), V()) / n
            vs.append(o)
            c = len(vs) - 1
            for j in range(n):
                k = (j + 1) % n
                f = (r * n + k, r * n + j, c) if h < 0 else (r * n + j, r * n + k, c)
                fs.append(f)
                uv.append([hucre(tip, 0.5, 0.0 if h < 0 else 1)] * 3)
        ags = list(ags) + [ags[0], ags[-1]]
    ekle([V(p) for p in vs], fs, uv, ags)


def tuyKoy(kok, yon, yuz, boy, en, tip, ag, kavis=0.0, yay=0.10, n=5, agf=None, burul=0.0):
    """kok'ten yon'e uzanan tüy; yuz: üst yüzün normali; kavis: ucun aşağı inmesi; yay: enine bombe."""
    yon = yon.normalized()
    yan = yuz.cross(yon).normalized()
    yuz = yon.cross(yan).normalized()
    if burul:
        q = Quaternion(yon, burul)
        yan = q @ yan
        yuz = q @ yuz
    vs, fs, uv, ags = [], [], [], []
    for i in range(n + 1):
        t = i / n
        m = kok + yon * boy * t - yuz * boy * kavis * t * t
        for u in (-1, 0, 1):
            vs.append(m + yan * u * en * 0.5 + yuz * (-abs(u) * en * yay))
            ags.append(agf(t) if agf else ag)
    for i in range(n):
        for j in range(2):
            a = i * 3 + j
            fs.append((a, a + 1, a + 4, a + 3))
            u0, u1 = j / 2, (j + 1) / 2
            uv.append([hucre(tip, u0, i / n), hucre(tip, u1, i / n), hucre(tip, u1, (i + 1) / n), hucre(tip, u0, (i + 1) / n)])
    ekle(vs, fs, uv, ags)


# gövde altı
S = np.linspace(-1.6, 4.2, 44)
A = [i * 2 * math.pi / 20 for i in range(20)]
loft(
    [[kesit(s, a)[0] - kesit(s, a)[1] * (0.05 + 0.07 * math.exp(-(((s - 1.8) / 0.6) ** 2))) for a in A] for s in S],
    12,
    [govAg(s) for s in S for _ in A],
    [(i % 8) / 8 if i % 8 else 0 for i in range(44)],
)
# gövde ve boyun tüyleri: arkadan öne sıra sıra, kiremit gibi
s = -1.35
while s < 4.0:
    e, b = egri(EN, s), egri(BY, s)
    boyun = min(max((s - 1.7) / 1.0, 0), 1)
    basi = min(max((s - 3.25) / 0.4, 0), 1)
    boy = lerp(lerp(0.62, 0.50, boyun), 0.17, basi)
    en = lerp(lerp(0.34, 0.19, boyun), 0.085, basi)
    adet = max(9, int(math.pi * (e + b) / (en * 0.52)))
    kay = random.random()
    for i in range(adet):
        a = 2 * math.pi * (i + kay) / adet + random.uniform(-0.05, 0.05)
        p, n, t = kesit(s + random.uniform(-0.02, 0.02), a)
        alt = math.sin(a) < -0.15
        if basi > 0 and s > 3.72:
            continue
        tip = (
            (11 if basi > 0.45 else 8 if boyun > 0.62 + 0.12 * math.sin(i * 2.4) else 5)
            if boyun > 0.35
            else (6 if alt and s > 0.2 else 7 if alt else 4)
        )
        yon = (-t + n * lerp(0.10, 0.16, boyun) + V((0, 0, -0.10 * boyun))).normalized()
        tuyKoy(
            p - n * 0.012 + n * 0.035 * math.exp(-(((s - 1.75) / 0.5) ** 2)),
            yon + n * 0.13 * math.exp(-(((s - 1.75) / 0.5) ** 2)),
            n,
            boy * random.uniform(0.88, 1.12),
            en * random.uniform(0.9, 1.12),
            tip,
            govAg(s),
            kavis=0.16,
            yay=0.13,
            n=3,
            burul=random.uniform(-0.08, 0.08),
        )
    s += lerp(lerp(0.20, 0.15, boyun), 0.055, basi)
# yüz: ince başlık tüyleri öne kadar
for s in np.arange(3.72, 4.10, 0.042):
    ad = 26
    for i in range(ad):
        a = 2 * math.pi * (i + random.random() * 0.5) / ad
        p, n, t = kesit(s, a)
        if (p - V((3.83, math.copysign(0.262, p.y), 1.105))).length < 0.095:
            continue
        tuyKoy(p, (-t + n * 0.10), n, 0.15, 0.07, 11, {"bas": 1}, kavis=0.1, yay=0.12, n=2)


# gaga: üst çene kancalı, alt çene ayrı kemik
def halka(m, yukari, en, ust, alt, n=14):
    return [
        m
        + V((0, 1, 0)) * en * math.cos(2 * math.pi * i / n)
        + yukari * ((ust if math.sin(2 * math.pi * i / n) > 0 else alt) * math.sin(2 * math.pi * i / n))
        for i in range(n)
    ]


G = [
    ((3.80, 1.02), 0.17, 0.17, 0.05),
    ((3.95, 1.03), 0.165, 0.17, 0.05),
    ((4.10, 1.03), 0.145, 0.155, 0.05),
    ((4.25, 1.01), 0.115, 0.125, 0.05),
    ((4.38, 0.965), 0.08, 0.09, 0.05),
    ((4.47, 0.89), 0.05, 0.06, 0.045),
    ((4.50, 0.80), 0.026, 0.035, 0.03),
    ((4.485, 0.72), 0.006, 0.008, 0.008),
]
G = [((3.80 + (x - 3.80) * 0.74, z), e, u * 1.02, a) for (x, z), e, u, a in G]
loft(
    [halka(V((x, 0, z)), V((min(1, max(0, (x - 4.08) / 0.24)) * 0.8, 0, 1)).normalized(), e, u, a) for (x, z), e, u, a in G],
    13,
    [{"bas": 1} for _ in G for _ in range(14)],
    [0.12, 0.22, 0.34, 0.48, 0.62, 0.76, 0.88, 0.97],
)
G = [
    ((3.78, 0.93), 0.13, 0.03, 0.08),
    ((3.95, 0.925), 0.125, 0.02, 0.075),
    ((4.12, 0.915), 0.10, 0.015, 0.06),
    ((4.27, 0.90), 0.065, 0.01, 0.045),
    ((4.36, 0.89), 0.02, 0.008, 0.015),
]
G = [((3.78 + (x - 3.78) * 0.72, z), e, u, a) for (x, z), e, u, a in G]
loft(
    [halka(V((x, 0, z)), V((0, 0, 1)), e, u, a) for (x, z), e, u, a in G],
    13,
    [{"cene": 1} for _ in G for _ in range(14)],
    [0.15, 0.3, 0.5, 0.7, 0.9],
)
# göz ve kaş kemiği
for y in (1, -1):
    m = V((3.83, 0.262 * y, 1.105))
    d = V((0.34, 0.94 * y, 0.05)).normalized()
    r = 0.062
    sag = V((0, 0, 1)).cross(d).normalized()
    up = d.cross(sag)
    vs, fs, uv = [m + d * r], [], []
    for i in range(1, 6):
        th = i * math.pi / 10
        for j in range(16):
            f = 2 * math.pi * j / 16
            vs.append(m + d * r * math.cos(th) + (sag * math.cos(f) + up * math.sin(f)) * r * math.sin(th))

    def guv(i):
        if i == 0:
            return hucre(15, 0.5, 0.5)
        k, j = (i - 1) // 16 + 1, (i - 1) % 16
        q = 0.5 * k / 5 * 0.98
        return hucre(15, 0.5 + q * math.cos(2 * math.pi * j / 16), 0.5 + q * math.sin(2 * math.pi * j / 16))

    for j in range(16):
        fs.append((0, 1 + j, 1 + (j + 1) % 16))
    for i in range(4):
        for j in range(16):
            a = 1 + i * 16 + j
            b = 1 + i * 16 + (j + 1) % 16
            fs.append((a, a + 16, b + 16, b))
    ekle(vs, fs, [[guv(i) for i in f] for f in fs], [{"bas": 1}] * len(vs))
    kas = [V((3.66, 0.29 * y, 1.17)), V((3.78, 0.315 * y, 1.185)), V((3.89, 0.29 * y, 1.165)), V((4.0, 0.215 * y, 1.115))]
    loft(
        [
            [p + V((0, math.cos(a) * q * 1.1, math.sin(a) * q)) for a in [i * 2 * math.pi / 8 for i in range(8)]]
            for p, q in zip(kas, (0.02, 0.038, 0.036, 0.012))
        ],
        12,
        [{"bas": 1}] * 32,
    )
    for i in range(40):
        t = (i % 20) / 19
        p = egri([(0, kas[0]), (0.33, kas[1]), (0.7, kas[2]), (1, kas[3])], t)
        tuyKoy(
            p + V((0.03, 0.02 * y * (1 if i < 20 else -1), 0.03)),
            V((-1, 0.10 * y, 0.10)),
            V((0, 0.5 * y * (1 if i < 20 else -0.2), 1)),
            0.19,
            0.075,
            11,
            {"bas": 1},
            kavis=0.1,
            n=2,
        )
# sorguç
for q, (ad, by, yk) in enumerate([(9, 1.45, 0.75), (8, 1.05, 0.50), (10, 0.70, 0.28)]):
    for i in range(ad):
        f = (i - (ad - 1) / 2) / ((ad - 1) / 2)
        p = V((3.50 - 0.09 * q - 0.05 * abs(f), 0.16 * f, 1.33 - 0.05 * q - 0.07 * f * f))
        yon = V((-1, 0.40 * f, yk - 0.30 * abs(f)))
        yuz = V((0.35, 0.9 * (1 if f >= 0 else -1) * (0.35 + abs(f)), 0.75))
        tuyKoy(p, yon, yuz, by - 0.30 * abs(f), 0.27 - 0.03 * q, 10, {"bas": 1}, kavis=0.26, yay=0.10, n=7)


# --- kanat
def kol(s, y):  # s 0..1: omuz->uç
    P = [(0, OM), (0.36, DI), (0.70, BI), (1, UC)]
    for i in range(3):
        if s <= P[i + 1][0] or i == 2:
            t = (s - P[i][0]) / (P[i + 1][0] - P[i][0])
            p = P[i][1].lerp(P[i + 1][1], t)
            return V((p.x, p.y * y, p.z))


def onKenar(s, y):
    p = kol(s, y)
    return p + V((egri([(0, 0.20), (0.18, 0.62), (0.36, 0.78), (0.55, 0.48), (0.70, 0.20), (0.85, 0.14), (1, 0.10)], s), 0, 0))


def kolAg(s, e):
    D = [
        (0, "gogus"),
        (0.10, "omuz" + e),
        (0.28, "omuz" + e),
        (0.44, "onkol" + e),
        (0.62, "onkol" + e),
        (0.76, "el" + e),
        (0.90, "el" + e),
        (1.02, "uc" + e),
    ]
    for i in range(len(D) - 1):
        if s <= D[i + 1][0]:
            t = (s - D[i][0]) / (D[i + 1][0] - D[i][0])
            return {D[i][1]: 1} if D[i][1] == D[i + 1][1] else {D[i][1]: 1 - t, D[i + 1][1]: t}
    return {"uc" + e: 1}


def aci(s):
    return math.radians(
        egri([(0, -4), (0.3, 2), (0.55, 8), (0.70, 24), (0.80, 44), (0.90, 64), (1, 84)], s)
    )  # gövdeden dışa yelpaze


for y, e in ((1, "_l"), (-1, "_r")):
    yn = lambda s, ek=0.0: V((-math.cos(aci(s) + ek), math.sin(aci(s) + ek) * y, 0))
    yuk = V((0, 0, 1))
    # kol eti
    SS = np.linspace(0, 1, 26)
    hal = []
    for s in SS:
        o = onKenar(s, y)
        d = yn(s)
        g = egri([(0, 1.05), (0.36, 1.15), (0.7, 0.62), (1, 0.22)], s)
        k = egri([(0, 0.22), (0.36, 0.17), (0.7, 0.11), (1, 0.03)], s)
        hal.append(
            [
                o
                + d * g * (0.5 - 0.5 * math.cos(a))
                + yuk * k * math.sin(a) * (1 if math.sin(a) > 0 else 0.55) * (1.25 - 0.75 * (0.5 - 0.5 * math.cos(a)))
                for a in [i * 2 * math.pi / 12 * y for i in range(12)]
            ]
        )
    loft(hal, 12, [kolAg(s, e) for s in SS for _ in range(12)], [(i % 5) / 5 for i in range(26)])
    # telekler: el (11) ve kol (19)
    for i in range(11):
        t = i / 10
        s = lerp(0.715, 1.0, t)
        boy = egri([(0, 2.72), (0.2, 2.95), (0.45, 3.45), (0.75, 3.75), (1, 3.3)], t)
        d = yn(s)
        p = onKenar(s, y) + d * 0.26 + V((0, 0, -0.05 - 0.008 * i))
        tuyKoy(p, d, yuk, boy, 0.74, 0, kolAg(s, e), kavis=lerp(0.05, -0.05, min(1, t * 1.4)), yay=0.07, n=8, burul=-0.12 * y)
    for i in range(20):
        t = i / 19
        s = lerp(0.03, 0.69, t)
        d = yn(s)
        p = onKenar(s, y) + d * egri([(0, 0.65), (0.5, 0.80), (1, 0.40)], t) + V((0, 0, -0.045 - 0.004 * i))
        tuyKoy(
            p,
            d,
            yuk,
            egri([(0, 2.05), (0.5, 2.35), (1, 2.55)], t),
            0.66,
            1,
            kolAg(s, e),
            kavis=0.05,
            yay=0.08,
            n=6,
            burul=-0.10 * y,
        )
    # üst örtü tüyleri: (kök uzaklığı, boy, en, adet, tip, yükseklik)
    for q, (uz, boy, en, ad, tip, z) in enumerate(
        [
            (0.66, 1.30, 0.44, 40, 2, 0.045),
            (0.50, 1.00, 0.36, 48, 2, 0.085),
            (0.37, 0.78, 0.30, 56, 3, 0.12),
            (0.25, 0.62, 0.26, 64, 3, 0.15),
            (0.14, 0.50, 0.22, 72, 4, 0.17),
            (0.05, 0.40, 0.19, 80, 4, 0.165),
            (-0.02, 0.30, 0.16, 88, 5, 0.12),
        ]
    ):
        for i in range(ad):
            s = (i + 0.5 * (q % 2) + random.uniform(-0.12, 0.12)) / ad
            s = min(max(s, 0.0), 1)
            g = egri([(0, 1.0), (0.36, 1.1), (0.7, 0.75), (1, 0.42)], s)
            d = yn(s)
            kz = egri([(0, 1.15), (0.36, 1.0), (0.7, 0.72), (1, 0.30)], s)
            tuyKoy(
                onKenar(s, y) + d * uz * g + yuk * z * kz,
                d + yuk * (0.03 if q < 5 else 0.10),
                yuk,
                boy * g**0.8 * random.uniform(0.92, 1.08),
                en * random.uniform(0.92, 1.1),
                tip,
                kolAg(s, e),
                kavis=0.07,
                yay=0.12,
                n=3,
                burul=-0.10 * y,
            )
    # alt örtü tüyleri: açık renk
    for q, (uz, boy, en, ad, tip, z) in enumerate(
        [
            (0.62, 1.15, 0.42, 40, 7, -0.10),
            (0.44, 0.85, 0.34, 48, 6, -0.125),
            (0.27, 0.62, 0.28, 56, 6, -0.13),
            (0.10, 0.46, 0.22, 68, 6, -0.11),
            (-0.01, 0.32, 0.17, 80, 5, -0.06),
        ]
    ):
        for i in range(ad):
            s = min(max((i + 0.5 * (q % 2) + random.uniform(-0.12, 0.12)) / ad, 0), 1)
            g = egri([(0, 1.0), (0.36, 1.1), (0.7, 0.75), (1, 0.42)], s)
            d = yn(s)
            kz = egri([(0, 1.15), (0.36, 1.05), (0.7, 1.15), (0.85, 0.9), (1, 0.45)], s)
            tuyKoy(
                onKenar(s, y) + d * uz * g + yuk * z * kz,
                d - yuk * 0.07,
                -yuk,
                boy * g**0.8 * random.uniform(0.92, 1.08),
                en * random.uniform(0.92, 1.1),
                tip,
                kolAg(s, e),
                kavis=0.05,
                yay=0.12,
                n=3,
                burul=0.10 * y,
            )
    # omuz tüyleri: gövdeyle kanadın birleştiği yeri örter
    for i in range(46):
        f = random.random()
        g = random.random()
        p = V((lerp(1.75, -0.1, f), y * lerp(0.34, 1.05, g), lerp(0.74, 0.52, g) + 0.05 * math.sin(f * 3) - 0.10 * f))
        tuyKoy(
            p,
            V((-1, 0.10 * y, -0.03)),
            V((0, 0.22 * y, 1)),
            random.uniform(0.6, 0.85),
            0.34,
            3 if g > 0.4 else 4,
            {"gogus": 0.55, "omuz" + e: 0.25 + 0.0 * g, "govde": 0.2},
            kavis=0.10,
            yay=0.13,
            n=4,
            burul=random.uniform(-0.1, 0.1),
        )


# --- kuyruk
def kAg(x):
    D = [(-0.9, "kuyruk1"), (-1.9, "kuyruk1"), (-2.9, "kuyruk2"), (-4.8, "kuyruk3"), (-7.0, "kuyruk4")]
    for i in range(len(D) - 1):
        if x >= D[i + 1][0]:
            t = min(max((x - D[i][0]) / (D[i + 1][0] - D[i][0]), 0), 1)
            return {D[i][1]: 1} if D[i][1] == D[i + 1][1] else {D[i][1]: 1 - t, D[i + 1][1]: t}
    return {"kuyruk4": 1}


for i in range(16):
    f = (i - 7.5) / 7.5
    a = f * 0.60
    p = V((-1.35, 0.32 * f, -0.05 - 0.014 * abs(i - 7.5)))
    d = V((-math.cos(a), math.sin(a), 0))
    tuyKoy(
        p,
        d,
        V((0, 0, 1)),
        2.9 - 0.65 * abs(f),
        0.60,
        1,
        None,
        kavis=0.03,
        yay=0.06,
        n=6,
        agf=lambda t: {"kuyruk1": 1 - 0.55 * t, "kuyruk2": 0.55 * t},
    )
# tavus kuyruğu: üst üste binen göz desenli tüyler, içte uzun dışta kısa; uçlara doğru açılıp hafifçe sarkar
KUY = []
for q, (ad, b0, yel, zz) in enumerate(
    [(13, 6.9, 0.30, 0.02), (14, 5.9, 0.36, 0.05), (13, 4.9, 0.40, 0.08), (12, 3.9, 0.43, 0.11), (11, 2.9, 0.45, 0.14)]
):
    for i in range(ad):
        f = (i - (ad - 1) / 2) / ((ad - 1) / 2) if ad > 1 else 0
        f = max(-1, min(1, f + random.uniform(-0.05, 0.05)))
        KUY.append((zz, f, b0 * (1 - 0.20 * f * f) * random.uniform(0.94, 1.05), yel, random.uniform(-0.12, 0.12)))
for zz, f, b, yel, bur in KUY:
    p = V((-1.42 + 0.06 * zz, 0.26 * f, zz * 1.3 + 0.05 * (1 - f * f)))
    a = f * yel
    yon0 = V((-math.cos(a), math.sin(a), 0.05)).normalized()
    yan = V((0, 1, 0))
    vs, fs, uv, ags = [], [], [], []
    n = 14
    en = 0.52
    for i in range(n + 1):
        t = i / n
        m = (
            p
            + yon0 * b * t
            + V((0, 0.22 * f * b * t * t * 0.6, -0.0085 * (b * t) ** 2 + 0.10 * math.sin(min(1, b * t / 6) * 3) * (1 - f * f)))
        )
        nr = (V((0, 0.35 * f * t, 1))).normalized()
        yn = nr.cross(yon0).normalized()
        yn = Quaternion(yon0, bur) @ yn
        for uu in (-1, 0, 1):
            vs.append(m + yn * uu * en * 0.5 * (0.55 + 0.45 * min(1, t * 1.6)) - nr * abs(uu) * en * 0.07)
            ags.append(kAg(m.x))
    for i in range(n):
        for jj in range(2):
            a0 = i * 3 + jj
            fs.append((a0, a0 + 1, a0 + 4, a0 + 3))
            u0, u1 = jj / 2, (jj + 1) / 2
            uv.append([hucre(9, u0, i / n), hucre(9, u1, i / n), hucre(9, u1, (i + 1) / n), hucre(9, u0, (i + 1) / n)])
    ekle(vs, fs, uv, ags)
for q, (x, boy, ad, g) in enumerate(
    [(-1.75, 1.05, 15, 0.40), (-1.55, 0.95, 15, 0.44), (-1.30, 0.85, 15, 0.48), (-1.05, 0.75, 15, 0.52)]
):
    for yz in (1, -1):
        for i in range(ad):
            f = (i + 0.5 * (q % 2) - 7) / 7
            tuyKoy(
                V((x, g * f, (0.10 + 0.03 * q) * yz * (1 - 0.4 * f * f))),
                V((-1, 0.30 * f, 0)),
                V((0, 0.2 * f, yz)),
                boy,
                0.32,
                2 if yz > 0 else 7,
                {"kuyruk1": 1},
                kavis=0.05,
                yay=0.12,
                n=3,
            )
# --- bacaklar (uçuşta geriye toplanmış)
for y, e in ((1, "_l"), (-1, "_r")):
    a, b, c = [V((p[0], p[1] * y, p[2])) for p in ((-0.15, 0.45, -0.45), (-0.75, 0.5, -0.95), (-1.65, 0.45, -0.72))]

    def boru(P, R, tip, ags, vv=None):
        H = []
        for i, (p, r) in enumerate(zip(P, R)):
            t = (P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]).normalized()
            s1 = t.cross(V((0, 1, 0.01))).normalized()
            s2 = t.cross(s1)
            H.append([p + (s1 * math.cos(k) + s2 * math.sin(k)) * r for k in [j * 2 * math.pi / 10 for j in range(10)]])
        loft(H, tip, [g for g in ags for _ in range(10)], vv)

    boru(
        [a, a.lerp(b, 0.5), b, b.lerp(c, 0.25)],
        [0.34, 0.30, 0.20, 0.13],
        12,
        [{"govde": 0.5, "but" + e: 0.5}, {"but" + e: 1}, {"but" + e: 0.5, "bacak" + e: 0.5}, {"bacak" + e: 1}],
    )
    for i in range(90):
        t = random.random() ** 0.8 * 1.12
        k = random.random() * 6.28
        m = a.lerp(b, min(t, 1)) if t < 1 else b.lerp(c, (t - 1) * 2.2)
        d = (b - a).normalized() if t < 0.9 else (c - b).normalized()
        s1 = d.cross(V((0, 1, 0))).normalized()
        s2 = d.cross(s1)
        n = s1 * math.cos(k) + s2 * math.sin(k)
        tuyKoy(
            m + n * lerp(0.31, 0.17, min(t, 1)),
            d + n * 0.15,
            n,
            0.42,
            0.22,
            6,
            {"but" + e: 1} if t < 0.9 else {"bacak" + e: 1},
            kavis=0.15,
            yay=0.13,
            n=3,
        )
    boru([b.lerp(c, 0.15), b.lerp(c, 0.5), c], [0.115, 0.095, 0.11], 14, [{"bacak" + e: 1}] * 3, [0.1, 0.5, 0.9])
    for w, (dy, boy) in enumerate([(-0.42, 0.62), (0, 0.74), (0.42, 0.62), (9, 0.48)]):
        d = V((-1, dy * y, -0.10)).normalized() if dy < 5 else V((0.55, 0, -0.75)).normalized()
        P = [c + d * boy * t + V((0, 0, -0.10 * math.sin(t * 2.6))) for t in (0, 0.33, 0.66, 1)]
        boru(P, [0.08, 0.07, 0.06, 0.045], 14, [{"pence" + e: 1}] * 4, [0.1, 0.4, 0.7, 0.95])
        q = P[-1]
        boru(
            [q, q + d * 0.12 + V((0, 0, -0.05)), q + d * 0.17 + V((0, 0, -0.17)), q + d * 0.14 + V((0, 0, -0.27))],
            [0.05, 0.04, 0.022, 0.004],
            13,
            [{"pence" + e: 1}] * 4,
            [0.72, 0.8, 0.9, 0.98],
        )
# --- ağ
me = bpy.data.meshes.new("simir")
me.from_pydata([tuple(v) for v in VS], [], FS)
u = me.uv_layers.new(name="UVMap")
k = 0
for f in UV:
    for w in f:
        u.data[k].uv = w
        k += 1
me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
me.update()
ob = bpy.data.objects.new("simir", me)
bpy.context.collection.objects.link(ob)
mt = bpy.data.materials.new("SimirTuy")
mt.use_nodes = True
mt.use_backface_culling = False
nt = mt.node_tree
bs = nt.nodes["Principled BSDF"]
bs.inputs["Roughness"].default_value = 0.92
bs.inputs["Metallic"].default_value = 0
im = nt.nodes.new("ShaderNodeTexImage")
im.image = bpy.data.images.load(K + "/simir_renk.png")
nr = nt.nodes.new("ShaderNodeTexImage")
nr.image = bpy.data.images.load(K + "/simir_nor.png")
nr.image.colorspace_settings.name = "Non-Color"
nm = nt.nodes.new("ShaderNodeNormalMap")
nm.inputs["Strength"].default_value = 0.8
rn = nt.nodes.new("ShaderNodeMath")
rn.operation = "GREATER_THAN"
rn.inputs[1].default_value = 0.4
nt.links.new(im.outputs["Color"], bs.inputs["Base Color"])
nt.links.new(im.outputs["Alpha"], rn.inputs[0])
nt.links.new(rn.outputs[0], bs.inputs["Alpha"])
nt.links.new(nr.outputs["Color"], nm.inputs["Color"])
nt.links.new(nm.outputs["Normal"], bs.inputs["Normal"])
me.materials.append(mt)
ar = bpy.data.armatures.new("Iskelet")
ao = bpy.data.objects.new("Iskelet", ar)
bpy.context.collection.objects.link(ao)
bpy.context.view_layer.objects.active = ao
bpy.ops.object.mode_set(mode="EDIT")
kk = ar.edit_bones.new("kok")
kk.head = (0, 0, 0)
kk.tail = (0, 0, 0.5)
for ad, (h, t, p) in KM.items():
    b = ar.edit_bones.new(ad)
    b.head = h
    b.tail = t
    b.parent = ar.edit_bones[p or "kok"]
bpy.ops.object.mode_set(mode="OBJECT")
gr = {ad: ob.vertex_groups.new(name=ad) for ad in KM}
for i, a in enumerate(AG):
    tp = sum(a.values())
    for ad, w in a.items():
        gr[ad].add([i], w / tp, "REPLACE")
ob.parent = ao
md = ob.modifiers.new("a", "ARMATURE")
md.object = ao
print("köşe", len(VS), "üçgen", sum(len(f) - 2 for f in FS))
bpy.ops.export_scene.gltf(
    filepath=os.path.join(PROJE, "Kaynaklar", "Modeller", "simir.glb"),
    export_format="GLB",
    export_animations=False,
    export_yup=True,
    export_tangents=True,
    export_image_format="AUTO",
)
