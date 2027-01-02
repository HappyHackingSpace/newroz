"""
Sur dışındaki köylerin ve çoban obalarının modellerini kurar (#105): moloz bazalt ve kerpiç evler, ahır, kuru taş duvar,
kıl çadır, tezek, odun ve saman yığını, yalak, yayık, ocak.
Çıktı Kaynaklar/Modeller/koy/*.glb; oyuna Araclar/koy_kur.py aktarır, Source/Newroz/Koyler.cpp dizer.

  pip install numpy
  python Araclar/koy_modelleri.py

Ölçüler metre; x sağ, y yukarı, +z evin önü. Duvarlar elle örülmüştür: dümdüz yüz, keskin köşe yoktur. Evin altı eğimli
arazide boşta kalmasın diye duvarlar yerin yarım metre altına iner.
"""
import math
import os

import numpy as np

import yapi_parcalari as yp
from yapi_parcalari import Parca

yp.CIKTI = os.path.join(yp.KOK, "Kaynaklar", "Modeller", "koy")
yp.TEKRAR.update({"Moloz": 3.0, "Kil": 0.5, "Hasir": 0.45, "Saman": 1.3, "Tezek": 1.1})
TEMEL = -0.5


def gurultu(p, olcek, tohum):
    """Yumuşak 3 boyutlu gürültü, yaklaşık -1..1. Yalnız konuma bağlıdır: ortak köşeler birlikte kayar."""
    r = np.random.default_rng(tohum)
    t = np.zeros(len(p))
    for _ in range(7):
        k = r.normal(size=3)
        k *= r.uniform(0.6, 1.5) / np.linalg.norm(k) * 2 * np.pi / olcek
        t += np.sin(p @ k + r.uniform(0, 2 * np.pi))
    return t / 3.0


def dikdortgen(x0, z0, x1, z1):
    """Sol ön köşeden başlar: kenar 0 ön (+z), 1 sağ, 2 arka, 3 sol."""
    return [(x0, z1), (x1, z1), (x1, z0), (x0, z0)]


class Cevre:
    """Köşeleri yuvarlatılmış kapalı plan; duvarın dışı boyunca u metre."""

    def __init__(self, kose, r=0.16, adim=0.5, kes=()):
        k = np.asarray(kose, float)
        n = len(k)
        alan = sum(k[i][0] * k[(i + 1) % n][1] - k[(i + 1) % n][0] * k[i][1] for i in range(n))
        self.yon = -1 if alan > 0 else 1  # dışarısı, gidiş yönünün bu yanında
        nokta, normal, self.bas = [], [], []
        u = 0.0
        ic_bas = []
        for i in range(n):
            a, b = k[i], k[(i + 1) % n]
            e = (b - a) / np.linalg.norm(b - a)
            ic_bas.append((a, b, e))
        for i in range(n):
            a, b, e = ic_bas[i]
            e2 = ic_bas[(i + 1) % n][2]
            L = np.linalg.norm(b - a)
            self.bas.append((len(nokta), i))
            kesim = {r, L - r}
            for (kenar, s) in kes:
                if kenar == i:
                    kesim.add(s)
            sira = sorted(kesim)
            tam = [sira[0]]
            for p, q in zip(sira, sira[1:]):
                m = max(1, round((q - p) / adim))
                tam += [p + (q - p) * j / m for j in range(1, m + 1)]
            dis = np.array([e[1], -e[0]]) * -self.yon
            for s in tam:
                nokta.append(a + e * s)
                normal.append(dis)
                self.__dict__.setdefault("etiket", []).append((i, s))
            dis2 = np.array([e2[1], -e2[0]]) * -self.yon
            donus = e[0] * e2[1] - e[1] * e2[0]
            disbukey = donus * self.yon < 0
            o = b - e * r + e2 * r
            for j in range(1, 4):
                t = j / 4
                d = yp.birim(dis * (1 - t) + dis2 * t)
                nokta.append(o + d * r * (1 if disbukey else -1))
                normal.append(d)
                self.etiket.append((i, None))
        self.p, self.n = np.array(nokta), np.array(normal)
        if self.n.size and np.dot(self.n[0], self.p[0] - self.p.mean(0)) < 0 and n == 4:
            self.n = -self.n
        fark = np.linalg.norm(np.roll(self.p, -1, 0) - self.p, axis=1)
        self.u = np.r_[0, np.cumsum(fark)]


def yuzey(m, mal, P, U, F, golge, duz=False):
    """Köşeleri paylaşan ağ: normaller yüzlerden ortalanır."""
    P, F = np.asarray(P, float), np.asarray(F, int)
    a = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    N = np.zeros_like(P)
    for i in range(3):
        np.add.at(N, F[:, i], a)
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    m.ekle(mal, P, N, U, golge, F)


def govde(m, kose, H, tas, acik=(), tohum=1, salinim=0.05, ust="Kerpic"):
    """
    Duvarlar. tas: bu yüksekliğe kadar moloz, üstü kerpiç. acik: (kenar, orta, en, y0, y1, tür); orta kenarın başından metre.
    Kapı ve pencere duvarın içine gömülür, üstünde ahşap hatıl durur.
    """
    kes = [(k, o + s * en / 2) for k, o, en, _, _, _ in acik for s in (-1, 1)]
    c = Cevre(kose, kes=kes)
    n = len(c.p)
    y = {TEMEL, 0.0, min(tas, H), H} | {v for a in acik for v in a[3:5]}
    y = sorted(y)
    Y = [y[0]]
    for a, b in zip(y, y[1:]):
        k = max(1, round((b - a) / 0.55))
        Y += [a + (b - a) * j / k for j in range(1, k + 1)]
    Y = np.array(Y)
    X, H2 = np.meshgrid(np.r_[np.arange(n), 0], Y)
    taban = np.stack([c.p[X.ravel(), 0], H2.ravel(), c.p[X.ravel(), 1]], 1)
    dis = np.stack([c.n[X.ravel(), 0], np.zeros(X.size), c.n[X.ravel(), 1]], 1)
    sev = 0.10 * (1 - np.clip(taban[:, 1], 0, H) / H)[:, None]
    oynak = np.stack([gurultu(taban, 2.6, tohum), np.zeros(len(taban)), gurultu(taban, 2.6, tohum + 1)], 1) * salinim
    oynak += dis * (gurultu(taban, 0.9, tohum + 2) * salinim * 0.35)[:, None]
    P = taban + dis * sev + oynak
    U = np.stack([np.tile(c.u[: n + 1], len(Y)), -H2.ravel()], 1)
    yuk = taban[:, 1]
    golge = np.clip(0.55 + 0.45 * np.clip(yuk / 0.7, 0, 1), 0, 1) * np.clip(0.6 + 0.4 * (H - yuk) / 0.35, 0.6, 1)
    w = n + 1
    parca = {"Moloz": [], ust: []}
    for j in range(len(Y) - 1):
        for i in range(n):
            ki, s0 = c.etiket[i]
            _, s1 = c.etiket[(i + 1) % n] if c.etiket[(i + 1) % n][0] == ki else (ki, None)
            ym = (Y[j] + Y[j + 1]) / 2
            if s0 is not None and s1 is not None and any(k == ki and abs((s0 + s1) / 2 - o) < en / 2 and y0 < ym < y1 for k, o, en, y0, y1, _ in acik):
                continue
            a = j * w + i
            parca["Moloz" if ym < tas else ust] += [(a, a + 1, a + w + 1), (a, a + w + 1, a + w)]
    # Yüzlerin dışa bakması: ilk üçgenin normali dışarıyla karşılaştırılır
    for mal, F in parca.items():
        if not F:
            continue
        F = np.array(F)
        t = np.cross(P[F[0][1]] - P[F[0][0]], P[F[0][2]] - P[F[0][0]])
        if np.dot(t, dis[F[0][0]]) < 0:
            F = F[:, ::-1]
        kul, ters = np.unique(F, return_inverse=True)
        yuzey(m, mal, P[kul], U[kul] / yp.TEKRAR[mal], ters.reshape(-1, 3), golge[kul])
    kx = np.asarray(kose, float)
    for k, o, en, y0, y1, tur in acik:
        a, b = kx[k], kx[(k + 1) % len(kx)]
        e = (b - a) / np.linalg.norm(b - a)
        d = np.array([e[1], -e[0]])
        i = [q for q, (ki, s) in enumerate(c.etiket) if ki == k and s is not None and abs(s - o) < 1e-6 + en / 2 + 1e-6]
        d = c.n[i[0]]
        aciklik(m, a + e * o, e if d[0] * e[1] - d[1] * e[0] > 0 else -e, d, en, y0, y1, tur, "Moloz" if y0 < tas - 0.05 and y1 < tas + 0.4 else ust, tohum + int(o * 10))
    return c


def aciklik(m, orta, e, d, en, y0, y1, tur, mal, tohum):
    """Gömme kapı ya da pencere. e kenar boyunca sağa, d dışarı."""
    r = np.random.default_rng(tohum)
    Q = lambda s, y, z: np.array([orta[0] + e[0] * s + d[0] * z, y, orta[1] + e[1] * s + d[1] * z])
    yon = lambda s, z: np.array([e[0] * s + d[0] * z, 0, e[1] * s + d[1] * z])
    w, on, ar = en / 2, 0.16, -0.30
    for s in (-1, 1):
        m.yuz(mal, [Q(s * w, y0, on), Q(s * w, y1, on), Q(s * w, y1, ar), Q(s * w, y0, ar)], yon(-s, 0), (.8, .7, .25, .35))
    m.yuz(mal, [Q(-w, y1, on), Q(w, y1, on), Q(w, y1, ar), Q(-w, y1, ar)], (0, -1, 0), (.5, .5, .2, .2))
    m.yuz(mal, [Q(-w, y0, on), Q(w, y0, on), Q(w, y0, ar), Q(-w, y0, ar)], (0, 1, 0), (.9, .9, .4, .4))

    def tahta(s0, s1, a, b, z0, z1, golge=1.0, damar=(0, 1, 0), mal="Ahsap"):
        kay = r.random(2)
        for f, n, g in (([(s0, a, z1), (s1, a, z1), (s1, b, z1), (s0, b, z1)], yon(0, 1), golge),
                        ([(s0, a, z0), (s0, a, z1), (s0, b, z1), (s0, b, z0)], yon(-1, 0), golge * .6), ([(s1, a, z0), (s1, a, z1), (s1, b, z1), (s1, b, z0)], yon(1, 0), golge * .6),
                        ([(s0, b, z0), (s1, b, z0), (s1, b, z1), (s0, b, z1)], (0, 1, 0), golge), ([(s0, a, z0), (s1, a, z0), (s1, a, z1), (s0, a, z1)], (0, -1, 0), golge * .5)):
            m.yuz(mal, [Q(*q) for q in f], n, g, damar if damar[1] else yon(1, 0), kay)
    # Hatıl: duvardan bir parmak taşan, uçları duvara giren kaba kiriş
    tahta(-w - 0.24, w + 0.22, y1 - 0.01, y1 + 0.13, 0.0, 0.19, .95, (1, 0, 0))
    if tur == "kapi":
        n = 5
        for i in range(n):
            s = -w + en * i / n
            tahta(s + .004, s + en / n - .004, y0 + .04, y1, ar + .04, ar + .09 + r.uniform(0, .012), r.uniform(.75, 1))
        for y in (y0 + .35, y1 - .4):
            tahta(-w + .03, w - .03, y, y + .11, ar + .09, ar + .125, .85, (1, 0, 0))
        m.cubuk("Demir", Q(w - .16, y0 + .95, ar + .10), Q(w - .16, y0 + 1.15, ar + .13), .014, 5)
        tahta(-w - .12, w + .1, y0 - .2, y0 + .07, -.28, .46, .95, (1, 0, 0), "Bazalt")  # eşik taşı
    else:
        m.yuz("Cam", [Q(-w, y0, ar), Q(w, y0, ar), Q(w, y1, ar), Q(-w, y1, ar)], yon(0, 1), .2)
        if tur == "kepenk":
            tahta(-w, -.01, y0 + .02, y1 - .02, ar + .05, ar + .085, .9)
            tahta(.01, w, y0 + .02, y1 - .02, ar + .03, ar + .065, .8)
        else:
            for s in np.linspace(-w, w, max(3, round(en / .14)) + 1)[1:-1]:
                m.cubuk("Ahsap", Q(s, y0, ar + .12), Q(s, y1, ar + .12), .016, 5, .8)


def kusak(m, mal, c, profil, H, tohum, golge, salinim=0.05):
    """Planın çevresinde dönen profil: (dışa taşma, y). Dam saçağı ve toprak kenarı bununla kurulur."""
    n = len(c.p)
    i = np.r_[np.arange(n), 0]
    P, U, G = [], [], []
    yol = np.r_[0, np.cumsum([math.dist(a, b) for a, b in zip(profil, profil[1:])])]
    for (t, y), g, v in zip(profil, golge, yol):
        q = np.stack([c.p[i, 0], np.full(n + 1, H), c.p[i, 1]], 1)
        o = np.stack([gurultu(q, 2.6, tohum), np.zeros(n + 1), gurultu(q, 2.6, tohum + 1)], 1) * salinim
        k = gurultu(q, 0.8, tohum + 5) * 0.03
        P.append(q + o + np.stack([c.n[i, 0] * (t + k), y - H + k * .7, c.n[i, 1] * (t + k)], 1))
        U.append(np.stack([c.u[: n + 1], np.full(n + 1, v)], 1) / yp.TEKRAR.get(mal, 1))
        G.append(np.full(n + 1, g))
    w, F = n + 1, []
    for j in range(len(profil) - 1):
        for k in range(n):
            a = j * w + k
            F += [(a, a + 1, a + w + 1), (a, a + w + 1, a + w)]
    P, F = np.concatenate(P), np.array(F)
    o = np.stack([c.n[0, 0], 0, c.n[0, 1]])
    orta = len(profil) // 2 - 1
    f = F[orta * 2 * n]
    if np.dot(np.cross(P[f[1]] - P[f[0]], P[f[2]] - P[f[0]]), o) < 0:
        F = F[:, ::-1]
    yuzey(m, mal, P, np.concatenate(U), F, np.concatenate(G))


def dam(m, kose, c, H, parcalar, tohum, mertek=(0, 2), salinim=0.05):
    """Toprak dam: duvarın üstünde mertek uçları, çalı katı, kenarı yuvarlanmış kalın toprak."""
    r = np.random.default_rng(tohum + 50)
    k = np.asarray(kose, float)
    for kenar in mertek:
        a, b = k[kenar], k[(kenar + 1) % len(k)]
        L = np.linalg.norm(b - a)
        e = (b - a) / L
        d = next(c.n[q] for q, (ki, s) in enumerate(c.etiket) if ki == kenar and s is not None)
        s = 0.3
        while s < L - 0.25:
            p = a + e * s
            y, rr, ucu = H - .07 + r.uniform(-.02, .02), r.uniform(.045, .07), r.uniform(.22, .42)
            m.cubuk("Ahsap", (p[0] - d[0] * .1, y, p[1] - d[1] * .1), (p[0] + d[0] * ucu + e[0] * r.uniform(-.04, .04), y + r.uniform(-.03, .03), p[1] + d[1] * ucu + e[1] * r.uniform(-.04, .04)), rr, 6, .8)
            s += r.uniform(.42, .62)
    kusak(m, "Saman", c, [(-.05, H + .01), (.13, H + .02), (.15, H + .045), (.13, H + .07), (.05, H + .08)], H, tohum, (.2, .3, .4, .4, .3), salinim)
    kusak(m, "Toprak", c, [(.10, H + .07), (.16, H + .12), (.14, H + .22), (.05, H + .29), (-.10, H + .30), (-.34, H + .24), (-.62, H + .10)], H, tohum, (.5, .85, .95, 1, 1, .95, .9), salinim)
    for x0, z0, x1, z1 in parcalar:
        en, boy = x1 - x0, z1 - z0
        # Ortası hafif bombeli; kenarı saçağın toprağının altına girer, arada boşluk kalmaz
        pay = lambda X, Z: np.clip(np.minimum(np.minimum(X - x0, x1 - X), np.minimum(Z - z0, z1 - Z)) - .28, 0, .3) / .3
        f = lambda X, Z: H + .12 + .105 * pay(X, Z) + .03 * np.sin(X * 1.1 + tohum) * np.cos(Z * 1.3) * pay(X, Z)
        m.ortu("Toprak", f, max(6, round(en / .55)), max(6, round(boy / .55)), x0 + .28, x1 - .28, z0 + .28, z1 - .28)


def baca(m, x, z, H, r=.2):
    m.torna("Kerpic", [(r * 1.25, H + .15), (r * 1.1, H + .4), (r, H + .78), (r * 1.1, H + .84), (r * .72, H + .87), (r * .66, H + .6)], (x, 0, z), 9, (.7, .95, 1, 1, .6, .1), 60)


def tas(m, mal, o, boy, r, n=7, golge=1.0):
    """Köşeli ama yuvarlanmış tek taş."""
    o, boy = np.asarray(o, float), np.asarray(boy, float) / 2
    a = r.uniform(0, 6.28)
    P, U, ust = [], [], 4
    for j in range(ust + 1):
        f = math.pi * j / ust
        for i in range(n + 1):
            t = 2 * math.pi * i / n
            d = np.array([math.sin(f) * math.cos(t), math.cos(f), math.sin(f) * math.sin(t)])
            P.append(np.sign(d) * np.abs(d) ** .62)
            U.append((t, f))
    P = np.array(P)
    P *= (1 + .16 * gurultu(P, 1.5, int(r.integers(1 << 30))))[:, None] * boy
    P = np.stack([P[:, 0] * math.cos(a) + P[:, 2] * math.sin(a), P[:, 1], -P[:, 0] * math.sin(a) + P[:, 2] * math.cos(a)], 1)
    w, F = n + 1, []
    for j in range(ust):
        for i in range(n):
            k = j * w + i
            F += ([] if j == 0 else [(k, k + 1, k + w + 1)]) + ([] if j == ust - 1 else [(k, k + w + 1, k + w)])
    yuzey(m, mal, P + o, np.array(U) * boy.max() / yp.TEKRAR.get(mal, 1) * .5 + r.random(2), F, np.clip(golge * (.65 + .35 * (P[:, 1] / boy[1] + 1) / 2 + .1), 0, 1))


# ---------------------------------------------------------------- evler
def ev_tek():
    """İki gözlü kerpiç ev: taban moloz bazalt, önü güneye bakar. 9,2 x 5,2."""
    m = Parca("KoyEvTek", 61)
    k, H = dikdortgen(-4.6, -2.6, 4.6, 2.6), 2.85
    c = govde(m, k, H, 0.9, ((0, 2.6, 1.05, 0, 1.95, "kapi"), (0, 6.6, 1.0, 0, 1.9, "kapi"), (0, 4.6, .5, 1.3, 1.8, "parmak"), (0, 8.2, .5, 1.25, 1.75, "kepenk"), (1, 2.6, .4, 1.5, 1.9, "parmak")), 61)
    dam(m, k, c, H, [(-4.6, -2.6, 4.6, 2.6)], 61)
    baca(m, -2.9, -1.7, H)
    return m


def ev_bazalt():
    """Moloz bazalt ev: L planlı, kısa kolun yanında dama çıkan taş merdiven. 10 x 8,2."""
    m = Parca("KoyEvBazalt", 63)
    k, H = [(-5, 0.6), (1.6, 0.6), (1.6, 4.1), (5, 4.1), (5, -4.1), (-5, -4.1)], 3.0
    c = govde(m, k, H, 9, ((0, 2.2, 1.1, 0, 2.0, "kapi"), (0, 4.6, .62, 1.1, 1.8, "kepenk"), (2, 1.7, .55, 1.2, 1.8, "parmak"), (3, 2.6, .45, 1.4, 1.9, "parmak"), (4, 5, .45, 1.5, 1.95, "parmak")), 63, .045)
    dam(m, k, c, H, [(-5, -4.1, 5, .6), (1.6, .0, 5, 4.1)], 63, (0, 2, 4), .045)
    baca(m, -3.4, -3.1, H)
    baca(m, 3.6, 2.6, H, .17)
    # Merdiven, soldaki kısa duvara yaslanır; basamaklar tek parça kaba taştır
    r = np.random.default_rng(5)
    for i in range(11):
        y = (i + 1) * (H + .2) / 11
        m.blok("Bazalt", (-5.95 + r.uniform(-.03, .03), TEMEL, .2 - i * .3), (-5.02, y, .2 - i * .3 - .31), .025)
    return m


def ev_iki():
    """Kerpiç ev: bir odası yüksek, önünde dal örtülü çardak. 10,4 x 5."""
    m = Parca("KoyEvIki", 67)
    k1, H1 = dikdortgen(-5.2, -2.5, 0.8, 2.3), 2.7
    k2, H2 = dikdortgen(0.9, -2.7, 5.2, 2.5), 3.7
    c1 = govde(m, k1, H1, .55, ((0, 1.5, .5, 1.25, 1.75, "parmak"), (0, 3.6, 1.0, 0, 1.9, "kapi"), (3, 2.4, .4, 1.5, 1.9, "parmak")), 67, .06)
    dam(m, k1, c1, H1, [(-5.2, -2.5, .8, 2.3)], 67, (0, 2), .06)
    c2 = govde(m, k2, H2, .55, ((0, 1.2, .95, 0, 1.9, "kapi"), (0, 3.1, .55, 1.3, 1.9, "kepenk"), (0, 2.2, .45, 2.75, 3.15, "parmak"), (1, 2.5, .45, 2.3, 2.75, "parmak")), 71, .055)
    dam(m, k2, c2, H2, [(.9, -2.7, 5.2, 2.5)], 71, (0, 2), .055)
    baca(m, 4.3, -1.8, H2)
    cardak(m, -4.9, 2.4, .4, 4.7, 2.3, 9)
    return m


def cardak(m, x0, z0, x1, z1, H, tohum):
    """Çatal direkler üstünde dal ve saz örtü."""
    r = np.random.default_rng(tohum)
    for x in np.linspace(x0 + .15, x1 - .15, 3):
        m.cubuk("Ahsap", (x, TEMEL, z1 - .2), (x + r.uniform(-.06, .06), H, z1 - .2 + r.uniform(-.05, .05)), .065, 7)
    for z in (z0 + .1, z1 - .2):
        m.cubuk("Ahsap", (x0 - .2, H + .03, z), (x1 + .2, H + .06, z), .055, 6, .8)
    for x in np.arange(x0, x1 + .1, .42):
        m.cubuk("Ahsap", (x + r.uniform(-.08, .08), H + .11, z0), (x + r.uniform(-.08, .08), H + .12, z1 + r.uniform(0, .25)), r.uniform(.025, .04), 5, .8)
    f = lambda X, Z: H + .19 + .05 * np.sin(X * 2.7 + 1) * np.cos(Z * 3.1) + .03 * np.sin(X * 7 + Z * 5)
    m.ortu("Saman", f, 10, 6, x0 - .15, x1 + .15, z0, z1 + .12, cift=True)
    for _ in range(46):
        x, z, a = r.uniform(x0, x1), r.uniform(z0 + .1, z1 + .1), r.uniform(-.5, .5)
        b = r.uniform(.35, .7)
        y = float(f(x, z))
        m.cubuk("Saman", (x - b * math.sin(a), y - .01, z - b * math.cos(a)), (x + b * math.sin(a), y + r.uniform(.01, .06), z + b * math.cos(a)), .012, 3)


def ahir():
    """Alçak moloz ahır, damında saman yığını. 8 x 5,6."""
    m = Parca("KoyAhir", 73)
    k, H = dikdortgen(-4, -2.8, 4, 2.8), 2.35
    c = govde(m, k, H, 9, ((0, 2.9, 1.5, 0, 1.8, "kapi"), (0, 5.9, .5, 1.2, 1.5, "parmak"), (1, 2.8, .45, 1.3, 1.6, "parmak"), (3, 2.8, .45, 1.3, 1.6, "parmak")), 73, .06)
    dam(m, k, c, H, [(-4, -2.8, 4, 2.8)], 73, (0, 2), .06)
    yigin(m, "Saman", 1.3, H + .2, -.6, 1.7, 1.25, 19)
    return m


def yigin(m, mal, x, y, z, r, h, tohum, n=18):
    """Yuvarlak tepeli yığın; saman ya da tezek."""
    P, U, G, K = [], [], [], 7
    for j in range(K + 1):
        t = j / K
        rr, yy = r * math.cos(t * math.pi / 2) ** .7, h * math.sin(t * math.pi / 2) ** .9
        for i in range(n + 1):
            a = 2 * math.pi * i / n
            P.append((rr * math.cos(a), yy, rr * math.sin(a)))
            U.append((a * r, yy * 1.3))
            G.append(.5 + .5 * min(1, t * 3))
    P = np.array(P)
    P[:, [0, 2]] *= (1 + .09 * gurultu(P, r * 1.1, tohum))[:, None]
    P[:, 1] *= 1 + .06 * gurultu(P, r, tohum + 1)
    w = n + 1
    F = [q for j in range(K) for i in range(n) for k in [j * w + i] for q in ([(k, k + w + 1, k + 1)] + ([(k, k + w, k + w + 1)] if j < K else []))]
    yuzey(m, mal, P + (x, y, z), np.array(U) / yp.TEKRAR[mal], F, G)


def saman_yigini():
    m = Parca("KoySaman", 75)
    yigin(m, "Saman", 0, -.1, 0, 1.9, 2.3, 75, 20)
    r = np.random.default_rng(4)
    for _ in range(60):
        a, b = r.uniform(0, 6.28), r.uniform(1.5, 2.5)
        d = r.uniform(0, 6.28)
        m.cubuk("Saman", (b * math.cos(a), .02, b * math.sin(a)), (b * math.cos(a) + .3 * math.cos(d), .05, b * math.sin(a) + .3 * math.sin(d)), .01, 3)
    m.cubuk("Ahsap", (0, 1.5, 0), (.06, 3.0, .03), .04, 6)
    return m


def tezek():
    """Kışlık yakacak: kurutulmuş tezek, kalıp kalıp örülmüş kümbet."""
    m = Parca("KoyTezek", 77)
    r = np.random.default_rng(77)
    yigin(m, "Tezek", 0, -.1, 0, 1.02, 1.62, 77, 14)
    for j in range(9):
        t = (j + .5) / 9
        rr, yy = 1.08 * math.cos(t * math.pi / 2) ** .7, 1.6 * math.sin(t * math.pi / 2) ** .9 - .08
        n = max(4, int(2 * math.pi * rr / .33))
        for i in range(n):
            a = 2 * math.pi * (i + .5 * (j % 2)) / n + r.uniform(-.05, .05)
            tas(m, "Tezek", (rr * math.cos(a), yy, rr * math.sin(a)), (r.uniform(.28, .36), r.uniform(.15, .2), r.uniform(.28, .36)), r, 5)
    return m


def odun():
    """Meşe odunu yığını. 2,2 x 1."""
    m = Parca("KoyOdun", 79)
    r = np.random.default_rng(79)
    y, j = .07, 0
    while y < .95:
        x = -1.05 + .1 * j
        while x < 1.05 - .1 * j:
            k = r.uniform(.05, .095)
            m.cubuk("Ahsap", (x, y, -.5 + r.uniform(-.1, .08)), (x + r.uniform(-.04, .04), y + r.uniform(-.02, .02), .5 + r.uniform(-.08, .12)), k, 7, r.uniform(.65, 1))
            x += k + .085
        y, j = y + .135, j + 1
    return m


def kuru_duvar():
    """Harçsız bazalt duvar parçası: 2 m, 1,15 m yüksek. Uç uca dizilir; her taş ayrıdır."""
    m = Parca("KoyKuruDuvar", 81)
    r = np.random.default_rng(81)
    # İçi dolgu: taşların arasından gün ışığı geçmesin
    m.blok("Moloz", (-1.02, TEMEL, -.17), (1.02, .92, .17), .03, golge=.35)
    y, sira = -.12, 0
    while y < .98:
        h = r.uniform(.17, .26) * (1 - .15 * y)
        for yan in (-1, 1):
            x = -1.0
            while x < .98:
                en = min(r.uniform(.22, .46), 1.06 - x)
                kal = .24 - .07 * max(y, 0)
                tas(m, "Moloz", (x + en / 2, y + h / 2, yan * (kal + r.uniform(-.02, .02))), (en * 1.1, h * 1.22, .30), r, 6, .9)
                x += en
        y += h * .93
        sira += 1
    x = -1.0
    while x < .95:
        en = r.uniform(.28, .5)
        tas(m, "Moloz", (x + en / 2, y + r.uniform(.0, .07), r.uniform(-.05, .05)), (en * 1.1, r.uniform(.16, .28), r.uniform(.4, .5)), r, 7)
        x += en
    return m


def yalak():
    """Tek parça bazalttan oyulmuş hayvan yalağı. 2,4 x 0,8."""
    m = Parca("KoyYalak", 83)
    for a, b in (((-1.2, -.2, .27), (1.2, .55, .42)), ((-1.2, -.2, -.42), (1.2, .55, -.27)), ((-1.2, -.2, -.3), (-1.0, .55, .3)), ((1.0, -.2, -.3), (1.2, .55, .3))):
        m.blok("Bazalt", a, b, .03)
    m.yuz("Su", [(-1.02, .44, -.29), (1.02, .44, -.29), (1.02, .44, .29), (-1.02, .44, .29)], (0, 1, 0))
    return m


# ---------------------------------------------------------------- oba
def kil_cadir():
    """Kara çadır: üstü keçi kılı, yanları kamış hasır (docs/HIKAYE.md, Köyler ve obalar). Üç orta direk, önü açık. 9 x 4,6."""
    m = Parca("KilCadir", 91)
    X, Zo, Za = 4.5, 2.3, -2.3
    direk = (-2.6, 0.0, 2.6)

    def f(x, z):
        x, z = np.asarray(x, float), np.asarray(z, float)
        sirt = 2.35 - .30 * np.sin(np.clip((x + 2.6) / 2.6, 0, 2) * np.pi) ** 2 - .38 * np.clip(np.abs(x) - 2.6, 0, 9) ** 1.25
        t = np.abs(z) / 2.3
        kenar = np.where(z > 0, 1.72, .98) - .14 * np.cos(x * 2 * np.pi / 2.25) ** 2 * t
        return sirt * (1 - t) + kenar * t - .22 * np.sin(np.pi * t) * (1 - .3 * np.cos(x * 2.4))
    m.ortu("Kil", f, 36, 16, -X, X, Za, Zo, golge=lambda a, b: np.full(a.shape, 1.0), cift=True)

    # Arka ve yan duvarlar kamış hasır; aralıklı yün bağlar koyu kuşak bırakır, etekleri taşla bastırılmıştır
    def perde(a, b, n):
        a, b = np.array(a, float), np.array(b, float)
        s = np.linspace(0, 1, n + 1)
        d = yp.birim(np.array([(b - a)[1], -(b - a)[0]]))
        P, U = [], []
        for v in np.linspace(0, 1, 9):
            for t in s:
                q = a + (b - a) * t
                u = float(f(q[0], q[1])) + .02
                dalga = .05 * math.sin(t * n * 1.9) * (1 - v) + .10 * (1 - v) ** 2
                P.append((q[0] + d[0] * dalga, -.06 + (u + .06) * v, q[1] + d[1] * dalga))
                U.append((t * np.linalg.norm(b - a) / .5, v * u / .5))
        w, F = n + 1, []
        for j in range(8):
            for i in range(n):
                k = j * w + i
                F += [(k, k + 1, k + w + 1), (k, k + w + 1, k + w)]
        F = np.array(F)
        g = np.repeat([.5, .9, .95, .45, .95, 1, .45, .9, .6], w)
        yuzey(m, "Hasir", P, U, F, g)
        yuzey(m, "Hasir", np.array(P) - np.array([d[0], 0, d[1]]) * .012, U, F[:, ::-1], g * .7)
    perde((X, Za), (-X, Za), 22)
    perde((-X, Za), (-X, Zo), 10)
    perde((X, Zo), (X, Za), 10)
    for x in direk:
        m.cubuk("Ahsap", (x, -.3, 0), (x, float(f(x, 0)) + .06, 0), .05, 7, .8)
        m.torna("Ahsap", [(.0, 0), (.17, .0), (.10, .07), (0, .10)], (x, float(f(x, 0)) - .03, 0), 8)
    for x in (-4.4, -2.2, 0, 2.2, 4.4):
        for z, b, y in ((Zo, 4.3, 1.72), (Za, -4.0, .98)):
            u = float(f(x, z))
            m.cubuk("Ahsap", (x, -.3, z), (x * 1.005, u + .07, z * 1.01), .032, 6, .9)
            uc = (x * 1.12, .02, b)
            m.cubuk("Bez", (x, u + .03, z), uc, .011, 4)
            m.cubuk("Ahsap", (uc[0] - .02, -.15, uc[2] - .03 * np.sign(b)), (uc[0] + .02, .22, uc[2] + .05 * np.sign(b)), .022, 5)
    for s in (-1, 1):
        u = float(f(s * X, 0))
        m.cubuk("Bez", (s * X, u, 0), (s * 6.6, .02, 0), .011, 4)
        m.cubuk("Ahsap", (s * 6.58, -.15, 0), (s * 6.66, .22, 0), .022, 5)
    # İçerisi: kilimler, arkada yatak yükü, çuvallar
    for x0, x1, z0, z1 in ((-3.9, -1.3, -1.5, 1.5), (-.9, 1.9, -1.3, 1.6)):
        m.ortu("Kilim", lambda a, b: .035 + .008 * np.sin(a * 5) * np.cos(b * 6), 6, 6, x0, x1, z0, z1)
        a = m.agi["Kilim"]
        q = a[0][-1]
        a[2][-1] = np.stack([(q[:, 0] - x0) / (x1 - x0), (q[:, 2] - z0) / (z1 - z0)], 1)
    for i, (w, h) in enumerate(((1.5, .2), (1.45, .17), (1.4, .18), (1.3, .15))):
        y = .1 + sum(q[1] for q in ((1.5, .2), (1.45, .17), (1.4, .18))[:i])
        m.blok("Bez" if i % 2 else "Kilim", (-2.6 - w / 2, y, -2.05), (-2.6 + w / 2, y + h, -1.45), .06)
    for x, z, h in ((2.7, -1.7, .72), (3.3, -1.75, .66), (3.0, -1.2, .6), (3.75, -1.4, .7)):
        m.torna("Bez", [(0, 0), (.24, 0), (.30, .1), (.29, h * .6), (.19, h * .86), (.07, h * .93), (.12, h), (0, h)], (x, 0, z), 10, (.4, .5, .8, 1, .9, .7, 1, 1), 70)
    r = np.random.default_rng(3)
    for x in np.linspace(-4.3, 4.3, 12):
        tas(m, "Moloz", (x, .05, Za - .22 + r.uniform(-.06, .06)), (r.uniform(.2, .36), .22, .26), r, 6)
    return m


def yayik():
    """Üç ayağa asılı deri yayık."""
    m = Parca("KoyYayik", 93)
    tepe = np.array([0, 1.75, 0])
    for a in (.3, 2.4, 4.5):
        d = np.array([math.cos(a), 0, math.sin(a)])
        m.cubuk("Ahsap", tuple(d * .85 + (0, -.1, 0)), tuple(tepe - d * .12 + (0, .12, 0)), .03, 6)
    n, K, P, U = 12, 9, [], []
    for j in range(K + 1):
        t = j / K
        rr = .2 * math.sin(math.pi * (.06 + .9 * t)) ** .6
        for i in range(n + 1):
            a = 2 * math.pi * i / n
            P.append((-.5 + t, .88 + rr * math.cos(a) - .05 * math.sin(math.pi * t), rr * math.sin(a) * .9))
            U.append((t * 2, i / n * 2))
    w = n + 1
    F = np.array([q for j in range(K) for i in range(n) for k in [j * w + i] for q in ((k, k + 1, k + w + 1), (k, k + w + 1, k + w))])
    P = np.array(P)
    f = F[K * n]
    if np.cross(P[f[1]] - P[f[0]], P[f[2]] - P[f[0]]) @ (P[f[0]] - (P[f[0]][0], .85, 0)) < 0:
        F = F[:, ::-1]
    yuzey(m, "Tezek", P, U, F, np.full(len(P), .9))
    for x in (-.42, .42):
        m.cubuk("Bez", (x, .95, 0), (0, 1.74, 0), .012, 4)
    return m


def ocak():
    """Taş çevrili oba ocağı, üstünde saç ayağı ve kazan; yanında bakır güğüm."""
    m = Parca("KoyOcak", 95)
    r = np.random.default_rng(95)
    for i in range(9):
        a = 2 * math.pi * i / 9
        tas(m, "Moloz", (.55 * math.cos(a), .06, .55 * math.sin(a)), (.3, .24, .24), r, 6)
    m.torna("Cam", [(.5, .02), (.25, .05), (0, .06)], n=10, golge=(.3, .2, .2))
    for i in range(7):
        a = r.uniform(0, 6.28)
        m.cubuk("Ahsap", (.42 * math.cos(a), .05, .42 * math.sin(a)), (-.1 * math.cos(a), .14, -.1 * math.sin(a)), .03, 5, .25)
    for a in (.5, 2.6, 4.7):
        m.cubuk("Demir", (.36 * math.cos(a), 0, .36 * math.sin(a)), (.26 * math.cos(a), .42, .26 * math.sin(a)), .014, 5)
    m.torna("Demir", [(0, .40), (.2, .40), (.31, .46), (.35, .58), (.34, .70), (.37, .72), (.35, .73), (.31, .70), (.3, .6), (0, .5)], n=18, golge=(.5, .5, .6, .7, .8, 1, 1, .6, .4, .3))
    gugum = [(0, 0), (.10, 0), (.14, .08), (.15, .17), (.11, .27), (.055, .34), (.05, .40), (.075, .43), (.05, .43), (0, .41)]
    m.torna("Bakir", gugum, (.95, 0, .25), 14, None, 50)
    return m


def kuyu():
    """Köyün ve obanın su kuyusu: kaba taş bilezik, çatal direkte makara kirişi, kova."""
    m = Parca("KoyKuyu", 97)
    r = np.random.default_rng(97)
    for y, n, k in ((.02, 11, .95), (.27, 10, .9), (.50, 11, .88)):
        for i in range(n):
            a = 2 * math.pi * (i + .5 * (y > .1)) / n
            tas(m, "Moloz", (k * math.cos(a), y + .08, k * math.sin(a)), (.5, .32, .46), r, 7)
    m.torna("Cam", [(.72, .36), (0, .36)], n=12, golge=(.3, .15))
    for s in (-1, 1):
        m.cubuk("Ahsap", (s * 1.15, -.4, 0), (s * 1.08, 1.75, 0), .07, 7)
        m.cubuk("Ahsap", (s * 1.09, 1.6, 0), (s * 1.22, 1.95, .03), .045, 6)
    m.cubuk("Ahsap", (-1.35, 1.78, 0), (1.35, 1.80, 0), .06, 7)
    m.cubuk("Bez", (.1, 1.78, .05), (.14, .62, .05), .012, 4)
    m.torna("Ahsap", [(0, 0), (.13, 0), (.16, .3), (.145, .3), (.12, .05), (0, .05)], (.55, .72, .62), 10, (.5, .6, 1, .9, .4, .3))
    return m


PARCALAR = (ev_tek, ev_bazalt, ev_iki, ahir, saman_yigini, tezek, odun, kuru_duvar, yalak, kil_cadir, yayik, ocak, kuyu)

if __name__ == "__main__":
    os.makedirs(yp.CIKTI, exist_ok=True)
    for islev in PARCALAR:
        islev().yaz()
