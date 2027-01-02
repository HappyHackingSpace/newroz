"""
Sîmir'in tüy atlasını çizer (Saved/Simir/simir_renk.png ve simir_nor.png): 8 sütun, 2 sıra, her göz bir tüy.
Tüyün kökü altta, ucu üstte. Hiçbir fotoğraf kullanılmaz, bütün desenler hesaptan gelir.

  pip install numpy opencv-python
  python Araclar/simir_dokusu.py
"""

import os

import cv2
import numpy as np

CIKTI = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Saved", "Simir")
os.makedirs(CIKTI, exist_ok=True)
W, H = 256, 1024


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(h, w, sy, sx, seed):
    r = np.random.default_rng(seed)
    n = r.random((max(2, h // sy), max(2, w // sx))).astype(np.float32)
    return cv2.resize(n, (w, h), interpolation=cv2.INTER_CUBIC)


def C(*c):
    return np.array(c, np.float32) / 255


def tuy(tip, seed):
    v = np.linspace(0, 1, H)[:, None] * np.ones((1, W))
    u = np.linspace(-1, 1, W)[None] * np.ones((H, 1))
    P = dict(sivri=1.0, en=0.86, asim=0.0, yarik=0.5, aci=1.1)
    P.update(tip.get("p", {}))
    # dış hat
    uc = 1 - np.clip((v - (1 - P["uclan"])) / P["uclan"], 0, 1) ** P["sivri"]
    kok = 0.10 + 0.90 * smooth(0.02, P["kok"], v)
    w = P["en"] * np.sqrt(np.clip(uc, 0, 1)) * kok
    sag = w * (1 + P["asim"])
    sol = w * (1 - P["asim"])
    kenar = np.where(u > 0, u / np.maximum(sag, 1e-3), -u / np.maximum(sol, 1e-3))
    # barb çizgileri: sapın iki yanında yukarı doğru eğik
    b = v * H * 0.20 - np.abs(u) * W * 0.5 * P["aci"] * 0.20
    tel = 0.5 + 0.5 * np.sin(b * 2 * np.pi * 0.55 + noise(H, W, 64, 32, seed) * 3)
    ince = noise(H, W, 2, 24, seed + 1)
    ince = 0.6 * ince + 0.4 * tel
    # yarıklar: barb doğrultusunda kenardan içeri
    y = v * H - np.abs(u) * W * 0.5 * P["aci"]
    yn = np.interp(
        y,
        np.arange(-300, H + 1),
        cv2.GaussianBlur(np.random.default_rng(seed + 2).random((1, H + 301)).astype(np.float32), (0, 0), 2.2).ravel() * 1.0,
    )
    yn = (yn - 0.5) / 0.13
    der = np.clip(yn - 1.0, 0, 1.6) * P["yarik"] * np.where(u > 0, 1, 0.8)
    alfa = (
        ((1 - kenar) * np.maximum(w, 0.02) * W * 0.5 > 0).astype(np.float32)
        * (kenar < 1 - der * 0.45)
        * (kenar < 0.94 + 0.10 * ince)
    )
    sap = np.abs(u) * W * 0.5 < np.interp(v, [0, 1], [7, 1.2])
    alfa = np.maximum(alfa, sap * (v < 0.985))
    alfa[:3] = 0
    if P.get("kalamus"):
        alfa = np.where((v < P["kalamus"]) & (~sap), 0, alfa)
    r = tip["renk"](u, v, kenar, seed)
    r = r * (0.70 + 0.48 * ince)[..., None] * (1 - 0.30 * np.clip(kenar, 0, 1) ** 6)[..., None]
    r = np.where(sap[..., None], r * 0.4 + np.array(tip.get("sap", C(150, 120, 84))) * 0.6, r)
    h = (1 - np.abs(u) * 0.4) * 0.5 + 0.16 * tel + 0.10 * ince + 0.35 * np.clip(1 - np.abs(u) * W * 0.5 / 7, 0, 1)
    return np.clip(r, 0, 1), alfa.astype(np.float32), h


def kar(a, b, t):
    return a * (1 - t[..., None]) + b * t[..., None]


def band(v, u, n, seed, k=0.5):
    return smooth(0.45, 0.62, 0.5 + 0.5 * np.sin((v * n + np.abs(u) * k) * 2 * np.pi + noise(H, W, 80, 40, seed) * 2.2))


kahve, koyu, bakir, altin, krem, turkuaz, al = (
    C(92, 58, 34),
    C(38, 26, 20),
    C(168, 88, 38),
    C(214, 150, 62),
    C(222, 196, 150),
    C(22, 104, 108),
    C(140, 34, 24),
)


def kanat(u, v, k, s):
    r = kar(np.broadcast_to(bakir * 0.85, (H, W, 3)), np.broadcast_to(koyu, (H, W, 3)), smooth(0.15, 0.55, v))
    r = kar(r, np.broadcast_to(kahve * 0.7, (H, W, 3)), band(v, u, 9, s) * 0.55 * (1 - smooth(0.6, 0.8, v)))
    return kar(r, np.broadcast_to(turkuaz * 0.62, (H, W, 3)), smooth(0.55, 0.95, v) * (u > 0) * 0.55)


def ikinci(u, v, k, s):
    r = kar(np.broadcast_to(bakir, (H, W, 3)), np.broadcast_to(kahve * 0.75, (H, W, 3)), band(v, u, 7, s) * 0.8)
    r = kar(r, np.broadcast_to(koyu, (H, W, 3)), smooth(0.72, 0.86, v))
    return kar(r, np.broadcast_to(altin * 0.9, (H, W, 3)), smooth(0.955, 0.985, v))


def ortu(a, b, c):
    def f(u, v, k, s):
        r = kar(
            np.broadcast_to(a, (H, W, 3)),
            np.broadcast_to(b, (H, W, 3)),
            smooth(0.35, 0.85, v) * (1 - np.clip(k, 0, 1) ** 2 * 0.6),
        )
        return kar(
            r, np.broadcast_to(c, (H, W, 3)), np.clip(smooth(0.80, 1.0, np.clip(k, 0, 1)), 0, 1) * smooth(0.45, 0.8, v) * 0.8
        )

    return f


yesil, mavi = C(58, 104, 52), C(20, 52, 120)


def goz(u, v, k, s):
    r = kar(
        np.broadcast_to(bakir * 0.62, (H, W, 3)),
        np.broadcast_to(yesil, (H, W, 3)),
        smooth(0.15, 0.7, v) * (0.55 + 0.45 * noise(H, W, 90, 30, s)),
    )
    r = kar(r, np.broadcast_to(altin * 0.95, (H, W, 3)), np.clip(k, 0, 1) ** 3 * 0.55)
    dal = 0.03 * (noise(H, W, 40, 30, s + 3) - 0.5)
    d = np.sqrt((u / 0.70) ** 2 + ((v - 0.865) / 0.092) ** 2) + dal
    ic = np.sqrt((u / 0.70) ** 2 + ((v - 0.853) / 0.092) ** 2) + dal
    for R, c, q in ((1.12, altin * 0.8, d), (0.98, bakir * 1.1, d), (0.70, turkuaz * 1.15, ic), (0.44, mavi * 0.75, ic)):
        r = kar(r, np.broadcast_to(c, (H, W, 3)), 1 - smooth(R - 0.10, R, q))
    return r


def boyunT(u, v, k, s):
    r = kar(np.broadcast_to(kahve * 0.8, (H, W, 3)), np.broadcast_to(turkuaz * 0.95, (H, W, 3)), smooth(0.2, 0.7, v))
    r = kar(r, np.broadcast_to(yesil * 1.1, (H, W, 3)), smooth(0.35, 0.8, noise(H, W, 120, 60, s)) * 0.6)
    return kar(
        r,
        np.broadcast_to(altin * 0.9, (H, W, 3)),
        np.clip(smooth(0.72, 1.0, np.clip(k, 0, 1)), 0, 1) * smooth(0.4, 0.8, v) * 0.75,
    )


T = [
    dict(renk=kanat, p=dict(uclan=0.30, sivri=2.2, kok=0.16, en=0.62, asim=0.34, yarik=0.55, kalamus=0.07)),
    dict(renk=ikinci, p=dict(uclan=0.14, sivri=2.6, kok=0.14, en=0.86, asim=0.10, yarik=0.45, kalamus=0.05)),
    dict(renk=ortu(bakir * 0.9, kahve * 1.15, altin * 1.05), p=dict(uclan=0.26, sivri=2.4, kok=0.2, en=0.90, yarik=0.35)),
    dict(renk=ortu(bakir * 0.6, koyu * 1.5, bakir * 1.25), p=dict(uclan=0.42, sivri=2.2, kok=0.3, en=0.94, yarik=0.3)),
    dict(renk=ortu(kahve * 0.9, bakir * 0.72, altin * 1.0), p=dict(uclan=0.55, sivri=2.1, kok=0.3, en=0.94, yarik=0.3)),
    dict(renk=ortu(bakir * 0.8, altin * 1.05, altin * 1.2), p=dict(uclan=0.80, sivri=1.5, kok=0.3, en=0.62, yarik=0.5)),
    dict(renk=ortu(krem * 0.75, bakir * 1.1, krem * 0.95), p=dict(uclan=0.55, sivri=2.1, kok=0.3, en=0.94, yarik=0.4)),
    dict(renk=ortu(krem * 0.7, krem * 0.95, krem), p=dict(uclan=0.6, sivri=1.8, kok=0.3, en=0.92, yarik=0.8)),
    dict(renk=boyunT, p=dict(uclan=0.62, sivri=1.8, kok=0.3, en=0.84, yarik=0.45)),
    dict(renk=goz, p=dict(uclan=0.15, sivri=2.0, kok=0.80, en=0.90, yarik=1.5, aci=1.7)),
    dict(renk=ortu(al * 0.9, al * 1.15, altin * 1.1), p=dict(uclan=0.35, sivri=1.7, kok=0.75, en=0.60, yarik=0.8)),
    dict(renk=ortu(altin * 0.6, altin * 0.9, altin * 1.05), p=dict(uclan=0.6, sivri=1.9, kok=0.3, en=0.86, yarik=0.4)),
]
A = np.zeros((2 * H, 8 * W, 4), np.float32)
N = np.zeros((2 * H, 8 * W), np.float32)
A[..., :3] = kahve * 0.8
for i, t in enumerate(T):
    r, a, h = tuy(t, 100 + i * 10)
    r0 = r.copy()
    # saydam yerlere komşu renk sızsın (mip kenarı koyu kalmasın)
    m = a[..., None]
    bl = cv2.GaussianBlur(r * m, (0, 0), 14) / np.maximum(cv2.GaussianBlur(a, (0, 0), 14), 1e-3)[..., None]
    r = r * m + bl * (1 - m)
    y0 = (1 - i // 8) * H
    x0 = (i % 8) * W
    A[y0 : y0 + H, x0 : x0 + W, :3] = np.clip(r, 0, 1)[::-1]
    A[y0 : y0 + H, x0 : x0 + W, 3] = a[::-1]
    N[y0 : y0 + H, x0 : x0 + W] = h[::-1]


# düz gözler (alfa 1): 12 gövde altı, 13 gaga, 14 bacak pulu, 15 göz
def duz(i, r, h):
    y0 = (1 - i // 8) * H
    x0 = (i % 8) * W
    A[y0 : y0 + H, x0 : x0 + W, :3] = np.clip(r, 0, 1)[::-1]
    A[y0 : y0 + H, x0 : x0 + W, 3] = 1
    N[y0 : y0 + H, x0 : x0 + W] = h[::-1]


v = np.linspace(0, 1, H)[:, None] * np.ones((1, W))
u = np.linspace(-1, 1, W)[None] * np.ones((H, 1))
n = noise(H, W, 6, 6, 5)
duz(12, np.broadcast_to(kahve * 0.62, (H, W, 3)) * (0.7 + 0.5 * n)[..., None], n * 0.4)
duz(
    13,
    kar(
        np.broadcast_to(C(206, 150, 50), (H, W, 3)),
        np.broadcast_to(C(34, 30, 32), (H, W, 3)),
        smooth(0.30, 0.62, v + 0.05 * noise(H, W, 60, 60, 8)),
    )
    * (0.9 + 0.14 * noise(H, W, 60, 24, 9))[..., None],
    noise(H, W, 80, 40, 9) * 0.05,
)
p = np.abs(np.sin(v * np.pi * 26 + np.where((u * 4).astype(int) % 2 == 0, 0, np.pi / 2))) * np.abs(np.sin(u * np.pi * 4))
duz(14, np.broadcast_to(C(196, 142, 54), (H, W, 3)) * (0.45 + 0.6 * np.sqrt(p))[..., None], np.sqrt(p) * 0.6)
d = np.sqrt(u**2 + ((v - 0.5) * 2) ** 2)
r = np.broadcast_to(C(20, 14, 12), (H, W, 3))
r = kar(
    np.broadcast_to(C(26, 18, 14), (H, W, 3)),
    np.broadcast_to(C(232, 150, 24), (H, W, 3)) * (0.6 + 0.6 * noise(H, W, 40, 4, 3))[..., None],
    1 - smooth(0.56, 0.62, d),
)
r = kar(r, np.broadcast_to(C(6, 5, 5), (H, W, 3)), 1 - smooth(0.26, 0.30, d))
duz(15, r, 0 * u)
# Oyunun pozlaması parlak: renkleri koyult, biraz doygunlaştır
A[..., :3] = np.clip(A[..., :3], 0, 1) ** 1.28 * 0.80
gri = A[..., :3].mean(axis=2, keepdims=True)
A[..., :3] = np.clip(gri + (A[..., :3] - gri) * 1.12, 0, 1)
cv2.imwrite(os.path.join(CIKTI, "simir_renk.png"), (np.clip(A[..., [2, 1, 0, 3]], 0, 1) * 255).astype(np.uint8))
g = cv2.GaussianBlur(N, (0, 0), 1.0)
gx = cv2.Sobel(g, cv2.CV_32F, 1, 0) * 2.2
gy = cv2.Sobel(g, cv2.CV_32F, 0, 1) * 2.2
nn = np.dstack([-gx, gy, np.ones_like(g)])
nn /= np.linalg.norm(nn, axis=2, keepdims=True)
cv2.imwrite(os.path.join(CIKTI, "simir_nor.png"), ((nn[..., ::-1] * 0.5 + 0.5) * 255).astype(np.uint8))
