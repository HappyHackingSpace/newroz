"""
Takı ve aksesuarları kurar (#91, docs/KIYAFETLER.md):
  aksesuar_erkek.glb, aksesuar_kadin.glb   giyilenler: kıyafet parçaları gibi halkın iskeletine bağlı
  aksesuar_elde.glb                        elde taşınanlar: baston, çoban değneği, tespihin tanesi, imamesi ve püskülü, demirci çekici
  aksesuar/*.png                           telkari, hasır, kilim ve ahşap dokuları

  pip install numpy opencv-python-headless
  python Araclar/aksesuar_parcalari.py [doku erkek kadin elde]

Renkler Veri/kiyafetler.json'dan gelir: ilki gümüş ya da altın, ikincisi kuytularda kararan yer, üçüncüsü taş.
Unreal'a aktarmak için: Araclar/aksesuar_aktar.py
"""
import os
import sys

import cv2
import numpy as np

import kiyafet_parcalari as kp
from hikaye_karakterleri import KOK, X, Y, Z, Beden, kure, oval
from karakter_parcalari import TAU, Yuzey, ag_yumusat, ara, birim, gurultu, isin, izgara, izgara_uv, normaller, supur, yol, yumusak
from kiyafet_parcalari import KB, YAKA_K, Giysiler, _maske, _xy, _yumusat, _yuzey_dokusu, bas_boyun_ag, etek_ag, etek_yaricapi, giydir, halka, orgu
from kol_ekle import glb_yaz

kp.BOY.update({"Telkari": 0.046, "Metal": 0.05, "Hasir": 0.016, "Tas": 0.05, "Kilim": 0.30, "Ahsap": 0.12, "Demir": 0.14})


# ---------------------------------------------------------------- dokular

def _telkari(b=1024):
    """Burma telden kıvrımlar, aralarında güverse taneleri. Yükseklik ve boş kalan zemin."""
    x, y = _xy(b, 4)
    u, w = x % 1 - 0.5, y % 1 - 0.5
    r, a = np.hypot(u, w), np.arctan2(w, u)
    yuk = np.zeros((b, b), np.float32)

    def tel(uzak, en):
        nonlocal yuk
        yuk = np.maximum(yuk, np.sqrt(np.clip(1 - (uzak / en) ** 2, 0, 1)))

    tel(np.abs(r - 0.44), 0.028)
    tel(np.abs(r - 0.385), 0.018)
    # Sekiz yapraklı çiçek ve yapraklarının içindeki kıvrım
    for k in range(8):
        q = k * TAU / 8
        p, s = u * np.cos(q) + w * np.sin(q) - 0.235, -u * np.sin(q) + w * np.cos(q)
        tel(np.abs(np.hypot(p / 1.35, s) - 0.082) * 1.1, 0.020)
        tel(np.hypot(p - 0.02, s), 0.034)
    tel(r, 0.085)
    # Köşelerde küçük halkalar
    u2, w2 = (x + 0.5) % 1 - 0.5, (y + 0.5) % 1 - 0.5
    r2 = np.hypot(u2, w2)
    tel(np.abs(r2 - 0.19), 0.022)
    tel(np.abs(r2 - 0.11), 0.018)
    tel(r2, 0.048)
    burgu = 0.86 + 0.14 * np.sin((x + y) * 190)
    return cv2.GaussianBlur(yuk * burgu, (0, 0), 1.1)


def desen_telkari(b=1024):
    yuk = _telkari(b)
    return _maske(0.45 + 0.35 * yuk, yumusak(0.50, 0.12, yuk), np.zeros((b, b)))


def _hasir(b=512):
    """İç içe geçen tellerden sık örgü: yan yana V'ler, aralarında ince kanal."""
    x, y = _xy(b, 4)
    u = np.abs((x % 1) - 0.5) * 2
    f = (y * 2 + u * 0.75) % 1
    yuk = np.sqrt(np.clip(1 - ((f - 0.5) / 0.47) ** 2, 0, 1)) * (0.45 + 0.55 * np.sqrt(np.clip(1 - np.abs(2 * u - 1) ** 3, 0, 1)))
    return cv2.GaussianBlur(yuk.astype(np.float32), (0, 0), 1.0)


def desen_hasir(b=512):
    yuk = _hasir(b)
    return _maske(0.50 + 0.25 * yuk, yumusak(0.34, 0.05, yuk), np.zeros((b, b)))


def _basamak(x, y, k):
    return np.floor(x * k) / k, np.floor(y * k) / k


def desen_kilim(b=1024):
    """Cicim heybe yüzü: basamaklı baklavalar, içlerinde çengeller, aralarında dişli sular."""
    x, y = _xy(b)
    x, y = _basamak(x, y, 128)
    u, w = (x * 3) % 1 - 0.5 + 1 / 256, (y * 2) % 1
    v = (w - 0.40) * 1.5
    d = np.abs(u) + np.abs(v)
    bir = (np.abs(d - 0.43) < 0.045) | (d < 0.11)
    iki = (np.abs(d - 0.31) < 0.040) | ((np.abs(u) < 0.03) & (d < 0.25)) | ((np.abs(v) < 0.03) & (d < 0.25))
    kose = np.abs(np.abs(u) - 0.5) + np.abs(v)
    iki |= (kose > 0.13) & (kose < 0.20) & (w < 0.80)
    bir |= kose < 0.07
    su = w - 0.90
    dis = np.abs(((x * 12) % 1) - 0.5) * 2
    bir |= (np.abs(su) < 0.065) & (su < 0.045 - dis * 0.07)
    iki |= (np.abs(su) < 0.065) & (su > 0.050 - dis * 0.07)
    cizgi = np.abs(np.abs(su) - 0.085) < 0.012
    return _maske(gurultu(b, b / 4, 41, 4), _yumusat((bir | cizgi) & ~iki, 1.0), _yumusat(iki, 1.0))


def desen_ahsap(b=512):
    """Uzunlamasına damar, birkaç budak ve elde parlamış koyu yerler."""
    x, y = _xy(b)
    e = gurultu(b, b / 3, 43, 3)
    damar = 0.5 + 0.5 * np.sin((x * 11 + 0.45 * e + 0.25 * np.sin(y * TAU)) * TAU)
    ince = cv2.resize(gurultu(b, 6, 44, 2), (b, b * 6), interpolation=cv2.INTER_LINEAR)[:b]
    return _maske(0.35 + 0.30 * ince + 0.25 * damar, np.clip(damar ** 4 * 0.7 + (e > 0.72) * 0.3, 0, 1), np.zeros((b, b)))


def doku_kilim(b=512):
    """Atkı yüzlü dokuma: üst üste binen yatık iplikler."""
    x, y = _xy(b, 24)
    f = (y * 2 + 0.5 * (np.floor(x) % 2)) % 1
    yuk = np.sqrt(np.clip(1 - ((f - 0.5) / 0.5) ** 2, 0, 1)) * (0.55 + 0.45 * np.abs(np.sin(np.pi * x)))
    return _yuzey_dokusu(cv2.GaussianBlur((yuk + 0.25 * gurultu(b, 7, 45, 2)).astype(np.float32), (0, 0), 0.8), 1.3)


def _demir(b=512):
    """Dövme demirin yüzeyi: çekiç izleri, tufal lekeleri, çizikler."""
    iz = gurultu(b, b / 9, 46, 2)
    leke = yumusak(0.50, 0.68, gurultu(b, b / 5, 47, 5))
    e, cizik = np.random.default_rng(48), np.zeros((b, b), np.float32)
    for _ in range(260):
        x, y, a, u = e.integers(0, b), e.integers(0, b), e.normal(0.5, 0.5), e.integers(b // 60, b // 10)
        cv2.line(cizik, (int(x), int(y)), (int(x + np.cos(a) * u), int(y + np.sin(a) * u)), float(e.uniform(0.2, 1)), 1, cv2.LINE_AA)
    return iz, leke, cizik


def desen_demir(b=512):
    iz, leke, cizik = _demir(b)
    return _maske(0.25 + 0.5 * iz, leke * 0.85, np.clip(cizik * 0.55 * (1 - leke), 0, 1))


def doku_demir(b=512):
    iz, leke, cizik = _demir(b)
    return _yuzey_dokusu(cv2.GaussianBlur((iz * 2.4 + 0.25 * leke + 0.10 * gurultu(b, 6, 49, 2) - 0.12 * cizik).astype(np.float32), (0, 0), 0.7), 1.6)


def doku_ahsap(b=512):
    d = desen_ahsap(b)
    return _yuzey_dokusu((d[..., 0] - 0.35 * d[..., 1]).astype(np.float32), 1.6)


DOKULAR = {"Desen_Telkari": desen_telkari, "Desen_Hasir": desen_hasir, "Desen_Kilim": desen_kilim, "Desen_Ahsap": desen_ahsap, "Desen_Demir": desen_demir,
           "Yuzey_Telkari": lambda: _yuzey_dokusu(_telkari(), 6.0), "Yuzey_Hasir": lambda: _yuzey_dokusu(_hasir(), 4.0), "Yuzey_Kilim": doku_kilim, "Yuzey_Ahsap": doku_ahsap, "Yuzey_Demir": doku_demir}


def doku():
    klasor = os.path.join(KOK, "aksesuar")
    os.makedirs(klasor, exist_ok=True)
    for ad, islev in DOKULAR.items():
        d = np.asarray(islev(), np.float32)[..., ::-1]
        tamam, ham = cv2.imencode(".png", (np.clip(d, 0, 1) * 255 + 0.5).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])
        assert tamam
        ham.tofile(os.path.join(klasor, f"T_{ad}.png"))


# ---------------------------------------------------------------- kuyumcu işi: her biri tek kemikle sert duran küçük parçalar

def sert(m, v, f, uv, desen, w):
    v = np.asarray(v).reshape(-1, 3)
    m.ekle(v, f, np.asarray(uv).reshape(-1, 2), np.repeat(np.asarray(w).reshape(1, -1), len(v), 0), desen)


def eksenler(n, yukari):
    n = birim(np.asarray(n, float))
    x = birim(np.cross(yukari, n))
    return x, np.cross(n, x), n


def levha(m, c, n, yukari, kontur, desen, w, profil=((0, 0.0016), (0.7, 0.0012), (1.0, 0.0)), kalin=0.0012):
    """Kabartmalı plaka. kontur [k, 2]: kapalı çevre; profil: (merkezden çevreye oran, yükseklik)."""
    x, y, n = eksenler(n, yukari)
    kontur = np.vstack([kontur, kontur[:1]])
    hat = [(t, h) for t, h in profil] + [(1.0, profil[-1][1] - kalin), (0.0, -kalin)]
    d = np.stack([np.asarray(kontur) * t for t, _ in hat])
    p = np.asarray(c) + x * d[..., :1] + y * d[..., 1:] + n * np.array([h for _, h in hat])[:, None, None]
    sert(m, p, izgara(*p.shape[:2])[:, ::-1], d / kp.BOY[desen] + 0.5, desen, w)


def daire(r, k=24, dilim=0, guc=0.0):
    a = np.linspace(0, TAU, k, endpoint=False)
    return np.stack([np.sin(a), np.cos(a)], 1) * (r * (1 + guc * np.cos(a * dilim)))[:, None] if dilim else np.stack([np.sin(a), np.cos(a)], 1) * r


def dortgen(en, boy, kose=0.25, k=28):
    """Köşeleri yuvarlak dikdörtgen."""
    a = np.linspace(0, TAU, k, endpoint=False) + TAU / k / 2
    s, c = np.sin(a), np.cos(a)
    return np.stack([np.sign(s) * np.abs(s) ** (2 * kose) * en / 2, np.sign(c) * np.abs(c) ** (2 * kose) * boy / 2], 1)


def tane(m, c, r, desen, w, sik=(6, 9), olcek=(1, 1, 1)):
    v, f, uv = kure(c, r, *sik, olcek)
    sert(m, v, f, uv * 0.3, desen, w)


def cember(m, c, n, yukari, rx, ry, r, desen, w, k=14, kes=5, burgu=0.0):
    """Telden halka; burgu: iki telin birbirine dolanışı."""
    x, y, n = eksenler(n, yukari)
    a, b = np.linspace(0, TAU, k + 1)[:, None, None], np.linspace(0, TAU, kes + 1)[None, :, None]
    yon = x * np.sin(a) + y * np.cos(a)
    kal = r * (1 + burgu * np.cos(2 * b + a * round(TAU * max(rx, ry) / 0.008)))
    p = np.asarray(c) + x * np.sin(a) * rx + y * np.cos(a) * ry + (yon * np.cos(b) + n * np.sin(b)) * kal
    uv = np.stack(np.broadcast_arrays(a[..., 0] * max(rx, ry), b[..., 0] * r), -1) / kp.BOY[desen]
    sert(m, p, izgara(k + 1, kes + 1)[:, ::-1], uv, desen, w)


def zincir(m, hat, w, bak, boy=0.0075, r=0.0009, desen="Metal"):
    """Bir yatık bir dik baklalardan zincir. w: nokta -> ağırlık; bak: zincirin dayandığı yüzeyin dışa bakan yönü."""
    hat = np.asarray(hat, float)
    uz = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(hat, axis=0), axis=1))])
    n = max(1, int(round(uz[-1] / (boy * 0.74))))
    t = (np.arange(n) + 0.5) / n * uz[-1]
    c = np.stack([np.interp(t, uz, hat[:, e]) for e in range(3)], 1)
    yon = birim(np.stack([np.interp(t + 1e-3, uz, hat[:, e]) - np.interp(t - 1e-3, uz, hat[:, e]) for e in range(3)], 1))
    bak = np.broadcast_to(bak, hat.shape)
    dis = np.stack([np.interp(t, uz, bak[:, e]) for e in range(3)], 1)
    ag = w(c)
    for i in range(n):
        yan = birim(np.cross(yon[i], dis[i]))
        cember(m, c[i], birim(np.cross(yan, yon[i])) if i % 2 else yan, yon[i], boy * 0.30, boy * 0.5, r, desen, ag[i], 8, 4)


def yaprak(m, c, n, boy, w, desen="Metal"):
    """Ucu sivri, dövme pul; c asıldığı yer."""
    t = np.linspace(0, TAU, 12, endpoint=False)
    k = np.stack([np.sin(t) * boy * 0.27 * (1 + 0.25 * np.cos(t)), np.cos(t) * boy * 0.5], 1)
    levha(m, np.asarray(c) - Y * boy * 0.5, n, Y, k, desen, w, ((0, 0.0012), (0.55, 0.0005), (1, 0.0003)), 0.0006)


def sallanti(m, c, n, w, zincirli=0.012, pul=0.011, tas=False):
    """Kısa zincirin ucunda pul."""
    c = np.asarray(c, float)
    if zincirli:
        zincir(m, [c, c - Y * zincirli], lambda v: np.repeat(w.reshape(1, -1), len(v), 0), n, 0.0055, 0.0006)
    alt = c - Y * zincirli
    if tas:
        tane(m, alt - Y * 0.003, 0.0026, "Tas", w, (6, 9))
        alt = alt - Y * 0.0055
    yaprak(m, alt, n, pul, w)


def tas_yuvasi(m, c, n, r, w, yukari=Y):
    """Kaşı ve çevresindeki güverse taneleri."""
    x, y, n = eksenler(n, yukari)
    c = np.asarray(c, float)
    cember(m, c, n, yukari, r * 1.12, r * 1.12, r * 0.16, "Metal", w, 16, 5)
    v, f, uv = kure((0, 0, 0), 1.0, 7, 13)
    v = c + (x * v[:, :1] + y * v[:, 2:]) * r + n * np.maximum(v[:, 1:2], -0.1) * r * 0.55
    sert(m, v, f, uv, "Tas", w)
    for a in np.linspace(0, TAU, 12, endpoint=False):
        tane(m, c + (x * np.sin(a) + y * np.cos(a)) * r * 1.42, r * 0.19, "Metal", w, (4, 7))


def ortalama(w):
    return w.mean(0)


# ---------------------------------------------------------------- kadın

def fistan_yuzeyi(m, b):
    """Fistanın kumaşı, yakasından eteğine; takılar bunun üstüne oturur."""
    eski = m.parcalar
    m.parcalar = []
    t, _ = etek_yaricapi(b, 64)
    p = giydir(m, b, t, "Kadife", etek_ag(b), 0.0, YAKA_K, 4)
    m.parcalar = eski
    return Yuzey(p, t.acilar)


def yuzeyde(yz, a, y, ek):
    """Açı ve yükseklikten yüzey noktası ve normali."""
    a, y = np.broadcast_arrays(np.atleast_1d(np.asarray(a, float)), np.atleast_1d(np.asarray(y, float)))
    k = np.interp(a, yz.acilar, np.arange(len(yz.acilar)))
    s = []
    for kk, yy in zip(k, y):
        i = int(np.clip(round(kk), 0, yz.p.shape[1] - 1))
        kol = np.minimum.accumulate(yz.p[:, i, 1])
        s.append(np.interp(-yy, -kol, np.arange(len(kol))))
    return yz.yuzeyde(np.array(s), a, ek)


def gumus_kemer(m, b):
    """Kuşağın yerine takılan gümüş kemer: menteşeli telkari plakalar, önde yuvarlak göbekli toka ve sallantılar."""
    t, _ = etek_yaricapi(b, 64)
    t.r = cv2.GaussianBlur(np.hstack([t.r[:, :-1]] * 3).astype(np.float32), (0, 0), sigmaX=6, sigmaY=1.2)[:, 120:241].astype(float)
    ag = etek_ag(b)
    yer = lambda a, y, ek: t.yuzeyde((1.445 - np.asarray(y)) / 1.340 * 63, a, ek)[0]
    y0, yari = 1.068, 0.0215
    # Plakaların bindiği deri
    a = halka(121)[None]
    yy = np.array([y0 - yari, y0 - yari, y0, y0 + yari, y0 + yari])[:, None]
    p = yer(a * np.ones((5, 1)), yy * np.ones((1, 121)), np.array([[0.002], [0.007], [0.008], [0.007], [0.002]]))
    orgu(m, p, "Kosele", ag, adim=(1, 2))
    # Çevre boyunca eşit aralıklı plakalar; önde tokaya yer kalır
    ince = np.linspace(-np.pi, np.pi, 721)
    h = yer(ince, y0, 0.010)
    uz = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(h, axis=0), axis=1))])
    bas, son = 0.046, uz[-1] - 0.046
    adet = int(round((son - bas) / 0.0385))
    for i in range(adet):
        u = (np.interp(0, ince, uz) + bas + (son - bas) * (i + 0.5) / adet) % uz[-1]
        ac = np.interp(u, uz, ince)
        c, ust, alt = yer(np.array([ac] * 3), np.array([y0, y0 + yari, y0 - yari]), 0.0095)
        yan = birim(yer(np.array([ac + 0.05]), y0, 0.0095)[0] - yer(np.array([ac - 0.05]), y0, 0.0095)[0])
        yuk = birim(ust - alt)
        n = birim(np.cross(yan, yuk))
        w = ortalama(ag(np.stack([c, ust, alt])))
        en = (son - bas) / adet * 0.90
        levha(m, c, n, yuk, dortgen(en, 2 * yari, 0.16), "Telkari", w, ((0, 0.0030), (0.30, 0.0027), (0.62, 0.0014), (0.84, 0.0012), (0.90, 0.0026), (0.97, 0.0026), (1.0, 0.0006)))
        x = birim(np.cross(yuk, n))
        tane(m, c + n * 0.0026, 0.0040, "Metal", w, (6, 11), (1, 1, 1))
        for q in np.linspace(0, TAU, 10, endpoint=False):
            tane(m, c + n * 0.0026 + (x * np.sin(q) + yuk * np.cos(q)) * 0.0066, 0.0011, "Metal", w, (4, 6))
        # Menteşe
        for s in (-0.55, 0.0, 0.55):
            tane(m, c + yan * (son - bas) / adet * 0.5 + yuk * yari * s + n * 0.0006, 0.0021, "Metal", w, (5, 7), (1, 1.6, 1))
    # Toka
    c, ust, alt = yer(np.array([0.0] * 3), np.array([y0, y0 + yari, y0 - yari]), 0.0125)
    yuk, w = birim(ust - alt), ortalama(ag(np.stack([c, ust, alt])))
    n = birim(np.cross(X, yuk))
    for s in (1, -1):
        q = np.linspace(0, TAU, 28, endpoint=False)
        badem = np.stack([np.sin(q) * 0.030 * (1 + 0.16 * np.cos(2 * q)), np.cos(q) * 0.0255 * (1 - 0.35 * s * np.sin(q))], 1)
        levha(m, c + X * s * 0.034 - n * (0.0034), birim(n + X * s * 0.22), yuk, badem, "Telkari", w, ((0, 0.0050), (0.45, 0.0040), (0.80, 0.0014), (0.88, 0.0028), (0.96, 0.0028), (1, 0.0004)))
        tas_yuvasi(m, c + X * s * 0.040 - n * 0.0005, birim(n + X * s * 0.22), 0.0046, w)
    levha(m, c, n, yuk, daire(0.0315, 40, 12, 0.035), "Telkari", w, ((0, 0.0075), (0.30, 0.0070), (0.34, 0.0044), (0.76, 0.0030), (0.84, 0.0046), (0.93, 0.0046), (1, 0.0014)))
    tas_yuvasi(m, c + n * 0.0072, n, 0.0078, w)
    for q in np.linspace(0, TAU, 20, endpoint=False):
        tane(m, c + n * 0.0036 + (X * np.sin(q) + yuk * np.cos(q)) * 0.0185, 0.0017, "Metal", w, (5, 7))
    for i, q in enumerate(np.linspace(-0.95, 0.95, 7)):
        k = c + n * 0.0030 + X * np.sin(q) * 0.030 - yuk * np.cos(q) * 0.030
        sallanti(m, k, n, w, 0.016 + 0.010 * np.cos(q * 1.4), 0.013)


def gerdanlik(m, b):
    """Hamail: zincirde silindir muska mahfazası, ortasından sarkan üçgen muska ve pullar.

    Ölçüler Diyarbakır Arkeoloji Müzesi'ndeki örneklerden: silindir 12-16 cm, çapı 2 cm; üçgen 4,5 cm."""
    yz, ag = fistan_yuzeyi(m, b), etek_ag(b)
    yari, kalin, y0 = 0.058, 0.0098, 1.318
    # Silindir göğsün en önde duran yerine yaslanır
    a = np.linspace(-0.62, 0.62, 41)
    on, _ = yuzeyde(yz, a, y0, 0.0)
    z = on[np.abs(on[:, 0]) < yari, 2].max() + kalin + 0.003
    c = np.array([0.0, y0, z])
    w = ortalama(ag(np.array([c, c + X * 0.05, c - X * 0.05])))
    hat = np.linspace(-yari, yari, 15)
    prof = 1 + 0.10 * (np.abs(np.abs(np.linspace(-1, 1, 15)) - 0.80) < 0.09)
    v, f, uv, _ = supur(np.stack([hat, 0 * hat + y0, 0 * hat + z], 1), kalin * prof, 18)
    sert(m, v, f, np.stack([uv[:, 1], uv[:, 0] * TAU * kalin], 1) / kp.BOY["Telkari"], "Telkari", w)
    for s in (1, -1):
        for x_, r_ in ((yari, 0.0112), (yari * 0.80, 0.0114), (yari * 0.70, 0.0108)):
            cember(m, c + X * s * x_, X, Y, r_, r_, 0.0011, "Metal", w, 22, 5, 0.25)
        tane(m, c + X * s * (yari + 0.0035), 0.0062, "Metal", w, (8, 13), (0.9, 1, 1))
        for q in np.linspace(0, TAU, 8, endpoint=False):
            tane(m, c + X * s * (yari + 0.0022) + (Y * np.sin(q) + Z * np.cos(q)) * 0.0082, 0.0013, "Metal", w, (4, 6))
    for x_ in (-0.030, 0.030):
        tas_yuvasi(m, c + X * x_ + Z * kalin, Z, 0.0036, w)
    # Zincir: silindirin iki ucundan yakanın dibine, ensenin arkasından dolanır
    for s in (1, -1):
        bas = c + X * s * yari * 0.86 + Y * (kalin + 0.002)
        cember(m, bas, X, Y, 0.0030, 0.0030, 0.0008, "Metal", w, 12, 5)
        acilar = np.concatenate([np.linspace(0.68, 1.20, 12), np.linspace(1.25, np.pi, 22)])
        yuks = np.interp(acilar, [0.68, 0.95, 1.20, 1.5, 2.2, np.pi], [1.362, 1.415, 1.448, 1.458, 1.460, 1.462])
        h, n = yuzeyde(yz, s * acilar, yuks, 0.0045)
        h = np.concatenate([[bas + Y * 0.003], h])
        h = np.stack([np.convolve(np.pad(h[:, e], 2, mode="edge"), np.ones(5) / 5, "valid") for e in range(3)], 1)
        h[0] = bas + Y * 0.003
        n = np.concatenate([n[:1], n])
        d = yol(h, 120)
        nn = np.stack([np.interp(np.linspace(0, 1, 120), np.linspace(0, 1, len(n)), n[:, e]) for e in range(3)], 1)
        wz = ag(d)
        wz = np.stack([np.convolve(np.pad(wz[:, e], 6, mode="edge"), np.ones(13) / 13, "valid") for e in range(wz.shape[1])], 1)
        # Silindire yakın baklalar onunla birlikte durur
        t = yumusak(0, 18, np.arange(120))[:, None]
        wz = w * (1 - t) + wz * t
        uzak = lambda v, d=d, wz=wz: wz[np.argmin(np.linalg.norm(v[:, None] - d[None], axis=-1), 1)]
        zincir(m, d, uzak, nn, 0.0092, 0.00115)
        # Zincire dizili küçük kabaralar
        for i in (22, 38, 54):
            levha(m, d[i] + nn[i] * 0.0015, nn[i], birim(d[i + 2] - d[i - 2]), daire(0.0062, 20, 8, 0.10), "Telkari", wz[i], ((0, 0.0034), (0.35, 0.0030), (0.6, 0.0012), (1, 0.0004)))
            tane(m, d[i] + nn[i] * 0.0045, 0.0017, "Tas", wz[i], (5, 8))
    # Üçgen muska
    ust = c - Y * (kalin + 0.001)
    zincir(m, [ust, ust - Y * 0.012], lambda v: np.repeat(w[None], len(v), 0), Z, 0.0075, 0.0009)
    k = ust - Y * 0.034 - Z * 0.002
    kose = np.array([[0.0, 0.022], [0.0245, -0.0150], [-0.0245, -0.0150]])
    t = np.linspace(0, 1, 7)[:-1, None]
    levha(m, k, Z, Y, np.vstack([kose[i] * (1 - t) + kose[(i + 1) % 3] * t for i in range(3)]), "Telkari", w, ((0, 0.0040), (0.62, 0.0034), (0.78, 0.0022), (0.84, 0.0042), (0.95, 0.0042), (1, 0.0010)), 0.0030)
    tas_yuvasi(m, k + Z * 0.0036 - Y * 0.0025, Z, 0.0050, w)
    for x_ in np.linspace(-0.021, 0.021, 5):
        sallanti(m, k + np.array([x_, -0.0155, 0.001]), Z, w, 0.010, 0.012)
    for x_ in (-0.046, -0.038, 0.038, 0.046):
        sallanti(m, c + np.array([x_, -kalin, 0.0015]), Z, w, 0.012, 0.012, True)


def kupe(m, b):
    """Kulaktan sarkan gümüş kulaklık: kabara, hilal ve pullar."""
    w = m.ag(1, Head=1)[0]
    for s in (1, -1):
        c = np.array([s * 0.0800, 1.5990, -0.0680])
        n = birim(np.array([s, 0, 0.42]))
        x, _, _ = eksenler(n, Y)
        cember(m, c + Y * 0.0035, x, Y, 0.0055, 0.0062, 0.0007, "Metal", w, 16, 5)
        levha(m, c - Y * 0.0050, n, Y, daire(0.0062, 20, 10, 0.06), "Telkari", w, ((0, 0.0040), (0.4, 0.0034), (0.62, 0.0014), (1, 0.0006)))
        tane(m, c - Y * 0.0050 + n * 0.0042, 0.0022, "Tas", w, (6, 9))
        # Hilal
        q = np.linspace(-2.2, 2.2, 21)
        h = c - Y * 0.0215 + (x * np.sin(q)[:, None] - Y * np.cos(q)[:, None]) * 0.0095
        v, f, uv, _ = supur(h, 0.0004 + 0.0030 * np.cos(q / 2.2 * np.pi / 2) ** 0.8, 9, n, 0.62)
        sert(m, v, f, uv / kp.BOY["Telkari"] * [0.01, 1], "Telkari", w)
        for i in range(3, 18, 2):
            tane(m, h[i] + n * 0.0030, 0.0009, "Metal", w, (4, 6))
        zincir(m, [c - Y * 0.0105, c - Y * 0.0195], lambda v: np.repeat(w[None], len(v), 0), n, 0.0050, 0.0006)
        tane(m, c - Y * 0.0215, 0.0026, "Tas", w, (6, 9))
        for i, qq in enumerate((-1.0, -0.5, 0.0, 0.5, 1.0)):
            k = c - Y * 0.0215 + (x * np.sin(qq) - Y * np.cos(qq)) * 0.0118
            sallanti(m, k, n, w, 0.007 + 0.004 * np.cos(qq), 0.0095)


def alin_altini(m, b):
    """Yazmanın altından alna inen altın dizisi; ortasında taşlı göbek."""
    w = m.ag(1, Head=1)[0]
    d = lambda a, y, ek: oval(np.atleast_1d(a), np.atleast_1d(y), KB[0], KB[1], KB[2], ek)
    a = np.linspace(-1.28, 1.28, 60)
    y = 1.7015 - 0.030 * yumusak(0.45, 1.30, np.abs(a))
    hat = d(a, y, 0.0125)
    n = birim((hat - np.array([0, 0, KB[2]])) * [1, 0, 1])
    zincir(m, hat, lambda v: np.repeat(w[None], len(v), 0), n, 0.0062, 0.0007)
    for ac in np.linspace(-1.20, 1.20, 21):
        if abs(ac) < 0.06:
            continue
        yy = np.interp(ac, a, y)
        c = d(ac, yy - 0.0078, 0.0135)[0]
        e = birim((c - np.array([0, c[1], KB[2]])))
        e = birim(e + Y * 0.10)
        levha(m, c, e, Y, daire(0.0061, 18), "Metal", w, ((0, 0.0009), (0.55, 0.0008), (0.62, 0.0003), (0.86, 0.0003), (0.92, 0.0009), (1, 0.0006)), 0.0008)
        cember(m, c + Y * 0.0068, e, Y, 0.0014, 0.0014, 0.0004, "Metal", w, 8, 4)
    c = d(0.0, 1.6930, 0.0145)[0]
    levha(m, c, Z, Y, daire(0.0092, 24, 8, 0.08), "Telkari", w, ((0, 0.0030), (0.45, 0.0026), (0.66, 0.0010), (0.80, 0.0020), (0.94, 0.0020), (1, 0.0005)))
    tas_yuvasi(m, c + Z * 0.0026, Z, 0.0034, w)
    for x_ in (-0.0052, 0.0, 0.0052):
        sallanti(m, c + np.array([x_, -0.0082 + 0.15 * abs(x_), 0]), Z, w, 0.0055 if x_ else 0.008, 0.0085)


BILEK = (1.3965, -0.0520, 0.0325, 0.0400)  # kadının bileği: y, z, yarı yükseklik, yarı derinlik


def _bilek(a, ek):
    y, z, ry, rz = BILEK
    r = 1 / np.sqrt((np.cos(a) / (ry + ek)) ** 2 + (np.sin(a) / (rz + ek)) ** 2)
    return y + np.cos(a) * r, z + np.sin(a) * r


def bilek_agi(m, yan):
    e = "_l" if yan > 0 else "_r"
    return m.ag(1, **{"lowerarm" + e: 0.35, "hand" + e: 0.65})[0]


def hasir_bilezik(m, b):
    """Diyarbakır hasırı: telleri iç içe geçen sık örgü bant; üstünde gül biçimli marka, ucunda emniyet zinciri."""
    yan, w = 1, bilek_agi(m, 1)
    a = np.linspace(-np.pi, np.pi, 73)[:, None]
    en, x0 = 0.0105, 0.5760
    u = np.array([-1.0, -1.0, -0.94, -0.5, 0.0, 0.5, 0.94, 1.0, 1.0])[None]
    ek = np.array([0.0008, 0.0024, 0.0032, 0.0034, 0.0035, 0.0034, 0.0032, 0.0024, 0.0008])[None]
    yy, zz = _bilek(a, ek)
    p = np.stack([yan * (x0 + u * en) * np.ones_like(yy), yy, zz], -1)
    cev = round(TAU * 0.039 / kp.BOY["Hasir"])
    sert(m, p, izgara(73, 9), np.stack(np.broadcast_arrays(u * en / kp.BOY["Hasir"], a / TAU * cev), -1), "Hasir", w)
    for s in (1, -1):
        for d, r in ((1.02, 0.00105), (0.80, 0.0006)):
            t = np.linspace(-np.pi, np.pi, 49)
            ky, kz = _bilek(t, 0.0035)
            v, f, uv, _ = supur(np.stack([0 * t + yan * (x0 + s * en * d), ky, kz], 1), r, 6)
            sert(m, v, f, uv, "Metal", w)
    # Marka
    ky, kz = _bilek(np.array([0.35]), 0.0040)
    c = np.array([yan * x0, ky[0], kz[0]])
    n = birim(np.array([0, c[1] - BILEK[0], (c[2] - BILEK[1]) * 0.7]))
    levha(m, c, n, X, dortgen(0.0230, 0.0220, 0.14), "Metal", w, ((0, 0.0018), (0.80, 0.0016), (0.86, 0.0026), (0.96, 0.0026), (1, 0.0004)))
    for r, h, k in ((0.0088, 0.0026, 8), (0.0060, 0.0040, 6), (0.0034, 0.0052, 5)):
        levha(m, c + n * h * 0.5, n, X, daire(r, 32, k, 0.16), "Metal", w, ((0, 0.0010), (0.55, 0.0012), (0.85, 0.0018), (1, 0.0008)))
    tane(m, c + n * 0.0042, 0.0016, "Metal", w)
    # Emniyet zinciri
    t = np.linspace(0.62, 1.55, 12)
    ky, kz = _bilek(t, 0.0045 + 0.0050 * np.sin((t - 0.62) / 0.93 * np.pi))
    h = np.stack([0 * t + yan * (x0 + en * 1.1), ky, kz], 1)
    zincir(m, h, lambda v: np.repeat(w[None], len(v), 0), birim(h * [0, 1, 1] - np.array([0, BILEK[0], BILEK[1]])), 0.0050, 0.0006)


def burma_bilezik(m, b):
    """Sağ bilekte üç burma bilezik; biri başları taneli ve açık."""
    yan, w = -1, bilek_agi(m, -1)
    for i, x in enumerate((0.5690, 0.5765, 0.5840)):
        ek = (0.0042, 0.0050, 0.0044)[i]
        acik = 0.24 if i == 1 else 0.0
        t = np.linspace(-np.pi + acik, np.pi - acik, 97)
        for j in range(3 if i != 1 else 1):
            f_ = t * 24 + j * TAU / 3
            kal = 0.0011 if i != 1 else 0.0
            ky, kz = _bilek(t, ek + kal * np.cos(f_))
            h = np.stack([yan * (x + kal * np.sin(f_)) + 0.0010 * np.sin(t + i), ky, kz], 1)
            v, f, uv, _ = supur(h, 0.00125 if i != 1 else 0.0021 + 0.00035 * np.cos(t * 30), 7)
            sert(m, v, f, uv, "Metal", w)
        if acik:
            for q in (t[0], t[-1]):
                ky, kz = _bilek(np.array([q]), ek)
                tane(m, [yan * x, ky[0], kz[0]], 0.0042, "Telkari", w, (8, 12))


def kadin():
    m = Giysiler("halk_kadin.glb")
    b = Beden(m, ("Female_Peasant_Body",), ("Female_Peasant_Arms",), ("Female_Peasant_Legs",), ((0.7, -0.045), (0.95, -0.045), (1.1, -0.020), (1.25, -0.022), (1.40, -0.062), (1.50, -0.070)))
    for islev in (gumus_kemer, gerdanlik, kupe, alin_altini, hasir_bilezik, burma_bilezik):
        m.basla(islev.__name__)
        islev(m, b)
    return m


# ---------------------------------------------------------------- erkek

def heybe(m, b):
    """Sol omza atılmış iki gözlü kilim heybe: bir gözü önde, öbürü arkada."""
    n = 44
    ys = np.linspace(1.465, 0.78, n)
    t = b.govde(1.465, 0.78, n, 0.014, 97, en_cok=0.21)
    # Şapiğin eteği ve kuşağı heybenin altında kalır
    t.r = np.maximum(t.r, ara([(0.78, 0.222), (0.865, 0.214), (0.95, 0.196), (1.00, 0.182), (1.06, 0.182), (1.14, 0.172), (1.20, 0.125)], ys)[:, None] * (0.86 + 0.14 * np.abs(np.sin(t.acilar))[None]))
    t.r = cv2.GaussianBlur(np.hstack([t.r[:, :-1]] * 3).astype(np.float32), (0, 0), sigmaX=4, sigmaY=1.5)[:, 96:193].astype(float)
    gv, gf = np.vstack([b.v, b.kv]), np.vstack([b.f, b.kf + len(b.v)])

    def derinlik(x, y, on):
        """Gövdenin x'teki ön ya da arka yüzü."""
        s = (1.465 - y) / (1.465 - 0.78) * (n - 1)
        a = np.linspace(0, 1.5, 60) if on else np.linspace(np.pi, 1.6, 60)
        p, _ = t.yuzeyde(np.full(60, s), a, 0.0)
        return np.interp(x, p[:, 0], p[:, 2])

    k, x0, alt, agiz = 17, 0.118, 0.84, 1.14
    goz = 23  # bir gözün kapladığı sıra
    u = np.linspace(-1, 1, k)
    yy = np.concatenate([np.linspace(alt, agiz, goz), np.linspace(agiz, 1.38, 14)[1:]])
    sut = []
    for uu in u:
        x = lambda y: x0 + uu * (0.078 - 0.028 * yumusak(1.24, 1.44, y))
        on = [[x(y), y, derinlik(x(y), y, True)] for y in yy]
        ark = [[x(y), y, derinlik(x(y), y, False)] for y in yy[::-1]]
        # Omzun üstü: yukarıdan inen ışın gövdeye nerede değiyorsa
        xs = x(1.44)
        zler = np.linspace(on[-1][2] - 0.012, ark[0][2] + 0.012, 11)
        o = np.stack([np.full(11, xs), np.full(11, 1.25), zler], 1)
        h = np.nan_to_num(isin(o, np.tile(Y, (11, 1)), gv, gf), nan=0.13)
        ust = [[xs, max(1.40, 1.25 + hh + 0.016), z] for hh, z in zip(h, zler)]
        # Gözlerin sıraları yatay kalır, arası omzun üstünden eşit dağılır
        q = np.array(on + ust + ark)
        sut.append(np.concatenate([q[:goz - 1], yol(q[goz - 1:len(q) - goz + 1], 96 - 2 * goz + 2), q[len(q) - goz + 1:]]))
    p = np.stack(sut, 1)
    for _ in range(2):
        p = np.dstack([cv2.GaussianBlur(p[..., e].astype(np.float32), (0, 0), sigmaX=0.8, sigmaY=2.2, borderType=cv2.BORDER_REPLICATE) for e in range(3)]).astype(float)
    # Şapiğin kabarık göğsü ve sırtı heybeden taşmasın
    p += (kp.disina_it(b, p, 0.022) - p) * yumusak(1.14, 1.24, p[..., 1])[..., None]
    nn = normaller(p.reshape(-1, 3), izgara(96, k)).reshape(p.shape)
    nn = nn * np.sign((nn * (p - np.array([x0, 1.15, -0.02]))).sum())
    # Omuzda kat kat toplanır
    om = np.exp(-((np.arange(96) - 47.5) / 11.0) ** 2)[:, None]
    p = p + nn * (0.014 + om * (0.020 + 0.006 * np.sin(u * 11 + 0.8)[None]))[..., None]
    boy = np.concatenate([np.zeros((1, k)), np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=2), axis=0)])
    boy = np.minimum(boy, boy[-1:] - boy)  # iki göz de ağzından aynı desenle başlar
    w = ag_yumusat(b.ag(p.reshape(-1, 3)), 96, k, 8, False).reshape(96, k, -1)
    uv = np.stack(np.broadcast_arrays(u[None] * 0.078 + 0.05, boy), -1) / kp.BOY["Kilim"]
    orta = slice(goz - 2, 96 - goz + 2)
    orgu(m, p[orta], "Kilim", w[orta].reshape(-1, w.shape[-1]), 0.006, uv[orta].reshape(-1, 2))
    # Gözler: dolu, alta doğru şişen torbalar
    for on in (True, False):
        d = slice(0, goz) if on else slice(95, 95 - goz, -1)
        ic, nd, ww = p[d], nn[d], w[d]
        t_ = np.linspace(0, 1, goz)[:, None]
        sis = (np.sin(np.pi * np.clip(t_ * 0.93 + 0.07, 0, 1)) ** 0.55 * (1 - 0.35 * t_)) * np.clip(1 - np.abs(u[None]) ** 3.2, 0, 1) ** 0.6
        buruk = 0.0030 * np.sin(u[None] * 9 + 7 * t_) * np.sin(np.pi * t_) + 0.0022 * np.sin(t_ * 23 + 3 * u[None])
        dis = ic + nd * (0.004 + 0.056 * sis + buruk * sis)[..., None]
        dis[..., 1] -= 0.020 * (1 - t_) ** 2 * (1 - u[None] ** 2) + 0.0
        # Torba bütün durur, yalnız ağzı omuzla birlikte oynar
        sabit = ag_yumusat(ww.reshape(-1, ww.shape[-1]), goz, k, 1, False).reshape(goz, k, -1)
        ort = sabit[:14].reshape(-1, sabit.shape[-1]).mean(0)
        g = yumusak(0.55, 1.0, t_)[..., None]
        ww = ort * (1 - g) + sabit * g
        uu_ = np.stack(np.broadcast_arrays(u[None] * 0.078 + 0.05, t_ * 0.30 + 0.015), -1) / kp.BOY["Kilim"]
        for g_, ters in ((dis, False), (ic - nd * 0.002, True)):
            orgu(m, g_, "Kilim", ww.reshape(-1, ww.shape[-1]), 0, uu_.reshape(-1, 2))
        # Yan dikişler ve ağız biyesi
        for s in (0, k - 1):
            h = (dis[:, s] + ic[:, s]) / 2
            v, f, uv2, sr = supur(h, 0.0042, 7)
            m.ekle(v, f, uv2 / [1, 0.1], ww[:, s][sr], "Duz")
        h = dis[-1] + nd[-1] * 0.001
        v, f, uv2, sr = supur(h, 0.0046, 7)
        m.ekle(v, f, uv2 / [1, 0.1], ww[-1][sr], "Duz")
        # Ağzı kapatan ilikler
        for s in range(2, k - 2, 3):
            v, f, uv2, _ = supur([dis[-2, s] + nd[-2, s] * 0.002, dis[-3, s] + nd[-3, s] * 0.005, dis[-5, s] + nd[-5, s] * 0.003], 0.0026, 6)
            m.ekle(v, f, uv2 / [1, 0.1], np.repeat(ww[-3, s][None], len(v), 0), "Duz")
        # Alt kenarda püsküller
        h = dis[0] * 0.5 + ic[0] * 0.5
        for s in range(0, k, 2):
            c = h[s]
            renk = "Kilim" if s % 4 else "Duz"
            v, f, uv2, _ = supur([c, c - Y * 0.010, c - Y * 0.014, c - Y * 0.045], np.array([0.0028, 0.0058, 0.0042, 0.0068]), 9)
            m.ekle(v, f, uv2 / [1, 0.1], np.repeat(ww[0, s][None], len(v), 0), renk)


def erkek():
    m = Giysiler("halk_erkek.glb")
    b = Beden(m, ("Male_Peasant_Body",), ("Male_Peasant_Arms", "Male_Peasant_Body", "Skin_Arms"), ("Male_Peasant_Legs",))
    m.basla("heybe")
    heybe(m, b)
    return m


# ---------------------------------------------------------------- elde taşınanlar: ucu yerde, elin tuttuğu yer yukarıda

class Duran:
    """Kemiksiz parçalar; aynı geometri işlevlerini kullanabilsin diye Model'e benzer."""

    def __init__(self):
        self.giysi = {}

    def basla(self, ad):
        self.parcalar = self.giysi[ad] = []

    def ekle(self, v, f, uv, w, desen):
        self.parcalar.append((np.asarray(v, float), np.asarray(f), np.asarray(uv, float), desen))

    def yaz_giysiler(self, cikti):
        veri = bytearray()
        j = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [], "materials": [], "buffers": [{"byteLength": 0}], "bufferViews": [], "accessors": []}
        malzeme = {}

        def erisim(d, bilesen, tur, hedef, sinir=False, oran=False):
            veri.extend(b"\0" * (-len(veri) % 4))
            j["bufferViews"].append({"buffer": 0, "byteOffset": len(veri), "byteLength": d.nbytes, "target": hedef})
            veri.extend(d.tobytes())
            j["accessors"].append({"bufferView": len(j["bufferViews"]) - 1, "componentType": bilesen, "count": len(d), "type": tur,
                                   **({"min": d.min(0).tolist(), "max": d.max(0).tolist()} if sinir else {}), **({"normalized": True} if oran else {})})
            return len(j["accessors"]) - 1

        for ad, parcalar in self.giysi.items():
            ilkel, toplam = [], 0
            for desen in dict.fromkeys(p[3] for p in parcalar):
                ps = [p for p in parcalar if p[3] == desen]
                kay = np.concatenate([[0], np.cumsum([len(p[0]) for p in ps])])
                v, f, uv = np.vstack([p[0] for p in ps]), np.vstack([p[1] + k for p, k in zip(ps, kay)]), np.vstack([p[2] for p in ps])
                n = np.vstack([normaller(p[0], p[1]) for p in ps])
                g = np.concatenate([kp.golge(p[0], p[1]) for p in ps])
                renk = np.clip(np.stack([g / 1.12] * 3 + [np.ones_like(g)], 1) * 255 + 0.5, 0, 255).astype(np.uint8)
                if desen not in malzeme:
                    malzeme[desen] = len(malzeme)
                    j["materials"].append({"name": f"Kiyafet_{desen}", "doubleSided": True})
                ilkel.append({"attributes": {"POSITION": erisim(v.astype(np.float32), 5126, "VEC3", 34962, True), "NORMAL": erisim(n.astype(np.float32), 5126, "VEC3", 34962),
                                             "TEXCOORD_0": erisim(uv.astype(np.float32), 5126, "VEC2", 34962), "COLOR_0": erisim(renk, 5121, "VEC4", 34962, oran=True)},
                              "indices": erisim(f.reshape(-1, 1).astype(np.uint32), 5125, "SCALAR", 34963), "material": malzeme[desen]})
                toplam += len(f)
            j["meshes"].append({"name": ad, "primitives": ilkel})
            j["nodes"].append({"name": ad, "mesh": len(j["meshes"]) - 1})
            j["scenes"][0]["nodes"].append(len(j["nodes"]) - 1)
            print(f"{ad}: {toplam} üçgen")
        glb_yaz(cikti, j, veri)
        print(f"{os.path.basename(cikti)}: {os.path.getsize(cikti) / 1e6:.1f} MB")


def degnek_govdesi(m, hat, r, tohum, budak):
    """Elle yontulmuş dal: hafif eğri, yer yer budaklı."""
    hat = np.asarray(hat, float)
    n, e = len(hat), np.random.default_rng(tohum)
    s = np.linspace(0, 1, n)
    kal = np.broadcast_to(np.asarray(r, float), (n,)) * (1 + 0.03 * np.sin(s * 37 + tohum))
    v, f, uv, sr = supur(hat, kal, 12, Z)
    a = np.concatenate([np.tile(np.linspace(0, TAU, 13), n), [0, 0]])
    yon = np.nan_to_num(birim(v - hat[sr]))
    kabar = 0.0006 * np.sin(a * 3 + s[sr] * 20)
    for yer, ac in zip(e.uniform(0.15, 0.9, budak), e.uniform(0, TAU, budak)):
        kabar = kabar + 0.0042 * np.exp(-((s[sr] - yer) / 0.012) ** 2) * np.exp(-((np.angle(np.exp(1j * (a - ac)))) / 0.5) ** 2)
    m.ekle(v + yon * kabar[:, None], f, uv * [0.5, 1 / kp.BOY["Ahsap"]], None, "Ahsap")
    return hat, kal


def baston(m):
    """Sapı kıvrık baston, ucunda demir yüksük."""
    d = np.linspace(0, 1, 34)
    dik = np.stack([0.0025 * np.sin(d * 5), d * 0.84, 0.002 * np.sin(d * 7)], 1)
    q = np.linspace(0.12, np.pi * 1.02, 16)
    kivrim = np.stack([0 * q, 0.84 + np.sin(q) * 0.042, 0.042 - np.cos(q) * 0.042], 1)
    hat = yol(np.vstack([dik, kivrim]), 74)
    degnek_govdesi(m, hat, np.interp(np.linspace(0, 1, 74), [0, 0.6, 0.85, 0.97, 1], [0.0085, 0.0110, 0.0125, 0.0120, 0.0095]), 3, 2)
    sert(m, *supur([[0, -0.004, 0], [0, 0.030, 0]], [0.0095, 0.0105], 12)[:2], supur([[0, -0.004, 0], [0, 0.030, 0]], 0.01, 12)[2], "Metal", [0])


def coban_degnegi(m):
    """Uzun, budaklı çoban değneği; başı topuz gibi kalın, tutulan yeri deri sarılı."""
    d = np.linspace(0, 1, 80)
    hat = np.stack([0.011 * np.sin(d * 4.2) + 0.004 * np.sin(d * 13), d * 1.52, 0.008 * np.sin(d * 5.5 + 1)], 1)
    hat -= [0, 0, hat[0, 2]]
    _, r = degnek_govdesi(m, hat, np.interp(d, [0, 0.5, 0.88, 0.95, 0.985, 1], [0.0100, 0.0130, 0.0145, 0.0230, 0.0215, 0.0120]), 9, 7)
    # Deri sırım
    q = np.linspace(0, 1, 360)
    i = np.interp(0.56 + 0.13 * q, d, np.arange(80))
    c = np.stack([np.interp(i, np.arange(80), hat[:, e]) for e in range(3)], 1)
    a = q * TAU * 32
    v, f, uv, _ = supur(c + np.stack([np.sin(a), 0 * a, np.cos(a)], 1) * (np.interp(i, np.arange(80), r) + 0.0014)[:, None], 0.0032, 5)
    m.ekle(v, f, uv * [0.3, 5], None, "Kosele")


def tespih_parcalari(m):
    """Otuz üç tane oyunda ipe dizilir: tanesi, imamesi ve püskülü ayrı modeldir."""
    m.basla("tespih_tane")
    tane(m, (0, 0, 0), 0.0050, "Tas", [0], (8, 12), (1, 1.12, 1))
    m.basla("tespih_imame")
    s = np.linspace(0, 1, 18)
    r = np.interp(s, [0, 0.10, 0.18, 0.30, 0.62, 0.72, 0.80, 0.90, 1], [0.0028, 0.0042, 0.0030, 0.0046, 0.0032, 0.0024, 0.0042, 0.0034, 0.0016])
    v, f, uv, _ = supur(np.stack([0 * s, -s * 0.032, 0 * s], 1), r, 12, Z)
    sert(m, v, f, uv, "Tas", [0])
    v, f, uv, _ = supur([[0, -0.032, 0], [0, -0.037, 0]], [0.0034, 0.0034], 10, Z)
    sert(m, v, f, uv, "Metal", [0])
    e = np.random.default_rng(5)
    for i in range(22):
        a, c = e.uniform(0, TAU), np.sqrt(e.uniform(0, 1))
        yon = np.array([np.sin(a), 0, np.cos(a)]) * c
        u = e.uniform(0.036, 0.044)
        v, f, uv, _ = supur([yon * 0.0022 - Y * 0.036, yon * 0.0052 - Y * (0.037 + u * 0.35), yon * 0.0066 - Y * (0.037 + u)], [0.0008, 0.0009, 0.0006], 5, Z)
        sert(m, v, f, uv * [1, 30], "Duz", [0])


def cekic_basi(m):
    """Dövme çekiç başı: bir yanı pahlı düz yüz, öbür yanı sapa dik duran ağız; ortası sap deliğine doğru şişkin."""
    c = np.array([0, 0.47, 0])
    # Boy, yarı yükseklik, yarı en, köşenin yuvarlaklığı
    kesit = np.array([(-0.0980, 0.0000, 0.0000, 0.40), (-0.0980, 0.0200, 0.0200, 0.40), (-0.0975, 0.0325, 0.0325, 0.34), (-0.0935, 0.0372, 0.0372, 0.30), (-0.0900, 0.0382, 0.0382, 0.28), (-0.0680, 0.0382, 0.0382, 0.28),
                      (-0.0640, 0.0366, 0.0366, 0.30), (-0.0440, 0.0300, 0.0300, 0.34), (-0.0270, 0.0330, 0.0370, 0.30), (-0.0200, 0.0350, 0.0410, 0.28), (0.0200, 0.0350, 0.0410, 0.28), (0.0270, 0.0330, 0.0370, 0.30),
                      (0.0420, 0.0310, 0.0335, 0.30), (0.0620, 0.0240, 0.0345, 0.28), (0.0840, 0.0140, 0.0360, 0.26), (0.0990, 0.0080, 0.0365, 0.30), (0.1040, 0.0045, 0.0350, 0.36), (0.1052, 0.0000, 0.0330, 0.40)])
    s = np.linspace(0, len(kesit) - 1, 3 * (len(kesit) - 1) + 1)
    kesit = np.stack([np.interp(s, np.arange(len(kesit)), kesit[:, i]) for i in range(4)], 1)
    k = 36
    p = np.stack([np.column_stack([np.full(k + 1, x), np.vstack([q := dortgen(2, 2, r, k), q[:1]])[:, 1] * h, np.vstack([q, q[:1]])[:, 0] * e]) for x, h, e, r in kesit]) + c
    # Dövülmüş kenarlar tam düz değil
    r_ = 0.0006 * (np.sin(p[..., 0] * 190 + 2 * np.sin(p[..., 2] * 90)) + np.sin(p[..., 1] * 230 + p[..., 2] * 170))
    p = p + birim((p - c) * [0, 1, 1]) * r_[..., None] * (np.linalg.norm((p - c) * [0, 1, 1], axis=-1) > 0.005)[..., None]
    sert(m, p, izgara(*p.shape[:2]), izgara_uv(p, kp.BOY["Demir"]), "Demir", [0])
    # Sapın ucunda görünen kama
    v, f, uv = [np.array(q) for q in supur([[0, 0.515, -0.013], [0, 0.515, 0.013]], [0.0042, 0.0042], 4, Y)[:3]]
    sert(m, v + [0, 0.006, 0], f, uv, "Demir", [0])


def cekic_sapi(m):
    """Ağır demirci çekicinin sapı: tutulan yeri sıfır noktasında, başı ayrı model (cekic_basi)."""
    y = np.linspace(-0.115, 0.522, 60)
    hat = np.stack([0.0015 * np.sin(y * 9), y, 0.0012 * np.sin(y * 7 + 1)], 1)
    en = np.interp(y, [-0.115, -0.108, -0.085, -0.03, 0.06, 0.20, 0.40, 0.44, 0.522], [0.0105, 0.0165, 0.0185, 0.0160, 0.0172, 0.0150, 0.0165, 0.0185, 0.0190])
    v, f, uv, sr = supur(hat, en, 18, Z)
    # Sap yassıdır: vuruş yönünde geniş, yanlardan ince
    v = hat[sr] + (v - hat[sr]) * [1.18, 1, 0.86]
    sert(m, v, f, uv * [0.8, 1 / kp.BOY["Ahsap"]], "Ahsap", [0])
    # Elin altında deri sargı
    q = np.linspace(0, 1, 300)
    yy, a = -0.075 + 0.150 * q, q * TAU * 19
    e = np.interp(yy, y, en) + 0.0012
    v, f, uv, _ = supur(np.stack([np.sin(a) * e * 1.18, yy, np.cos(a) * e * 0.86], 1), 0.0040, 5)
    sert(m, v, f, uv * [0.3, 5], "Kosele", [0])


def elde():
    m = Duran()
    for islev in (baston, coban_degnegi):
        m.basla(islev.__name__)
        islev(m)
    tespih_parcalari(m)
    m.basla("demirci_cekici_sapi"); cekic_sapi(m)
    m.basla("demirci_cekici_basi"); cekic_basi(m)
    return m


if __name__ == "__main__":
    for is_ in sys.argv[1:] or ("doku", "erkek", "kadin", "elde"):
        if is_ == "doku":
            doku()
        else:
            globals()[is_]().yaz_giysiler(os.path.join(KOK, f"aksesuar_{is_}.glb"))
