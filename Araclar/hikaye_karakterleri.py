"""
Hikâyenin dört karakterini Kaynaklar/Modeller altındaki halk modellerinden kurar (#3):
  dehak.glb, dehak_yilani.glb, dew.glb, sahmaran.glb, sahmaran_kuyrugu.glb, deri_ustasi.glb

  pip install numpy opencv-python-headless
  python Araclar/hikaye_karakterleri.py [dehak dew sahmaran deri_ustasi]

Dehak'ın yılanları ve Şahmaran'ın kuyruğu kendi kemik zinciriyle ayrı dosyadadır; oyunda kodla oynatılırlar.
Unreal'a aktarmak için: Araclar/hikaye_aktar.py
"""
import os
import sys

import cv2
import numpy as np

import karakter_parcalari as kp
from karakter_parcalari import TAU, Model, Tup, Yuzey, ag_yumusat, ara, birim, boya, gurultu, izgara, izgara_uv, kalinlik, karis, normaller, sar, supur, yol, yumusak

KOK = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Kaynaklar", "Modeller")
X, Y, Z = np.eye(3)
KOLLAR = ("upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky")
HAREKETLER = ("Idle_Loop", "Walk_Loop", "Jog_Fwd_Loop", "Sprint_Loop", "Jump_Loop", "Sword_Attack", "Hit_Chest", "Death01", "Idle_Talking_Loop")


def duz(b, renk):
    return np.broadcast_to(renk, (b, b, 3)).astype(np.float32)


def hsv(goruntu, islev):
    """BGR(A) dokunun ton, doygunluk ve parlaklığını (0-1) değiştirir."""
    d = cv2.cvtColor(goruntu[..., :3].astype(np.float32) / 255, cv2.COLOR_BGR2HSV)
    d[..., 0] /= 360
    h, s, v = islev(d[..., 0], d[..., 1], d[..., 2])
    d = cv2.cvtColor(np.dstack([h * 360, np.clip(s, 0, 1), np.clip(v, 0, 1)]).astype(np.float32), cv2.COLOR_HSV2BGR)
    sonuc = goruntu.copy()
    sonuc[..., :3] = np.clip(d * 255, 0, 255).astype(np.uint8)
    return sonuc


class Beden:
    """Hazır gövdenin, üstüne giysi oturtulacak ölçüleri."""

    def __init__(self, m, govde, kol, bacak, z=((0.9, -0.005), (1.1, 0.0), (1.3, -0.02), (1.45, -0.045), (1.56, -0.03))):
        self.m, self.z = m, z
        self.v, self.f, self.w, _ = m.mesh(*govde)
        kolda = self.w[:, [i for i, a in enumerate(m.adlar) if a.startswith(KOLLAR)]].sum(1)
        self.gf = self.f[~((kolda > 0.5) & (np.abs(self.v[:, 0]) > 0.17))[self.f].any(1)]
        self.kv, self.kf, self.kw, _ = m.mesh(*kol)
        self.bv, self.bf, self.bw, _ = m.mesh(*bacak)

    def govde(self, ust, alt, sira, bosluk=0.012, aci=97, en_cok=0.235, **k):
        """Boyundan aşağı inen yatay halkalar; açı 0 önde, artı solda."""
        y = np.linspace(ust, alt, sira)
        orta = np.stack([0 * y, y, ara(self.z, y)], 1)
        v = np.vstack([self.v, self.bv])
        f = np.vstack([self.gf, self.bf + len(self.v)])
        return sar(self.m, orta, np.tile(X, (sira, 1)), np.tile(Z, (sira, 1)), v, f, bosluk, aci, en_cok=en_cok, **k)

    def kol(self, yan, bas, son, sira, bosluk=0.01, aci=49, **k):
        """Omuzdan bileğe halkalar; açı 0 yukarıda (Y), artı önde."""
        ek = "_l" if yan > 0 else "_r"
        x = np.linspace(bas, son, sira)
        eks = np.array([self.m.yer[a + ek] for a in ("clavicle", "upperarm", "lowerarm", "hand", "middle_01")])
        orta = np.stack([x * yan] + [np.interp(x, np.abs(eks[:, 0]), eks[:, i]) for i in (1, 2)], 1)
        t = sar(self.m, orta, np.tile(Z, (sira, 1)), np.tile(Y, (sira, 1)), self.kv, self.kf, bosluk, aci, **k)
        t.r = t.r * (0.72 + 0.28 * yumusak(bas, bas + 0.07, x))[:, None]  # omuz ağzı gövdenin kumaşına girer
        return t

    def ag(self, v, kollu=False):
        return self.m.yakin_ag(v, np.vstack([self.v, self.kv]) if kollu else self.v, np.vstack([self.w, self.kw]) if kollu else self.w)

    def etek_ag(self, v, bel=0.98, diz=0.5, bacak=0.85, baldir=0.0):
        """Kalçadan aşağı sarkan kumaş: belde kalça, aşağıda iki bacağın arasında paylaşılır."""
        m = self.m
        w = m.ag(len(v))
        in_ = yumusak(0, 1, (bel + 0.04 - v[:, 1]) / 0.30)
        sol = yumusak(-0.13, 0.13, v[:, 0])
        alt = baldir * yumusak(0, 1, (diz + 0.05 - v[:, 1]) / 0.35)
        w[:, m.k("pelvis")] = 1 - bacak * in_
        for ek, p in (("_l", sol), ("_r", 1 - sol)):
            w[:, m.k("thigh" + ek)] = bacak * in_ * p * (1 - alt)
            w[:, m.k("calf" + ek)] = bacak * in_ * p * alt
        return w


def kumas(m, beden, tup, malzeme, olcek=0.25, ek=0.0, ag=None, kivrim=None, tur=5, kapat=None, kalin=0.0, ustunde=None):
    """Tüpü malzemeyle döşeyip gövdeye bağlar."""
    if kivrim is not None:
        tup.r = tup.r + kivrim
    p = tup.nokta(ek)
    if kapat is not None:
        # Omuzun üstü: yaka halkasından ilk sıraya omuz eğimiyle inen sıralar
        y0, ax, az, z = kapat
        yaka = oval(tup.acilar, y0 + 0.010 * -np.cos(tup.acilar), ax, az, z)
        t = np.linspace(0, 1, 7)[:-1, None, None]
        ust = yaka[None] * (1 - t) + p[:1] * t
        ust[..., 1] += 0.010 * np.sin(np.pi * t[..., 0])
        p = np.concatenate([ust, p])
    if ustunde is not None:
        # Altındaki giysi kumaştan taşmasın: her nokta ona en yakın yüzeyin bu kadar dışına itilir
        gv, gn = beden.v, normaller(beden.v, beden.f)
        q = p.reshape(-1, 3)
        for _ in range(3):
            for i in range(0, len(q), 512):
                s = np.argpartition(np.linalg.norm(q[i:i + 512, None] - gv[None], axis=-1), 5, 1)[:, :5]
                ic = ((q[i:i + 512, None] - gv[s]) * gn[s]).sum(-1)
                q[i:i + 512] += (np.clip(ustunde - ic, 0, None)[..., None] * gn[s]).mean(1)
            q = np.dstack([cv2.GaussianBlur(q.reshape(p.shape)[..., e].astype(np.float32), (0, 0), 0.7, borderType=cv2.BORDER_REPLICATE) for e in range(3)]).reshape(-1, 3).astype(float)
        p = q.reshape(p.shape)
    n, k = p.shape[:2]
    v = p.reshape(-1, 3)
    w = beden.ag(v) if ag is None else ag(v)
    kapali = np.allclose(p[:, 0], p[:, -1], atol=1e-3)
    w = ag_yumusat(w, n, k, tur, kapali)
    uv = izgara_uv(p, olcek)
    if kalin:
        v, f, sr = kalinlik(v, n, k, kalin)
        m.ekle(v, f, uv[sr], w[sr], malzeme)
    else:
        m.ekle(v, izgara(n, k), uv, w, malzeme)
    return p


def etek_kivrimi(n, acilar, tohum, guc, sik=11):
    """Aşağı indikçe derinleşen kumaş kıvrımları."""
    r = np.random.default_rng(tohum)
    s = np.linspace(0, 1, n)[:, None]
    a = acilar[None]
    top = 0
    for i, k in enumerate((sik, sik + 5, 2 * sik + 1)):
        top = top + np.sin(a * k + r.uniform(0, TAU) + 1.2 * np.sin(s * 2 + i)) * (0.55, 0.3, 0.15)[i]
    return guc * yumusak(0, 1, s) * (np.abs(top) ** 0.8 * np.sign(top))


def serit(tup, s0, s1, a0, a1, n, k, ek):
    """Tüpün yüzeyinde bir dörtgen parça: köşeler ve ızgara boyu."""
    s, a = np.meshgrid(np.linspace(s0, s1, n), np.linspace(a0, a1, k), indexing="ij")
    p, yon = tup.yuzeyde(s, a, ek if np.ndim(ek) else np.full(s.shape, ek))
    return p, yon


def kemer(m, beden, tup, s, yari, malzeme, ek, kalin=0.008, aci=97, olcek=0.12, w=None):
    """Belde halka."""
    sira = np.linspace(s - yari, s + yari, 5)
    kabar = np.array([0, 1, 1, 1, 0])[:, None] * kalin
    p, _ = tup.yuzeyde(sira[:, None], np.linspace(-np.pi, np.pi, aci)[None], ek + kabar - kalin * 0.3)
    v = p.reshape(-1, 3)
    m.ekle(v, izgara(5, aci), izgara_uv(p, olcek), beden.ag(v) if w is None else w(v), malzeme)


def percin(m, yerler, yonler, r, malzeme, w):
    """Yarım küre başlı perçinler."""
    t = np.linspace(0, TAU, 9)
    for y, d, a in zip(yerler, birim(np.asarray(yonler)), w):
        yan = birim(np.cross(d, [0.3, 1, 0.2]))
        ust = np.cross(d, yan)
        h = np.array([[y + (yan * np.cos(b) + ust * np.sin(b)) * r * np.cos(e) + d * r * 0.7 * np.sin(e) for b in t] for e in (0, 0.55, 1.1, 1.5)])
        uv = np.stack(np.broadcast_arrays(0.3 + 0.1 * np.cos(t)[None] * np.array([1, .8, .4, .1])[:, None], 0.3 + 0.1 * np.sin(t)[None] * np.array([1, .8, .4, .1])[:, None]), -1)
        m.ekle(h.reshape(-1, 3), izgara(4, 9), uv.reshape(-1, 2), np.repeat(a[None], 36, 0), malzeme)


def kurk(m, beden_ag, kokler, yonler, normaller_, boy, en, malzeme, tohum, sutunlar=4, dus=0.35):
    r = np.random.default_rng(tohum)
    vs, fs, us, ks, kay = [], [], [], [], 0
    for k, d, n in zip(kokler, yonler, normaller_):
        d = birim(d + r.normal(0, 0.22, 3))
        b = boy * r.uniform(0.7, 1.2)
        uc = k + d * b + n * b * 0.10 - Y * b * dus * 0.4
        v, f, u, _ = kp.kart([k - n * 0.004, k + d * b * 0.5 + n * b * 0.22, uc], en * r.uniform(0.8, 1.25), birim(n + r.normal(0, 0.25, 3)), r.integers(sutunlar), sutunlar, 4)
        vs.append(v); fs.append(f + kay); us.append(u); ks.append(np.repeat(k[None], len(v), 0)); kay += len(v)
    v = np.vstack(vs)
    m.ekle(v, np.vstack(fs), np.vstack(us), beden_ag(np.vstack(ks)), malzeme)


def deri_dokusu(b, ton, tohum, dikis=False):
    """İşlenmiş deri: gözenek, kırışık, yıpranmış kenarlar."""
    ince, iri = gurultu(b, 7, tohum, 2), gurultu(b, b / 6, tohum + 1, 5)
    kirisik = np.abs(gurultu(b, b / 11, tohum + 2, 3) - 0.5)
    kirisik = np.clip(1 - kirisik * 22, 0, 1) * 0.6
    renk = duz(b, ton) * (0.72 + 0.34 * iri + 0.16 * ince - 0.22 * kirisik)[..., None]
    renk = karis(renk, duz(b, ton * 1.7 + 0.05), yumusak(0.68, 0.9, iri) * 0.35)
    return np.clip(renk, 0, 1), ince * 0.7 + iri * 1.2 - kirisik * 1.2, 0.52 + 0.22 * ince


def bez_dokusu(b, ton, tel, tohum, solgun=0.25):
    d = kp.dokuma(b, tel, tohum)
    leke = gurultu(b, b / 4, tohum + 5, 5)
    renk = duz(b, ton) * (0.62 + 0.42 * d + 0.18 * (leke - 0.5))[..., None]
    return np.clip(karis(renk, duz(b, ton * 1.35 + 0.03), yumusak(0.6, 0.95, leke) * solgun), 0, 1), d * 1.4


# ---------------------------------------------------------------- Dêw

def dew():
    m = Model(os.path.join(KOK, "halk_ranger.glb"))
    b = Beden(m, ("Male_Ranger_Body.001",), ("Elf_Male_Body.004", "Male_Ranger_Arms_Bracer"), ("Male_Ranger_Legs.001",))

    r, y, p, met = kp.demir(1024, 3)
    m.malzeme("DewDemir", r, y, p, met, 1.0, koyu=0.7)
    r, y, p, met = kp.demir(1024, 9, boya(24, 23, 25), boya(64, 61, 60), boya(52, 30, 20))
    z = kp.zincir(1024, 26)
    m.malzeme("DewOrme", r * (0.25 + 1.0 * z)[..., None], z * 9, np.clip(p * 0.6 + 0.12, 0, 1), met * np.clip(z * 2, 0, 1), 1.0, koyu=0.7)
    r, y, p = deri_dokusu(1024, boya(44, 28, 20), 21)
    m.malzeme("DewDeri", r, y, p, koyu=0.7, yansima=0.3)
    r, y = kp.teller(1024, 4, boya(22, 18, 16), boya(74, 62, 52), 31, 190)
    m.malzeme("DewKurk", r, y, 0.9, 0, 0.8, maske=True, koyu=0.5, yansima=0.15)
    n = gurultu(512, 60, 5, 4)
    uz = np.linspace(0, 1, 512)[:, None] * np.ones((1, 512))
    cizgi = gurultu(512, 9, 8, 2)
    boynuz = karis(duz(512, boya(38, 30, 26)), duz(512, boya(176, 156, 124)), np.clip(yumusak(0.05, 0.75, uz) + 0.35 * (n - 0.5), 0, 1))
    m.malzeme("DewBoynuz", np.clip(boynuz * (0.75 + 0.4 * cizgi)[..., None], 0, 1), n * 2 + cizgi, 0.42 + 0.25 * n, koyu=0.7, yansima=0.3)
    m.malzeme("DewKaranlik", duz(16, boya(5, 4, 4)), puruz=1.0)
    m.malzeme("DewGoz", duz(16, np.array([1.0, 0.10, 0.03])), isima=(1.0, 0.07, 0.015), isima_gucu=9.0)
    r, y, p, met = kp.demir(512, 14, boya(92, 62, 26), boya(178, 130, 62), boya(52, 60, 44))
    m.malzeme("DewPirinc", r, y, p, met)

    # Örme zırh: boyundan dizin üstüne, altı yırtmaçlı gibi dalgalı; kısa kollu
    zirh = b.govde(1.50, 0.60, 46, 0.016)
    s = np.linspace(0, 1, 46)
    ys = np.linspace(1.50, 0.60, 46)
    acil = yumusak(0, 1, (1.0 - ys) / 0.42)[:, None]
    zirh.r = np.maximum(zirh.r, ara([(0.6, 0.235), (0.95, 0.165), (1.05, 0.13)], ys)[:, None] * (0.86 + 0.14 * np.abs(np.sin(zirh.acilar))[None])) + 0.012 * acil
    kumas(m, b, zirh, "DewOrme", 0.30, kivrim=np.where(ys[:, None] < 1.0, etek_kivrimi(46, zirh.acilar, 2, 0.022, 9) * acil, 0),
                    ag=lambda v: np.where((v[:, 1] > 1.0)[:, None], b.ag(v), b.etek_ag(v, 0.98, bacak=0.7)))
    for yan in (1, -1):
        kol = b.kol(yan, 0.13, 0.43, 16, 0.016)
        kol.r = np.minimum(kol.r, 0.115) + np.linspace(0, 0.008, 16)[:, None]
        kumas(m, b, kol, "DewOrme", 0.30, ag=lambda v: b.ag(v, True))

    # Pullu göğüslük: üst üste binen demir levhalar, sıra sıra
    ust = Tup(zirh.orta, zirh.a, zirh.b, zirh.acilar, cv2.GaussianBlur(zirh.r.astype(np.float32), (0, 0), 1.2).astype(float))
    sira_ = lambda yy: (1.50 - yy) / 0.90 * 45
    rnd = np.random.default_rng(4)
    pv, pf, pu, kay = [], [], [], 0
    for si, yy in enumerate(np.arange(1.405, 0.99, -0.052)):
        adet = 34
        for i in range(adet):
            a = (i + 0.5 * (si % 2)) / adet * TAU - np.pi
            if yy > 1.30 and 1.02 < abs(a) < 2.15:
                continue
            yari, boy = TAU / adet * 0.60, 0.074
            u = np.linspace(-1, 1, 4)
            t = np.linspace(0, 1, 4)
            aa = a + u[None] * yari * (1 - 0.35 * np.clip((t[:, None] - 0.72) / 0.28, 0, 1) ** 2)
            ss = sira_(yy + 0.012 - t[:, None] * boy * (1 - 0.18 * np.abs(u)[None] ** 2))
            ek = 0.007 + 0.013 * t[:, None] + 0.0045 * (1 - u[None] ** 2) + rnd.uniform(0, 0.002)
            q, _ = ust.yuzeyde(ss, aa, ek * np.ones((4, 4)))
            v, f, sr = kalinlik(q.reshape(-1, 3), 4, 4, 0.004)
            uv0 = np.stack(np.meshgrid(u * 0.05, t * 0.12), -1).reshape(-1, 2) + rnd.uniform(0, 1, 2)
            pv.append(v); pf.append(f + kay); pu.append(uv0[sr]); kay += len(v)
    v = np.vstack(pv)
    # Her levha tek parça kalsın: ağırlığını ortasından alsın
    orta = np.concatenate([np.repeat(q.mean(0)[None], len(q), 0) for q in pv])
    m.ekle(v, np.vstack(pf), np.vstack(pu), b.ag(orta), "DewDemir")

    # Kemer ve önünde demir toka, altında uçları demirli deri şeritler
    kemer(m, b, ust, sira_(0.995), 1.55, "DewDeri", 0.020, 0.010)
    for a in np.linspace(-np.pi, np.pi, 19)[:-1]:
        t = np.linspace(0, 1, 9)
        u = np.linspace(-1, 1, 4)
        q, yon = ust.yuzeyde(sira_(0.985 - t[:, None] * 0.27 * np.ones((1, 4))), a + u[None] * 0.12 * np.ones((9, 1)), 0.030 + 0.010 * t[:, None] * np.ones((1, 4)))
        v, f, sr = kalinlik(q.reshape(-1, 3), 9, 4, 0.004)
        uv = np.stack(np.broadcast_arrays(u[None] * 0.12 + a, t[:, None] * 0.9), -1).reshape(-1, 2)
        m.ekle(v, f, uv[sr], b.etek_ag(v, 0.98, bacak=0.7), "DewDeri")
        q, _ = ust.yuzeyde(sira_(np.linspace(0.775, 0.705, 4)[:, None] * np.ones((1, 4))), a + u[None] * 0.135 * np.ones((4, 1)), 0.044 * np.ones((4, 4)))
        v, f, sr = kalinlik(q.reshape(-1, 3), 4, 4, 0.006)
        m.ekle(v, f, (np.stack(np.broadcast_arrays(u[None] * 0.05 + a, np.linspace(0, 0.1, 4)[:, None]), -1).reshape(-1, 2))[sr], b.etek_ag(v, 0.98, bacak=0.7), "DewDemir")
    toka, yon = ust.yuzeyde(np.array(sira_(0.995)), np.array(0.0), 0.034)
    t = np.linspace(0, TAU, 33)
    for r0, kab, mal in ((0.066, 0.0, "DewDemir"), (0.040, 0.012, "DewPirinc")):
        h = np.array([[toka + X * np.cos(a) * r0 * e + Y * np.sin(a) * r0 * e + Z * (kab + 0.016 * (1 - e ** 2) ** 0.5) for a in t] for e in (1.0, 0.92, 0.7, 0.4, 0.05)])
        uv = np.stack(np.broadcast_arrays(np.cos(t)[None] * np.array([1, .92, .7, .4, .05])[:, None] * 0.2, np.sin(t)[None] * np.array([1, .92, .7, .4, .05])[:, None] * 0.2), -1)
        m.ekle(h.reshape(-1, 3), izgara(5, 33), uv.reshape(-1, 2), b.ag(h.reshape(-1, 3)), mal)

    # Omuzluklar: dört levha, dışa doğru iner
    for yan in (1, -1):
        ek = "_l" if yan > 0 else "_r"
        kol = b.kol(yan, 0.10, 0.44, 24, 0.0)
        kol.r = np.minimum(kol.r, 0.105)
        for i in range(5):
            x0 = 0.115 + i * 0.052
            t, a = np.linspace(0, 1, 7), np.linspace(-1.75, 1.75, 21)
            ss = (x0 + t[:, None] * 0.082 - 0.10) / 0.34 * 23
            kab = 0.046 - i * 0.004 + 0.016 * t[:, None] ** 2 + 0.012 * np.cos(a[None] * 0.9) + 0.006 * (t[:, None] > 0.95)
            q, yon = kol.yuzeyde(ss * np.ones((1, 21)), a[None] * np.ones((7, 1)), kab)
            v, f, sr = kalinlik(q.reshape(-1, 3), 7, 21, 0.005)
            uv = np.stack(np.broadcast_arrays(a[None] * 0.12 + i * 0.3, t[:, None] * 0.1 + yan * 0.2), -1).reshape(-1, 2)
            pay = (0.62, 0.38, 0.16, 0.05, 0.0)[i]
            w = m.ag(len(v), **{"clavicle" + ek: pay, "upperarm" + ek: 1 - pay})
            m.ekle(v, f, uv[sr], w, "DewDemir")
            es = np.array([0, 5, 10, 15, 20])
            percin(m, q[1, es] , yon[1, es], 0.0075, "DewPirinc", m.ag(5, **{"clavicle" + ek: pay, "upperarm" + ek: 1 - pay}))
        # Omuzun üstünde kısa, kıvrık bir diken
        kok, d = kol.yuzeyde(np.array(5.0), np.array(0.0), 0.055)
        dik = yol([kok, kok + d * 0.05 + X * yan * 0.012, kok + d * 0.10 + X * yan * 0.04], 9)
        v, f, uv, _ = supur(dik, np.linspace(0.019, 0.001, 9) , 10)
        m.ekle(v, f, uv * [0.3, 1], m.ag(len(v), **{"clavicle" + ek: 0.62, "upperarm" + ek: 0.38}), "DewDemir")

    # Miğfer: çivili kaburgalı kubbe, alın kuşağı, yüz maskesi
    bas = m.ag(1, Head=1)
    HC = np.array([0, 0, 0.002])

    def kafa(a, y, ek=0.0):
        """Başın çevresindeki yatay oval; aşağıda çeneye doğru daralır."""
        ax = ara([(1.52, 0.080), (1.60, 0.094), (1.70, 0.106), (1.80, 0.106)], y)
        az = ara([(1.52, 0.118), (1.60, 0.126), (1.70, 0.136), (1.80, 0.136)], y)
        r = 1 / np.sqrt((np.sin(a) / ax) ** 2 + (np.cos(a) / az) ** 2) + ek
        return np.stack([HC[0] + np.sin(a) * r, np.broadcast_to(y, r.shape), HC[2] + np.cos(a) * r], -1)
    t, a = np.linspace(0, 1, 26)[:, None], np.linspace(-np.pi, np.pi, 97)[None]
    olc = (1 - t ** 1.9) ** 0.62
    kub = kafa(a, 1.735 + 0 * t)
    kab = 0.007 * np.exp(-(((a + np.pi / 8) % (TAU / 8) - np.pi / 8) / 0.055) ** 2) * (1 - t)
    kub = np.stack([kub[..., 0] * olc, 1.735 + 0.165 * t + 0 * a, HC[2] + (kub[..., 2] - HC[2]) * olc], -1)
    kub = kub + birim(kub - np.array([0, 1.74, 0])) * kab[..., None]
    m.ekle(kub.reshape(-1, 3), izgara(26, 97), np.stack(np.broadcast_arrays(a / TAU * 2.2, t * 0.7), -1).reshape(-1, 2), np.repeat(bas, 26 * 97, 0), "DewDemir")
    v, f, uv, _ = supur(yol([(0, 1.892, 0), (0, 1.915, 0), (0, 1.985, 0)], 12), np.array([.022, .02, .016, .012, .014, .016, .013, .010, .008, .006, .003, .0005]), 12, Z)
    m.ekle(v, f, uv * [0.3, 1], np.repeat(bas, len(v), 0), "DewPirinc")
    s = np.linspace(0, 1, 6)[:, None]
    kus = kafa(a, 1.722 + 0.036 * s, 0.006 + 0.008 * np.sin(np.pi * np.clip(s, 0.02, 0.98)) ** 0.4)
    m.ekle(kus.reshape(-1, 3), izgara(6, 97), np.stack(np.broadcast_arrays(a / TAU * 3, s * 0.18), -1).reshape(-1, 2), np.repeat(bas, 6 * 97, 0), "DewPirinc")
    ac = np.linspace(-np.pi, np.pi, 21)[:-1]
    yer = kafa(ac, 1.740 + 0 * ac, 0.013)
    percin(m, yer, yer - np.array([0, 1.74, 0]), 0.006, "DewDemir", np.repeat(bas, 20, 0))

    nA, nY = 91, 69
    a, t = np.meshgrid(np.linspace(-1.22, 1.22, nA), np.linspace(0, 1, nY))
    alt = 1.532 + 0.050 * np.clip(np.abs(a) / 1.22, 0, 1) ** 1.5
    yy = 1.732 + (alt - 1.732) * t
    # Göz deliğinin kenarına düşen noktalar kenarın üstüne çekilir, delik tırtıklı kesilmez
    gm = (0.40, 1.6935)
    goz_uzakligi = lambda a, yy: np.hypot((np.abs(a) - gm[0]) / 0.205, (yy - gm[1] - 0.030 * (np.abs(a) - gm[0])) / 0.0125)
    d = goz_uzakligi(a, yy)
    yakin = np.abs(d - 1) < 0.11
    ab = np.abs(a)
    egri = yy - gm[1] - 0.030 * (ab - gm[0])
    ab2 = np.where(yakin, gm[0] + (ab - gm[0]) / np.maximum(d, 0.1), ab)
    yy = np.where(yakin, gm[1] + egri / np.maximum(d, 0.1) + 0.030 * (ab2 - gm[0]), yy)
    a = np.where(a < 0, -ab2, ab2)
    ab = ab2
    burun = 0.034 * np.exp(-(ab / (0.09 + 0.07 * yumusak(0, 1, (1.70 - yy) / 0.06))) ** 2) * yumusak(0, 1, (1.728 - yy) / 0.06) * yumusak(0, 1, (yy - 1.626) / 0.014)
    egik = yy - (1.7125 + 0.020 * (ab - 0.2))
    kas = 0.017 * np.exp(-(egik / 0.0085) ** 2) * yumusak(0.02, 0.12, ab) * (1 - yumusak(0.70, 0.95, ab))
    elma = 0.012 * np.exp(-((ab - 0.62) / 0.26) ** 2 - ((yy - 1.655) / 0.022) ** 2)
    # Döküm bıyık: burundan yana inip ucu yukarı kıvrılan iki tutam
    byol = yol([(0.03, 1.623, 0), (0.22, 1.612, 0), (0.45, 1.606, 0), (0.66, 1.616, 0), (0.80, 1.632, 0)], 60)
    mes = np.min(np.hypot((ab[..., None] - byol[:, 0]) * 0.115, yy[..., None] - byol[:, 1]) / np.linspace(1.0, 0.45, 60), -1)
    biyik = 0.009 * np.clip(1 - (mes / 0.0150) ** 2, 0, 1) ** 0.8 * (0.85 + 0.15 * np.sin(mes * 1800))
    goz = goz_uzakligi(a, yy)
    goz_kenar = 0.006 * np.exp(-((goz - 1.28) / 0.22) ** 2)
    yan = 0.006 * yumusak(1.12, 1.20, ab) + 0.005 * yumusak(0.93, 0.98, t)
    ek = 0.012 + burun + kas + elma + biyik + goz_kenar + yan
    mask = kafa(a, yy, ek)
    mask[..., 2] -= 0.012 * yumusak(0.6, 1, t) * np.cos(a)
    v = mask.reshape(-1, 3)
    f = izgara(nY, nA)[:, ::-1]
    of = f[:, :]
    ort = lambda d: d.ravel()[of].mean(1)
    agiz = (np.abs(((ort(a) / 0.115 + 0.5) % 1) - 0.5) < 0.17) & (ort(ab) < 0.32) & (ort(yy) < 1.590) & (ort(yy) > 1.562)
    f = f[~((ort(goz) < 0.999) | agiz)]
    uv = np.stack([a * 0.35 + 0.4, t * 0.55 + 0.1], -1).reshape(-1, 2)
    m.ekle(v, f, uv, np.repeat(bas, len(v), 0), "DewDemir")
    # Maskenin iç yüzü bir parmak geride, delikler kalın demir gibi dursun
    ic = kafa(a, yy, ek - 0.007)
    ic[..., 2] -= 0.012 * yumusak(0.6, 1, t) * np.cos(a)
    m.ekle(ic.reshape(-1, 3), f[:, ::-1], uv, np.repeat(bas, len(v), 0), "DewDemir")
    # Göz deliklerinin arkası karanlık
    a_, y_ = np.meshgrid(np.linspace(-1.6, 1.6, 41), np.linspace(1.735, 1.555, 9))
    ark = kafa(a_, y_, 0.001).reshape(-1, 3)
    m.ekle(ark, izgara(9, 41), np.full((len(ark), 2), 0.02), np.repeat(bas, len(ark), 0), "DewKaranlik")
    for yan in (1, -1):
        c = kafa(np.array([0.39 * yan]), np.array([1.6935]), 0.001)[0]
        th, fi = np.meshgrid(np.linspace(0, np.pi, 9), np.linspace(0, TAU, 13), indexing="ij")
        k = c + np.stack([np.sin(th) * np.cos(fi) * 0.019, np.cos(th) * 0.0095, np.sin(th) * np.sin(fi) * 0.008], -1)
        m.ekle(k.reshape(-1, 3), izgara(9, 13)[:, ::-1], np.zeros((117, 2)) + 0.5, np.repeat(bas, 117, 0), "DewGoz")

        # Boynuzlar: şakaktan çıkar, yana açılıp yukarı ve öne kıvrılır
        eks = yol([(0.088 * yan, 1.752, 0.012), (0.150 * yan, 1.772, -0.004), (0.232 * yan, 1.812, -0.012), (0.292 * yan, 1.890, 0.016), (0.298 * yan, 1.985, 0.068), (0.262 * yan, 2.055, 0.120)], 64)
        s = np.linspace(0, 1, 64)
        yc = 0.041 * (1 - s) ** 0.75 * (1 + 0.055 * np.sin(s * 95) * (1 - yumusak(0.55, 0.9, s))) + 0.0012
        v, f, uv, sr = supur(eks, yc, 18, Z)
        uv = np.stack([uv[:, 0] * 2, s[sr] * 0.98 + 0.01], 1)
        m.ekle(v, f, uv, np.repeat(bas, len(v), 0), "DewBoynuz")
        v, f, uv, _ = supur(yol([eks[0] - X * yan * 0.012, eks[3], eks[7]], 10), np.array([.056, .056, .053, .050, .050, .053, .050, .047, .050, .046]), 20, Z)
        m.ekle(v, f, uv * [0.5, 2], np.repeat(bas, len(v), 0), "DewPirinc")

    # Miğferden omuza inen örme zırh
    yy = np.linspace(1.70, 1.425, 18)
    a = np.linspace(-np.pi, np.pi, 73)
    dis = kafa(a[None], yy[:, None], 0.004)
    dis[..., 2] -= 0.035 * yumusak(0, 1, (1.62 - yy) / 0.1)[:, None] * (np.cos(a) > 0)[None] * np.cos(a)[None]
    gs = b.govde(1.52, 1.40, 14, 0.030, 73)
    omuz, _ = gs.yuzeyde(np.clip((1.52 - yy) / 0.12 * 13, 0, 13)[:, None] * np.ones((1, 73)), a[None] * np.ones((18, 1)), 0.012 * np.ones((18, 73)))
    k = yumusak(0, 1, (1.585 - yy) / 0.10)[:, None, None]
    p = dis * (1 - k) + omuz * k
    p[..., 1] = yy[:, None] + 0.010 * np.sin(a * 7)[None] * k[..., 0]
    p[:, -1] = p[:, 0]
    v = p.reshape(-1, 3)
    hb = yumusak(0, 1, (v[:, 1] - 1.55) / 0.09)[:, None]
    w = m.ag(len(v), Head=1) * hb + ag_yumusat(b.ag(v), 18, 73, 8) * (1 - hb)
    m.ekle(v, izgara(18, 73), izgara_uv(p, 0.30), w, "DewOrme")

    # Omuzlarda ve ensede kürk
    rn = np.random.default_rng(12)
    gt = b.govde(1.50, 1.33, 14, 0.030, 73, en_cok=0.22)
    n = 330
    aa = rn.uniform(-np.pi, np.pi, n)
    aa = np.where(np.abs(aa) < 0.7, np.sign(aa) * (np.abs(aa) + 1.6), aa)
    ss = rn.uniform(0, 8, n)
    kk, yon = gt.yuzeyde(ss, aa, np.full(n, 0.012))
    nn = birim(yon + Y * 0.5)
    kurk(m, b.ag, kk, birim(yon * 0.65 - Y * 0.75), nn, 0.105, 0.062, "DewKurk", 13)

    # Gürz: sağ elde, avucun içinden geçer
    ind, ser, ort_ = m.yer["index_01_r"], m.yer["pinky_01_r"], m.yer["middle_01_r"]
    ek = birim(ind - ser)
    avuc = ort_ + np.array([-0.030, -0.030, 0])
    ucl, dip = avuc + ek * 0.62, avuc - ek * 0.24
    v, f, uv, _ = supur(np.linspace(dip, ucl, 16), np.array([.022, .018] + [.0155] * 12 + [.019, .019]), 12)
    el = m.ag(1, hand_r=1)
    m.ekle(v, f, uv * [1, 2], np.repeat(el, len(v), 0), "DewDeri")
    s = np.linspace(0, 1, 15)
    v, f, uv, _ = supur(np.linspace(ucl - ek * 0.02, ucl + ek * 0.17, 15), 0.052 * np.sin(np.pi * np.clip(s, 0.04, 0.97)) ** 0.45, 24)
    m.ekle(v, f, uv * [1, 1.5], np.repeat(el, len(v), 0), "DewDemir")
    e1 = birim(np.cross(ek, Y)); e2 = np.cross(ek, e1)
    for i in range(8):
        d = e1 * np.cos(i * TAU / 8) + e2 * np.sin(i * TAU / 8)
        c = ucl + ek * 0.075
        yan_ = np.cross(ek, d)
        q = np.array([[c + ek * (0.075 * u) + d * (0.045 + h * 0.052 * (1 - abs(u) ** 1.7) + 0.0) + yan_ * 0.0 for u in np.linspace(-1, 1, 7)] for h in np.linspace(0, 1, 4)])
        v, f, sr = kalinlik(q.reshape(-1, 3), 4, 7, 0.010)
        v = v + yan_ * 0.005
        uv = np.stack(np.meshgrid(np.linspace(0, 0.2, 7), np.linspace(0, 0.1, 4)), -1).reshape(-1, 2) + i * 0.1
        m.ekle(v, f, uv[sr], np.repeat(el, len(v), 0), "DewDemir")
    for q_, r_ in ((ucl + ek * 0.175, 0.016),):
        v, f, uv, _ = supur(np.linspace(q_ - ek * 0.01, q_ + ek * 0.075, 8), np.linspace(r_, 0.001, 8), 10)
        m.ekle(v, f, uv, np.repeat(el, len(v), 0), "DewDemir")

    # Hazır parçalar: yeşil kumaş kömür karasına, deri koyuya, ten kül rengine döner
    def giysi(g):
        yesil = lambda h: (h > 0.17) & (h < 0.52)
        return hsv(g, lambda h, s_, v_: (np.where(yesil(h), 0.62, h), np.where(yesil(h), s_ * 0.12, s_ * 0.55), np.where(yesil(h), v_ * 0.30, v_ * 0.42)))
    ten = lambda g: hsv(g, lambda h, s_, v_: (np.full_like(h, 0.60), s_ * 0.22, v_ * 0.30))
    m.yaz(os.path.join(KOK, "dew.glb"), "Dew_Body", ("Sphere.005_Retopology.004", "Elf_Male_Body.004", "Male_Ranger_Arms_Bracer", "Male_Ranger_Feet_Boots.001", "Male_Ranger_Feet_Boots.002", "Male_Ranger_Legs.001"),
          HAREKETLER, {"T_Ranger_BaseColor": giysi, "T_Superhero_Male_Dark": ten})


# ---------------------------------------------------------------- ortak: yüz, saç, taç, işleme

def yer_haritasi(b, v, f, uv):
    """Dokunun her noktasının yüzdeki yeri (boş yerler nan); yüze uzaklığa göre boya sürmek için."""
    h = np.full((b, b, 3), np.nan)
    for t in f:
        p, q = uv[t] * b, v[t]
        x0, y0 = np.maximum(np.floor(p.min(0)).astype(int) - 1, 0)
        x1, y1 = np.minimum(np.ceil(p.max(0)).astype(int) + 2, b)
        if x1 <= x0 or y1 <= y0:
            continue
        x, y = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
        d = (p[1, 1] - p[2, 1]) * (p[0, 0] - p[2, 0]) + (p[2, 0] - p[1, 0]) * (p[0, 1] - p[2, 1])
        if abs(d) < 1e-9:
            continue
        a = ((p[1, 1] - p[2, 1]) * (x - p[2, 0]) + (p[2, 0] - p[1, 0]) * (y - p[2, 1])) / d
        c = ((p[2, 1] - p[0, 1]) * (x - p[2, 0]) + (p[0, 0] - p[2, 0]) * (y - p[2, 1])) / d
        ic = (a > -0.08) & (c > -0.08) & (a + c < 1.08)
        h[y0:y1, x0:x1][ic] = a[ic, None] * q[0] + c[ic, None] * q[1] + (1 - a - c)[ic, None] * q[2]
    return h


def yuz_boyasi(m, mesh, islev):
    """islev(renk RGB 0-1, yer) -> renk; yalnız yüzün dokudaki yerine uygulanır."""
    v, f, _, uv = m.mesh(mesh)

    def uygula(g):
        h = yer_haritasi(g.shape[0], v, f, uv)
        dolu = ~np.isnan(h[..., 0])
        renk = g[..., 2::-1].astype(np.float32) / 255
        # Boynun dibindeki koyu iç giysi ten rengine döner
        koyu = dolu & (renk.max(-1) < 0.40) & (renk.max(-1) - renk.min(-1) < 0.09)
        koyu = cv2.dilate((koyu & (np.nan_to_num(h[..., 1], nan=9.0) < v[:, 1].min() + 0.075)).astype(np.uint8), np.ones((5, 5), np.uint8)) > 0
        renk = np.where(koyu[..., None], np.array([0.62, 0.43, 0.31], np.float32), renk)
        yeni = np.clip(islev(renk, np.nan_to_num(h, nan=9.0)), 0, 1)
        sonuc = g.copy()
        sonuc[..., 2::-1] = np.where(dolu[..., None], yeni * 255, renk * 255).astype(np.uint8)
        return sonuc
    return uygula


def leke(renk, yer, merkez, yaricap, ton, guc):
    """Yüzde yumuşak kenarlı bir boya lekesi; sağ ve solda birlikte."""
    p = np.dstack([np.abs(yer[..., 0]), yer[..., 1], yer[..., 2]])
    d = np.sqrt((((p - np.array(merkez)) / np.array(yaricap)) ** 2).sum(-1))
    return karis(renk, renk * ton, guc * np.exp(-d ** 2 * 1.4))


def oval(a, y, ax, az, z, ek=0.0):
    r = 1 / np.sqrt((np.sin(a) / ax) ** 2 + (np.cos(a) / az) ** 2) + ek
    return np.stack(np.broadcast_arrays(np.sin(a) * r, y, z + np.cos(a) * r), -1)


def tutam(m, yollar, enler, normaller_, malzeme, tohum, w, sutunlar=4, n=7):
    """Saç ve sakal kartları."""
    r = np.random.default_rng(tohum)
    vs, fs, us, kay = [], [], [], 0
    for y, e, no in zip(yollar, enler, normaller_):
        v, f, u, _ = kp.kart(y, e, birim(np.asarray(no, float) + r.normal(0, 0.12, 3)), r.integers(sutunlar), sutunlar, n)
        vs.append(v); fs.append(f + kay); us.append(u); kay += len(v)
    v = np.vstack(vs)
    m.ekle(v, np.vstack(fs), np.vstack(us), w(v), malzeme)


def kure(c, r, n=9, k=13, olcek=(1, 1, 1)):
    t, a = np.meshgrid(np.linspace(0, np.pi, n), np.linspace(0, TAU, k), indexing="ij")
    p = np.asarray(c) + np.stack([np.sin(t) * np.sin(a), np.cos(t), np.sin(t) * np.cos(a)], -1) * r * np.array(olcek)
    return p.reshape(-1, 3), izgara(n, k), np.stack([a / TAU, t / np.pi], -1).reshape(-1, 2)


def altin(b, tohum):
    r, y, p, met = kp.demir(b, tohum, boya(120, 76, 24), boya(214, 160, 74), boya(70, 44, 18))
    return r, y * 0.6, np.clip(p * 0.75, 0, 1), np.clip(met + 0.3, 0, 1)


def isleme(b, zemin, ip, ip2, tohum):
    """Sırma işlemeli şerit: v boyunca kenar suları, ortada baklava ve çiçek dizisi. Yatayda döşenir."""
    y, x = np.mgrid[0:b, 0:b].astype(np.float32) / b
    u = (x * 4) % 1 - 0.5
    w = y - 0.5
    bak = np.abs(np.abs(u) + np.abs(w) * 1.25 - 0.40) < 0.045
    r_, t_ = np.hypot(u, w * 1.25), np.arctan2(w * 1.25, u)
    cicek = r_ < 0.20 * (0.55 + 0.45 * np.abs(np.cos(3 * t_)))
    kose = np.abs(np.abs(u) - 0.5) + np.abs(np.abs(w) - 0.02) * 1.25 < 0.15
    kenar = (np.abs(np.abs(w) - 0.455) < 0.022) | (np.abs(np.abs(w) - 0.405) < 0.010)
    m1 = cv2.GaussianBlur((bak | kenar | kose).astype(np.float32), (0, 0), b / 500)
    m2 = cv2.GaussianBlur(cicek.astype(np.float32), (0, 0), b / 500)
    ipl = 0.70 + 0.45 * np.abs(np.sin((x + y) * b * 0.42)) * gurultu(b, 20, tohum) ** 0.4
    renk = karis(karis(duz(b, zemin) * (0.7 + 0.4 * kp.dokuma(b, 90, tohum))[..., None], duz(b, ip) * ipl[..., None], m1), duz(b, ip2) * ipl[..., None], m2)
    return np.clip(renk, 0, 1), (m1 + m2) * 3 * ipl, 0.75 - 0.3 * np.clip(m1 + m2, 0, 1), 0.55 * np.clip(m1, 0, 1)


def damask(b, zemin, desen, tohum):
    """İpek kumaş: iç içe geçen sivri madalyonlar; dört yandan döşenir."""
    y, x = np.mgrid[0:b, 0:b].astype(np.float32) / b * 2
    m_ = np.zeros((b, b), np.float32)
    for kx, ky in ((0, 0), (0.5, 0.5)):
        u, w = (x + kx) % 1 - 0.5, (y + ky) % 1 - 0.5
        r_, t_ = np.hypot(u * 1.25, w), np.arctan2(w, u * 1.25)
        cer = 0.40 + 0.05 * np.abs(np.sin(2 * t_)) - 0.06 * np.abs(np.cos(t_)) ** 3
        m_ = np.maximum(m_, (np.abs(r_ - cer) < 0.016).astype(np.float32))
        # Ortada hayat ağacı gibi açılan ince yapraklar
        for i in range(-3, 4):
            q = np.radians(90 + i * 24)
            boyuna = u * 1.25 * np.cos(q) - (w - 0.16) * np.sin(q)
            enine = u * 1.25 * np.sin(q) + (w - 0.16) * np.cos(q)
            m_ = np.maximum(m_, (((boyuna - 0.17) / 0.12) ** 2 + (enine / 0.026) ** 2 < 1).astype(np.float32))
        m_ = np.maximum(m_, ((np.abs(u) < 0.008) & (np.abs(w - 0.14) < 0.12)).astype(np.float32))
        m_ = np.maximum(m_, (np.abs(r_ - 0.335) < 0.006).astype(np.float32))
    m_ = cv2.GaussianBlur(m_, (0, 0), b / 700)
    bez = kp.dokuma(b, 220, tohum)
    eski = gurultu(b, b / 4, tohum + 3, 5)
    renk = karis(duz(b, zemin), duz(b, desen), m_ * (0.65 + 0.35 * eski)) * (0.72 + 0.26 * bez + 0.22 * (eski - 0.5))[..., None]
    return np.clip(renk, 0, 1), m_ * 1.2 + bez * 0.7, 0.62 - 0.22 * m_, 0.0


def kenar_seridi(m, tup, s, a, malzeme, ek, w, en, tekrar, dik=False):
    """Yüzey boyunca giden işlemeli şerit: s ve a merkez çizgisi, en: şeridin yarı eni (dik: açı, yoksa sıra)."""
    s, a = np.broadcast_arrays(np.asarray(s, float), np.asarray(a, float))
    k = np.linspace(-1, 1, 4)
    p, _ = tup.yuzeyde(s[:, None] + (0 if dik else k * en), a[:, None] + (k * en if dik else 0), ek * np.ones((len(s), 4)))
    boy = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p[:, 1], axis=0), axis=1))])
    uv = np.stack(np.broadcast_arrays(boy[:, None] / tekrar, 0.5 + 0.5 * k[None]), -1)
    v = p.reshape(-1, 3)
    m.ekle(v, izgara(len(s), 4), uv.reshape(-1, 2), w(v), malzeme)


def tac(m, malzeme, tas, w, ax, az, z, y, sivri, bant, uzun, kisa, yatik, tohum, on_ek=0.0):
    """Baş çevresinde halka, üstünde uzunlu kısalı sivri yapraklar, taşlar ve boncuk dizileri."""
    k = 12 * sivri + 1
    a = np.linspace(-np.pi, np.pi, k)
    faz = (a / TAU * sivri + 0.5 * (sivri % 2)) % 1
    uz = np.abs(faz - 0.5) * 2
    sira = np.floor(a / TAU * sivri + 0.5 * (sivri % 2)).astype(int)
    boy = np.where(sira % 2 == 0, uzun, kisa) + on_ek * np.exp(-(a / 0.35) ** 2)
    ust = bant + boy * np.clip(1 - uz, 0, 1) ** 1.35 * (0.75 + 0.25 * np.cos(uz * np.pi))
    t = np.concatenate([np.linspace(0, 1, 5) * 0.999, 1 + np.linspace(0.15, 1, 6)])
    yuk = np.where(t[:, None] < 1, t[:, None] * bant, bant + (t[:, None] - 1) * (ust - bant)[None])
    p = oval(a[None], y + yuk, ax, az, z, yatik * yuk + 0.0035 * ((t[:, None] < 0.2) | (np.abs(t[:, None] - 0.999) < 0.1)))
    v, f, sr = kalinlik(p.reshape(-1, 3), len(t), k, 0.0035)
    uv = np.stack(np.broadcast_arrays(a[None] / TAU * 3, yuk * 3), -1).reshape(-1, 2)
    m.ekle(v, f, uv[sr], w(v), malzeme)
    orta = (np.arange(sivri) + 0.5) / sivri * TAU - np.pi - (np.pi / sivri if sivri % 2 else 0)
    for i, ac in enumerate(orta):
        c = oval(np.array([ac]), np.array([y + bant * 0.5]), ax, az, z, 0.004)[0]
        percin(m, [c], [birim(np.array([np.sin(ac), 0, np.cos(ac)]))], 0.0085 if i % 2 else 0.0065, tas, w(c[None]))
    bon = np.linspace(-np.pi, np.pi, 61)[:-1]
    for dy in (0.004, bant - 0.004):
        yr = oval(bon, y + dy + 0 * bon, ax, az, z, 0.005 + yatik * dy)
        percin(m, yr, yr - np.array([0, y + dy, z]), 0.0030, malzeme, w(yr))


def koyu_kil(ton, guc=1.0):
    """Kitin açık gri saç dokusunu istenen renge boyar."""
    def uygula(g):
        s = g.copy()
        gri = g[..., :3].astype(np.float32).mean(-1, keepdims=True) / 255
        s[..., :3] = np.clip((0.35 + 0.9 * gri) * np.array(ton[::-1]) * 255 * guc, 0, 255).astype(np.uint8)
        return s
    return uygula


# ---------------------------------------------------------------- Dehak

def dehak():
    dehak_yilani()
    m = Model(os.path.join(KOK, "kawa.glb"))
    b = Beden(m, ("Male_Peasant_Body",), ("Male_Peasant_Arms", "Male_Peasant_Body", "Skin_Arms"), ("Male_Peasant_Legs",))
    bas = lambda v: m.ag(len(v), Head=1)

    r, y, p, met = damask(1024, boya(36, 17, 50), boya(74, 42, 78), 3)
    m.malzeme("DehakKaftan", r, y, p, met, koyu=0.5, yansima=0.2)
    r, y, p, met = isleme(512, boya(30, 14, 34), boya(196, 142, 62), boya(140, 26, 34), 5)
    m.malzeme("DehakIsleme", r, y, p, met, koyu=0.75, yansima=0.3)
    r, y = bez_dokusu(1024, boya(84, 10, 17), 200, 8, 0.10)
    m.malzeme("DehakPelerin", r, y * 0.6 + gurultu(1024, 120, 4, 4), 0.72, koyu=0.5, yansima=0.15)
    r, y, p, met = altin(512, 6)
    m.malzeme("DehakAltin", r, y, p, met)
    m.malzeme("DehakTas", duz(16, boya(150, 8, 16)), puruz=0.12)
    r, y = kp.teller(1024, 4, boya(15, 12, 12), boya(46, 38, 36), 41, 210, 0.16)
    m.malzeme("DehakSakal", r, y, 0.55, 0, 0.8, maske=True, koyu=0.45, yansima=0.15)
    r, y = kp.teller(1024, 4, boya(20, 17, 16), boya(96, 86, 78), 32, 200)
    m.malzeme("DehakKurk", r, y, 0.9, 0, 0.8, maske=True, koyu=0.5, yansima=0.15)

    # Kaftan: boyundan bileğe, aşağıda genişler
    n = 60
    ys = np.linspace(1.470, 0.07, n)
    kaf = b.govde(1.470, 0.07, n, 0.016, 97)
    asagi = yumusak(0, 1, (1.0 - ys) / 0.9)[:, None]
    kaf.r = np.maximum(kaf.r, ara([(0.07, 0.305), (0.5, 0.245), (0.9, 0.18), (1.0, 0.155), (1.12, 0.135), (1.2, 0.12)], ys)[:, None] * (0.87 + 0.13 * np.abs(np.sin(kaf.acilar))[None]))
    alt_w = lambda v: np.where((v[:, 1] > 1.0)[:, None], b.ag(v), b.etek_ag(v, 0.98, 0.5, 0.90, 0.88))
    kumas(m, b, kaf, "DehakKaftan", 0.24, ag=alt_w, kapat=(1.522, 0.074, 0.080, -0.034), kivrim=etek_kivrimi(n, kaf.acilar, 6, 0.024, 9) * asagi)
    s_ = lambda yy: (1.470 - np.asarray(yy)) / 1.400 * (n - 1)
    kenar_seridi(m, kaf, s_(0.115), np.linspace(-np.pi, np.pi, 97), "DehakIsleme", 0.004, alt_w, 1.5, 0.32)
    kenar_seridi(m, kaf, s_(np.linspace(1.47, 0.09, 56)), 0.0, "DehakIsleme", 0.006, alt_w, 0.16, 0.30, True)
    # Göğüste iki yana inen sırma
    for yan in (1, -1):
        yy = np.linspace(1.44, 1.05, 26)
        kenar_seridi(m, kaf, s_(yy), yan * ara([(1.05, 0.22), (1.2, 0.52), (1.35, 0.85), (1.46, 1.0)], yy), "DehakIsleme", 0.007, alt_w, 0.10, 0.25, True)
    kemer(m, b, kaf, s_(1.02), 1.5, "DehakAltin", 0.012, 0.010)
    c, _ = kaf.yuzeyde(np.array(s_(1.02)), np.array(0.0), 0.022)
    percin(m, [c], [Z], 0.042, "DehakAltin", b.ag(c[None]))
    percin(m, [c + Z * 0.024], [Z], 0.020, "DehakTas", b.ag(c[None]))
    # Dik yaka
    a = np.linspace(-np.pi, np.pi, 49)
    t = np.linspace(0, 1, 6)[:, None]
    yaka = oval(a[None], 1.495 + 0.050 * t + 0.018 * t * np.cos(a[None] + np.pi), 0.078 + 0.006 * t, 0.082 + 0.008 * t, -0.030 + 0.004 * t)
    v, f, sr = kalinlik(yaka.reshape(-1, 3), 6, 49, 0.004)
    m.ekle(v, f, np.stack(np.broadcast_arrays(a[None] / TAU * 2, t), -1).reshape(-1, 2)[sr], m.ag(len(v), neck_01=0.5, spine_03=0.5), "DehakIsleme")

    # Kollar: bileğe doğru genişleyen yenler
    for yan in (1, -1):
        kol = b.kol(yan, 0.125, 0.715, 34, 0.014)
        k = np.linspace(0, 1, 34)[:, None]
        kol.r = np.maximum(np.minimum(kol.r, 0.094), (0.058 + 0.02 * k) * yumusak(-0.05, 0.1, k)) + yumusak(0.55, 1, k) * (0.030 + 0.045 * (1 - np.cos(kol.acilar)[None]) / 2)
        r_ = np.random.default_rng(3)
        kiv = 0.006 * np.sin(k * 46 + 1.4 * np.sin(kol.acilar)[None] + yan) * (1 - yumusak(0.6, 0.9, k)) + 0.007 * yumusak(0.5, 1, k) * np.sin(kol.acilar * 7 + r_.uniform(0, 6))[None]
        kumas(m, b, kol, "DehakKaftan", 0.24, ag=lambda v: b.ag(v, True), kivrim=kiv)
        kenar_seridi(m, kol, 31.2, np.linspace(-np.pi, np.pi, 49), "DehakIsleme", 0.004, lambda v: b.ag(v, True), 1.7, 0.22)

    # Pelerin: omuzlardan yere, geriye açılır
    n = 44
    ys = np.linspace(1.455, 0.045, n)
    pel = b.govde(1.455, 0.045, n, 0.040, 97, aralik=(1.62, TAU - 1.62))
    k = yumusak(0, 1, (1.45 - ys) / 1.4)[:, None]
    ac_ = np.abs(pel.acilar - np.pi)[None]
    pel.r = np.maximum(pel.r, ara([(0.04, 0.46), (0.6, 0.34), (1.0, 0.245), (1.3, 0.20), (1.48, 0.13)], ys)[:, None]) * (1 - 0.10 * k * (ac_ / 1.5) ** 2)
    pel.r = pel.r + etek_kivrimi(n, pel.acilar, 21, 0.034, 10) * yumusak(0, 0.25, k)
    p = pel.nokta()
    v, f, sr = kalinlik(p.reshape(-1, 3), n, 97, 0.006)

    def pel_ag(v):
        w = m.ag(len(v))
        t = np.clip((1.40 - v[:, 1]) / 1.35, 0, 1)
        govde = yumusak(0, 0.35, t)
        w[:, m.k("spine_03")] = 1 - govde
        bacak = 0.34 * yumusak(0.35, 0.9, t)
        w[:, m.k("spine_01")] = govde * (1 - yumusak(0.2, 0.6, t))
        w[:, m.k("pelvis")] = govde * yumusak(0.2, 0.6, t) - bacak
        sol = yumusak(-0.2, 0.2, v[:, 0])
        w[:, m.k("thigh_l")], w[:, m.k("thigh_r")] = bacak * sol, bacak * (1 - sol)
        return np.clip(w, 0, 1)
    m.ekle(v, f, izgara_uv(p, 0.5)[sr], pel_ag(v), "DehakPelerin")
    kenar_seridi(m, pel, (1.455 - 0.085) / 1.41 * (n - 1), pel.acilar, "DehakIsleme", 0.004, pel_ag, 1.2, 0.36)
    # Kürk yaka, tokalar ve zincir
    rn = np.random.default_rng(7)
    gt = b.govde(1.49, 1.36, 12, 0.036, 73, en_cok=0.225)
    adet = 520
    aa = rn.uniform(0.42, TAU - 0.42, adet)
    aa = np.where(aa > np.pi, aa - TAU, aa)
    kk, yon = gt.yuzeyde(rn.uniform(0, 8.5, adet), aa, 0.016)
    kurk(m, b.ag, kk, birim(yon * 0.7 - Y * 0.7), birim(yon + Y * 0.6), 0.085, 0.056, "DehakKurk", 8)
    uc = [gt.yuzeyde(np.array(5.0), np.array(0.50 * q), 0.024)[0] for q in (1, -1)]
    for c in uc:
        percin(m, [c], [birim(c - np.array([0, c[1], -0.06]))], 0.021, "DehakAltin", b.ag(c[None]))
        percin(m, [c + Z * 0.012], [Z], 0.010, "DehakTas", b.ag(c[None]))
    for sark in (0.035, 0.060):
        t = np.linspace(0, 1, 27)[:, None]
        z_ = uc[0] * (1 - t) + uc[1] * t - Y * 4 * sark * t * (1 - t) + Z * 0.05 * 4 * t * (1 - t)
        percin(m, z_, np.tile(Z, (27, 1)), 0.0055, "DehakAltin", b.ag(z_))

    # Sakal, bıyık, uzun saç
    hv, hf, _, _ = m.mesh("Sphere.005_Retopology.004")
    rn = np.random.default_rng(9)
    yol_, en, no = [], [], []
    for kat in range(5):
        for q in np.linspace(-1, 1, 25) + rn.normal(0, 0.02, 25):
            aci = q * 1.45
            yy = 1.588 + 0.010 * kat + 0.075 * np.abs(q) ** 2.2
            yon = np.array([np.sin(aci), 0, np.cos(aci)])
            o = np.array([0, yy, 0.0])
            d = kp.isin(o[None], yon[None], hv, hf)[0]
            if np.isnan(d):
                continue
            c = o + yon * (d - 0.002)
            boy = (0.215 - 0.02 * kat) * (1 - 0.72 * np.abs(q) ** 1.3) * rn.uniform(0.85, 1.12)
            dis = birim(yon * 0.55 - Y)
            uc_ = np.array([c[0] * 0.42, c[1] - boy, c[2] * 0.72 + 0.045 * (1 - abs(q))])
            yol_.append([c, c + dis * min(boy * 0.35, 0.04), c * 0.45 + uc_ * 0.55 + yon * 0.012, uc_])
            en.append(0.034 * rn.uniform(0.85, 1.2)); no.append(yon)
    for yan in (1, -1):
        for i in range(26):
            u = i / 25
            c = np.array([yan * (0.003 + 0.024 * u), 1.6465 - 0.004 * u, 0.1005 - 0.012 * u ** 2])
            boy = rn.uniform(0.060, 0.085)
            yol_.append([c, c + np.array([yan * 0.022, -0.006, 0.004 - 0.008 * u]), c + np.array([yan * 0.040, -0.030, -0.012]), c + np.array([yan * 0.044, -0.030 - boy, -0.018])])
            en.append(0.013); no.append([yan * 0.4, 0.2, 1])
    for kat in range(3):
        for aci in np.linspace(1.25, TAU - 1.25, 34):
            yon = np.array([np.sin(aci), 0, np.cos(aci)])
            c = oval(np.array([aci]), np.array([1.742 - 0.018 * kat]), 0.084, 0.112, -0.012)[0]
            uz = rn.uniform(0.27, 0.36) * (1 - 0.35 * max(0, np.cos(aci)))
            omz = np.array([yon[0] * 0.105, 1.55, -0.02 + yon[2] * 0.115])
            yol_.append([c, c + yon * 0.012 - Y * 0.07, omz + rn.normal(0, 0.006, 3), np.array([yon[0] * 0.135, 1.742 - uz, -0.045 + yon[2] * 0.150]) + rn.normal(0, 0.012, 3)])
            en.append(0.045); no.append(yon)

    def sac_ag(v):
        k = yumusak(0, 1, (v[:, 1] - 1.45) / 0.13)[:, None] * 0.8 + 0.2
        k = np.where((v[:, 2] > 0.02)[:, None], 1.0, k)
        return m.ag(len(v), Head=1) * k + m.ag(len(v), spine_03=1) * (1 - k)
    tutam(m, yol_, en, no, "DehakSakal", 10, sac_ag)

    # Taç ve içindeki mor takke
    t, a = np.linspace(0, 1, 9)[:, None], np.linspace(-np.pi, np.pi, 49)[None]
    o = (1 - t ** 2.2) ** 0.6
    tak = oval(a, 1.755 + 0 * t, 0.092, 0.117, -0.012)
    tak = np.stack([tak[..., 0] * o, 1.755 + 0.075 * t + 0 * a, -0.012 + (tak[..., 2] + 0.012) * o], -1)
    m.ekle(tak.reshape(-1, 3), izgara(9, 49), np.stack(np.broadcast_arrays(a / TAU, t * 0.3), -1).reshape(-1, 2), bas(tak.reshape(-1, 3)), "DehakKaftan")
    tac(m, "DehakAltin", "DehakTas", bas, 0.095, 0.120, -0.012, 1.738, 11, 0.034, 0.090, 0.048, 0.16, 3, 0.02)

    def yuz(c, yer):
        c = c * np.array([0.93, 0.90, 0.93])
        c = karis(c, np.broadcast_to(c.mean(-1, keepdims=True), c.shape), np.full(c.shape[:2], 0.30))
        c = c * 1.12
        c = leke(c, yer, (0.034, 1.697, 0.085), (0.024, 0.016, 0.05), np.array([0.40, 0.28, 0.34]), 0.95)
        c = leke(c, yer, (0.026, 1.680, 0.090), (0.020, 0.007, 0.05), np.array([0.50, 0.36, 0.42]), 0.8)
        c = leke(c, yer, (0.052, 1.648, 0.065), (0.016, 0.026, 0.05), np.array([0.58, 0.48, 0.48]), 0.8)
        for q, (x0, x1) in ((1.739, (0, 0.045)), (1.752, (0, 0.040))):
            cz = np.exp(-((yer[..., 1] - q - 0.003 * np.cos(yer[..., 0] * 90)) / 0.0012) ** 2) * (np.abs(yer[..., 0]) < x1) * (yer[..., 2] > 0.05)
            c = karis(c, c * 0.6, cz)
        cz = np.exp(-((np.abs(yer[..., 0]) - 0.007) / 0.0020) ** 2) * np.exp(-((yer[..., 1] - 1.716) / 0.008) ** 2) * (yer[..., 2] > 0.06)
        return karis(c, c * 0.72, cz * 0.8)
    kil = koyu_kil((0.12, 0.10, 0.095))
    goz = lambda g: hsv(g, lambda h, s, v: (np.where(s > 0.25, 0.075, h), np.clip(s * 1.3, 0, 1), v))
    m.yaz(os.path.join(KOK, "dehak.glb"), "Dehak_Body", ("Face", "Face.001", "Sphere.005_Retopology.004", "Plane.006", "Skin_Arms", "Male_Peasant_Feet"), HAREKETLER,
          {"T_Superhero_Male_Dark": yuz_boyasi(m, "Sphere.005_Retopology.004", yuz), "T_Hair_1_BaseColor": kil, "T_Eye_Brown": goz,
           "T_Peasant_BaseColor": lambda g: hsv(g, lambda h, s, v: (h, s * 0.5, v * 0.28))})


# ---------------------------------------------------------------- yılanlar

def zincir_modeli(boy, sayi, uclar=()):
    """Z ekseni boyunca uzanan kemik zinciri: k00, k01...; uclar: (ad, ebeveyn, yer) ek kemikler."""
    adlar = [f"k{i:02d}" for i in range(sayi)] + [u[0] for u in uclar]
    yer = np.array([[0, 0, boy * i / (sayi - 1)] for i in range(sayi)] + [u[2] for u in uclar], float)
    ust = [i - 1 for i in range(sayi)] + [adlar.index(u[1]) for u in uclar]
    m = Model.__new__(Model)
    ters = np.tile(np.eye(4), (len(adlar), 1, 1))
    ters[:, :3, 3] = -yer
    m.b = ters.transpose(0, 2, 1).astype(np.float32).tobytes()
    dug = [{"name": a, "translation": [float(q) for q in (yer[i] - (yer[ust[i]] if ust[i] >= 0 else 0))]} for i, a in enumerate(adlar)]
    for i, u in enumerate(ust):
        if u >= 0:
            dug[u].setdefault("children", []).append(i)
    m.j = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": dug, "meshes": [], "materials": [], "images": [], "textures": [], "animations": [],
           "skins": [{"joints": list(range(len(adlar))), "inverseBindMatrices": 0}], "buffers": [{"byteLength": len(m.b)}],
           "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": len(m.b)}], "accessors": [{"bufferView": 0, "componentType": 5126, "count": len(adlar), "type": "MAT4"}]}
    m.adlar, m.ters, m.yer = adlar, ters, dict(zip(adlar, yer))
    m.malzemeler, m.parcalar = {}, []

    def ag(z):
        w = np.zeros((len(z), len(adlar)))
        u = np.clip(np.asarray(z) / boy * (sayi - 1), 0, sayi - 1 - 1e-6)
        i = u.astype(int)
        t = yumusak(0, 1, u - i)
        w[np.arange(len(z)), i] = 1 - t
        w[np.arange(len(z)), i + 1] += t
        return w
    m.zincir_ag = ag
    return m


def yilan_derisi(b, sira, sirt, yan, benek, karin, tohum):
    """Yılan derisi: u halkayı bir kez dolaşır (0 sırt, 0,5 karın), v boyunca döşenir."""
    pul, kim = kp.pullar(b, sira)
    y, x = np.mgrid[0:b, 0:b].astype(np.float32) / b
    sr = np.minimum(x, 1 - x)
    zik = np.abs(sr - (0.055 + 0.075 * np.abs(((y * 2) % 1) - 0.5) * 2))
    leke_ = (sr < 0.055 + 0.075 * np.abs(((y * 2) % 1) - 0.5) * 2) * 1.0
    yanl = np.exp(-(((sr - 0.27) / 0.035) ** 2 + ((((y * 2 + 0.5) % 1) - 0.5) / 0.22) ** 2) ** 2)
    renk = karis(duz(b, sirt), duz(b, yan), yumusak(0.14, 0.34, sr))
    renk = karis(renk, duz(b, benek), np.clip(leke_ * 0.8 + yanl * 0.7, 0, 1))
    renk = karis(renk, duz(b, benek * 0.35), np.exp(-(zik / 0.007) ** 2) * 0.8)
    renk = renk * (0.45 + 0.75 * pul + 0.18 * (kim - 0.5))[..., None]
    # Karın levhaları
    k = yumusak(0.365, 0.385, sr)
    lev = (y * sira) % 1
    lh = np.clip(lev * 1.1, 0, 1) * (1 - np.exp(-((lev - 1) / 0.05) ** 2))
    renk = karis(renk, duz(b, karin) * (0.55 + 0.5 * lh + 0.15 * gurultu(b, 30, tohum))[..., None], k)
    yuk = pul * (1 - k) + lh * k
    return np.clip(renk, 0, 1), yuk * 7, np.clip(0.50 - 0.20 * pul + 0.1 * gurultu(b, 9, tohum), 0.2, 1), 0.0


def yilan_govdesi(m, boy, yaricap, dilim, halka, malzeme, tekrar=1.0):
    z = np.linspace(0, boy, halka)
    r = yaricap(z)
    v, f, uv, sr = supur(np.stack([0 * z, 0 * z, z], 1), r, dilim)
    # Karın biraz yassı
    v[:, 1] = np.where(v[:, 1] < 0, v[:, 1] * 0.86, v[:, 1])
    d = np.concatenate([[0], np.cumsum(np.diff(z) / (TAU * (r[1:] + r[:-1]) / 2))]) * tekrar
    uv = np.stack([uv[:, 0], d[sr]], 1)
    m.ekle(v, f, uv, m.zincir_ag(v[:, 2]), malzeme)


def dehak_yilani():
    """Omuzdan çıkan yılan: 14 kemikli zincir, ucunda engerek başı ve açılan çene."""
    BOY = 1.0
    m = zincir_modeli(BOY, 14, (("cene", "k13", (0, -0.004, BOY + 0.018)),))
    r, y, p, met = yilan_derisi(1024, 22, boya(62, 84, 44), boya(108, 122, 60), boya(26, 32, 22), boya(150, 142, 96), 3)
    m.malzeme("Yilan", r, y, p, met, koyu=0.32, yansima=0.35)
    m.malzeme("YilanGoz", duz(16, np.array([0.85, 0.12, 0.03])), puruz=0.1, isima=(1.0, 0.08, 0.01), isima_gucu=1.6)
    m.malzeme("YilanAgiz", np.clip(duz(256, boya(150, 62, 66)) * (0.6 + 0.6 * gurultu(256, 30, 4))[..., None], 0, 1), gurultu(256, 12, 5) * 2, 0.25)
    m.malzeme("YilanDis", duz(16, boya(226, 214, 186)), puruz=0.25)
    m.malzeme("YilanBebek", duz(16, boya(6, 4, 4)), puruz=0.08)
    yilan_govdesi(m, BOY + 0.012, lambda z: ara([(0, 0.052), (0.25, 0.050), (0.6, 0.040), (0.85, 0.030), (1.0, 0.026), (1.02, 0.027)], z), 20, 72, "Yilan")
    kb, kc = m.ag(1, k13=1), m.ag(1, cene=1)
    n, k = 40, 25
    t = np.linspace(0, 1, n)[:, None]
    UZ = 0.135
    en = ara([(0, 0.026), (0.15, 0.037), (0.32, 0.049), (0.45, 0.047), (0.62, 0.036), (0.82, 0.027), (0.94, 0.019), (1, 0.004)], t)
    ust = ara([(0, 0.024), (0.2, 0.029), (0.4, 0.032), (0.55, 0.031), (0.7, 0.024), (0.9, 0.017), (1, 0.006)], t)
    alt = ara([(0, 0.022), (0.2, 0.020), (0.4, 0.017), (0.7, 0.012), (0.9, 0.009), (1, 0.003)], t)
    yum = lambda q: cv2.GaussianBlur(q.astype(np.float32), (1, 7), 0, sigmaY=1.6, borderType=cv2.BORDER_REPLICATE).astype(float).reshape(-1, 1)
    en, ust, alt = yum(en), yum(ust), yum(alt)
    z = BOY + t * UZ
    # Üst çene: sırt yayı ve düz damak
    a = np.linspace(-np.pi / 2, np.pi / 2, k)[None]
    sn, cs = np.sin(a), np.cos(a)
    kas = 0.0075 * np.exp(-((np.abs(sn) - 0.80) / 0.16) ** 2) * np.exp(-((t - 0.56) / 0.13) ** 2)
    cukur = -0.0050 * np.exp(-((np.abs(sn) - 0.93) / 0.09) ** 2) * np.exp(-((t - 0.63) / 0.055) ** 2)
    x_ = np.sign(sn) * np.abs(sn) ** 0.85 * (en + cukur * 1.2 + kas * 0.4)
    y_ = np.abs(cs) ** 0.75 * ust + kas
    q = np.stack([x_, y_, z + 0 * a], -1)
    uv = np.stack(np.broadcast_arrays(a / np.pi * 0.34, t * 0.75), -1).reshape(-1, 2)
    m.ekle(q.reshape(-1, 3), izgara(n, k), uv, np.repeat(kb, n * k, 0), "Yilan")
    u = np.linspace(-1, 1, 9)[None]
    dam = np.stack([u * en, 0.003 * (1 - u ** 2) + 0 * t, z + 0 * u], -1)
    m.ekle(dam.reshape(-1, 3), izgara(n, 9), np.stack(np.broadcast_arrays(u * 0.3, t), -1).reshape(-1, 2), np.repeat(kb, n * 9, 0), "YilanAgiz")
    # Alt çene: 14 derece açık durur
    ac = np.radians(14)
    men = np.array([0, -0.004, BOY + 0.018])

    def cevir(p):
        d = p - men
        return men + np.stack([d[..., 0], d[..., 1] * np.cos(ac) - d[..., 2] * np.sin(ac), d[..., 1] * np.sin(ac) + d[..., 2] * np.cos(ac)], -1)
    ba = yumusak(0.0, 0.30, t)
    q = np.stack([np.sign(sn) * np.abs(sn) ** 0.85 * en * 0.94, -0.002 - np.abs(cs) ** 0.75 * alt, BOY + t * UZ * 0.95 + 0 * a], -1)
    q = q * (1 - ba[..., None]) + cevir(q) * ba[..., None]
    w = kb * (1 - np.repeat(ba, k, 1).reshape(-1, 1)) + kc * np.repeat(ba, k, 1).reshape(-1, 1)
    m.ekle(q.reshape(-1, 3), izgara(n, k)[:, ::-1], np.stack(np.broadcast_arrays(0.5 + a / np.pi * 0.12, t * 0.75), -1).reshape(-1, 2), w, "Yilan")
    dam = cevir(np.stack([u * en * 0.94, -0.002 - 0.004 * (1 - u ** 2) + 0 * t, BOY + t * UZ * 0.95 + 0 * u], -1)) * ba[..., None] + np.stack([u * en * 0.94, -0.002 + 0 * t * u, z + 0 * u], -1) * (1 - ba[..., None])
    m.ekle(dam.reshape(-1, 3), izgara(n, 9)[:, ::-1], np.stack(np.broadcast_arrays(u * 0.3, t), -1).reshape(-1, 2), kb * (1 - np.repeat(ba, 9, 1).reshape(-1, 1)) + kc * np.repeat(ba, 9, 1).reshape(-1, 1), "YilanAgiz")
    for yan in (1, -1):
        # Dişler, gözler, burun delikleri
        v, f, uv, _ = supur(yol([(yan * 0.013, 0.002, BOY + 0.112), (yan * 0.0135, -0.012, BOY + 0.113), (yan * 0.013, -0.024, BOY + 0.106)], 8), np.linspace(0.0030, 0.0003, 8), 8)
        m.ekle(v, f, uv, np.repeat(kb, len(v), 0), "YilanDis")
        c = np.array([yan * 0.0325, 0.0150, BOY + 0.085])
        v, f, uv = kure(c, 0.0066)
        m.ekle(v, f, uv, np.repeat(kb, len(v), 0), "YilanGoz")
        v, f, uv = kure(c + np.array([yan * 0.0050, 0.0005, 0.0018]), 0.0044, olcek=(0.55, 1.15, 0.24))
        m.ekle(v, f, uv, np.repeat(kb, len(v), 0), "YilanBebek")
        v, f, uv = kure((yan * 0.0125, 0.0135, BOY + 0.1245), 0.0022)
        m.ekle(v, f, uv, np.repeat(kb, len(v), 0), "YilanBebek")
        # Çatal dil
        o_ = cevir(np.array([[0, 0.001, BOY + 0.07], [0, 0.003, BOY + 0.125], [0, 0.000, BOY + 0.160], [yan * 0.005, 0.002, BOY + 0.178], [yan * 0.013, 0.008, BOY + 0.197]]))
        v, f, uv, _ = supur(yol(o_, 14), np.linspace(0.0030, 0.0004, 14), 6)
        m.ekle(v, f, uv, np.repeat(kc, len(v), 0), "YilanAgiz")
    m.yaz(os.path.join(KOK, "dehak_yilani.glb"), "DehakYilani", (), ())


# ---------------------------------------------------------------- Şahmaran

def sahmaran():
    sahmaran_kuyrugu()
    m = Model(os.path.join(KOK, "halk_kadin.glb"))
    b = Beden(m, ("Female_Peasant_Body",), ("Female_Peasant_Arms",), ("Female_Peasant_Legs",), ((0.7, -0.045), (0.95, -0.045), (1.1, -0.020), (1.25, -0.022), (1.40, -0.062), (1.50, -0.070)))
    bas = lambda v: m.ag(len(v), Head=1)
    r, y, p, met = damask(1024, boya(10, 66, 52), boya(28, 100, 76), 13)
    m.malzeme("SahmaranElbise", r, y, p, met, koyu=0.65, yansima=0.25)
    r, y, p, met = isleme(512, boya(10, 48, 42), boya(206, 158, 76), boya(168, 40, 40), 15)
    m.malzeme("SahmaranIsleme", r, y, p, met, koyu=0.8, yansima=0.3)
    r, y, p, met = altin(512, 16)
    m.malzeme("SahmaranAltin", r, y, p, met)
    m.malzeme("SahmaranTas", duz(16, boya(10, 112, 74)), puruz=0.1)
    m.malzeme("SahmaranInci", duz(16, boya(226, 216, 200)), puruz=0.22)
    r, y = kp.teller(1024, 4, boya(17, 13, 12), boya(48, 34, 28), 51, 230, 0.09)
    m.malzeme("SahmaranSac", r, y, 0.45, 0, 0.8, maske=True, koyu=0.4, yansima=0.2)

    n = 44
    ys = np.linspace(1.445, 0.66, n)
    el = b.govde(1.445, 0.66, n, 0.012, 97, en_cok=0.2, yumusatma=2.2)
    asagi = yumusak(0, 1, (1.0 - ys) / 0.32)[:, None]
    el.r = np.maximum(el.r, ara([(0.66, 0.285), (0.8, 0.235), (0.95, 0.185), (1.03, 0.150), (1.10, 0.115)], ys)[:, None] * (0.90 + 0.10 * np.abs(np.sin(el.acilar))[None]))
    alt_w = lambda v: np.where((v[:, 1] > 1.02)[:, None], b.ag(v), m.ag(len(v), pelvis=1))
    el_p = kumas(m, b, el, "SahmaranElbise", 0.20, ag=alt_w, kapat=(1.480, 0.062, 0.062, -0.070), kivrim=etek_kivrimi(n, el.acilar, 16, 0.022, 11) * asagi)
    s_ = lambda yy: (1.445 - np.asarray(yy)) / 0.785 * (n - 1)
    cev = np.linspace(-np.pi, np.pi, 97)
    kenar_seridi(m, el, s_(0.69), cev, "SahmaranIsleme", 0.004, alt_w, 1.5, 0.28)
    kenar_seridi(m, el, s_(np.linspace(1.44, 1.03, 26)), 0.0, "SahmaranIsleme", 0.004, alt_w, 0.20, 0.24, True)
    # Göğüs üstünde kat kat işlemeli yaka
    diki = Yuzey(el_p, el.acilar)
    for yan in (1, -1):
        sr = np.linspace(1.5, 6 + float(s_(1.06)), 44)
        kenar_seridi(m, diki, sr, yan * np.interp(sr, [1.5, 6, 6 + float(s_(1.30)), 6 + float(s_(1.06))], [0.95, 0.72, 0.42, 0.26]), "SahmaranIsleme", 0.004, alt_w, 0.10, 0.20, True)
    bel = Tup(el.orta, el.a, el.b, el.acilar, el.r)
    bel.r = np.repeat(np.maximum(el.r[int(s_(1.07)):int(s_(1.02)) + 1].max(0), 0.10)[None], n, 0)
    bel.r = np.hstack([cv2.GaussianBlur(np.hstack([bel.r[:, :-1]] * 3).astype(np.float32), (0, 0), 4)[:, 96:192], np.zeros((n, 1))]).astype(float)
    bel.r[:, -1] = bel.r[:, 0]
    kemer(m, b, bel, s_(1.045), 1.25, "SahmaranAltin", 0.006, 0.005, w=alt_w)
    c, _ = bel.yuzeyde(np.array(s_(1.045)), np.array(0.0), 0.013)
    percin(m, [c], [Z], 0.030, "SahmaranAltin", alt_w(c[None]))
    percin(m, [c + Z * 0.017], [Z], 0.015, "SahmaranTas", alt_w(c[None]))
    # Kemerden sarkan altın pullar
    for i, ac in enumerate(np.linspace(-np.pi, np.pi, 41)[:-1]):
        for j_ in range(3):
            q, yon = el.yuzeyde(np.array(s_(1.005 - j_ * 0.022)), np.array(ac), 0.014 + 0.002 * j_)
            percin(m, [q], [yon + 0 * Y], 0.0075 - 0.0012 * j_, "SahmaranAltin", alt_w(q[None]))
    a = np.linspace(-np.pi, np.pi, 49)
    t = np.linspace(0, 1, 6)[:, None]
    yaka = oval(a[None], 1.462 + 0.050 * t - 0.006 * np.cos(a[None]), 0.066 - 0.010 * t, 0.066 - 0.006 * t, -0.068 + 0.004 * t)
    m.ekle(yaka.reshape(-1, 3), izgara(6, 49), np.stack(np.broadcast_arrays(a[None] / TAU * 2, t), -1).reshape(-1, 2), m.ag(294, neck_01=0.55, spine_03=0.45), "SahmaranIsleme")
    for yan in (1, -1):
        kol = b.kol(yan, 0.095, 0.572, 30, 0.010)
        k = np.linspace(0, 1, 30)[:, None]
        kol.r = np.maximum(np.minimum(kol.r, 0.085), 0.040 * yumusak(-0.05, 0.1, k)) + yumusak(0.60, 1, k) * (0.010 + 0.030 * (1 - np.cos(kol.acilar))[None] / 2)
        kumas(m, b, kol, "SahmaranElbise", 0.20, ag=lambda v: b.ag(v, True), kivrim=0.003 * np.sin(k * 50 + 1.5 * np.sin(kol.acilar)[None]) * (1 - yumusak(0.6, 0.9, k)))
        kenar_seridi(m, kol, 27.3, np.linspace(-np.pi, np.pi, 49), "SahmaranIsleme", 0.003, lambda v: b.ag(v, True), 1.7, 0.16)
        # Küpe
        kup = np.array([yan * 0.079, 1.592, -0.072])
        for i in range(4):
            percin(m, [kup - Y * 0.011 * i], [X * yan], 0.0050 - 0.0004 * i, "SahmaranInci" if i % 2 else "SahmaranAltin", bas(kup[None]))

    # Saç: hazır saçın üstüne beline inen tutamlar
    rn = np.random.default_rng(19)
    yol_, en, no = [], [], []
    for kat in range(4):
        for ac in np.linspace(1.30, TAU - 1.30, 30) + rn.normal(0, 0.03, 30):
            yon = np.array([np.sin(ac), 0, np.cos(ac)])
            c = oval(np.array([ac]), np.array([1.700 - 0.022 * kat]), 0.088, 0.105, -0.055, 0.004 * (4 - kat))[0]
            arka = max(0.0, -np.cos(ac))
            uz = (0.40 + 0.30 * arka) * rn.uniform(0.9, 1.06)
            sirt_z = -0.165 - 0.02 * rn.uniform(0, 1)
            x_ = yon[0] * 0.115
            yol_.append([c, c + yon * 0.012 - Y * 0.09, [x_, 1.46, -0.075 + yon[2] * 0.105], [x_ * 1.02, 1.34, min(sirt_z + 0.02, -0.12 + yon[2] * 0.08)],
                         [x_ * 0.95 + rn.normal(0, 0.012), 1.70 - uz, sirt_z + 0.015 * np.sin(kat)]])
            en.append(0.046); no.append(yon * [1, 1, 1.3])

    def sac_ag(v):
        k = yumusak(0, 1, (v[:, 1] - 1.40) / 0.16)[:, None]
        g = yumusak(0, 1, (v[:, 1] - 1.10) / 0.22)[:, None]
        return m.ag(len(v), Head=1) * k + (m.ag(len(v), spine_03=1) * g + m.ag(len(v), spine_02=1) * (1 - g)) * (1 - k)
    tutam(m, yol_, en, no, "SahmaranSac", 20, sac_ag, n=11)
    tac(m, "SahmaranAltin", "SahmaranTas", bas, 0.096, 0.117, -0.055, 1.688, 15, 0.020, 0.036, 0.020, 0.10, 4, 0.022)
    # Alnında inci dizisi
    ac = np.linspace(-1.25, 1.25, 27)
    yr = oval(ac, 1.683 - 0.006 * np.abs(np.sin(ac * 5.03)), 0.092, 0.113, -0.055, 0.003)
    percin(m, yr, yr - np.array([0, 1.683, -0.055]), 0.0040, "SahmaranInci", bas(yr))

    def yuz(c, yer):
        c = leke(c, yer, (0.036, 1.647, 0.015), (0.022, 0.0065, 0.05), np.array([0.30, 0.24, 0.24]), 0.80)
        c = leke(c, yer, (0.036, 1.655, 0.015), (0.022, 0.006, 0.05), np.array([0.60, 0.80, 0.74]), 0.7)
        c = leke(c, yer, (0.050, 1.612, 0.0), (0.018, 0.014, 0.05), np.array([1.10, 0.86, 0.84]), 0.45)
        return c
    def eller(c, yer):
        # Bilekten sonrası çıplak el, öncesi elbisenin altında kalan yeşil yen
        ton = np.array([0.66, 0.45, 0.32])
        ay = c.mean(-1, keepdims=True)
        el_ = np.clip(ton * (0.72 + 1.6 * ay), 0, 1)
        return karis(np.broadcast_to(boya(10, 58, 46), c.shape) * (0.6 + ay), el_, (np.abs(yer[..., 0]) > 0.560).astype(np.float32))
    m.yaz(os.path.join(KOK, "sahmaran.glb"), "Sahmaran_Body", ("Eyebrows", "Eyes", "Superhero_Female", "Hair_Long", "Female_Peasant_Arms"), ("Idle_Loop", "Idle_Talking_Loop"),
          {"T_Superhero_Female_Dark_BaseColor": yuz_boyasi(m, "Superhero_Female", yuz), "T_Hair_2_BaseColor": koyu_kil((0.085, 0.062, 0.055)),
           "T_Peasant_BaseColor": yuz_boyasi(m, "Female_Peasant_Arms", eller),
           "T_Eye_Brown": lambda g: hsv(g, lambda h, s, v: (np.where(s > 0.25, 0.30, h), s, np.clip(v * 1.15, 0, 1)))})


def sahmaran_kuyrugu():
    """Belden aşağı yılan: 48 kemikli zincir; oyunda kuyunun yanında kıvrılır."""
    BOY = 6.4
    m = zincir_modeli(BOY, 48)
    r, y, p, met = yilan_derisi(1024, 24, boya(20, 92, 62), boya(78, 124, 62), boya(188, 146, 62), boya(206, 182, 122), 23)
    m.malzeme("SahmaranPul", r, y, p, met, koyu=0.5, yansima=0.4)
    yilan_govdesi(m, BOY, lambda z: ara([(0, 0.088), (0.14, 0.108), (0.34, 0.145), (0.6, 0.162), (1.2, 0.160), (2.6, 0.140), (4.2, 0.095), (5.6, 0.045), (6.3, 0.012), (6.4, 0.004)], z), 28, 220, "SahmaranPul")
    m.yaz(os.path.join(KOK, "sahmaran_kuyrugu.glb"), "SahmaranKuyrugu", (), ())


# ---------------------------------------------------------------- Deri Ustası

def deri_ustasi():
    m = Model(os.path.join(KOK, "halk_erkek.glb"))
    b = Beden(m, ("Male_Peasant_Body",), ("Male_Peasant_Arms", "Male_Peasant_Body", "Skin_Arms"), ("Male_Peasant_Legs",))
    bas = lambda v: m.ag(len(v), Head=1)
    r, y = bez_dokusu(1024, boya(84, 86, 46), 150, 3, 0.3)
    m.malzeme("UstaYelek", r, y, 0.88, koyu=0.65, yansima=0.2)
    r, y, p, met = isleme(512, boya(72, 74, 40), boya(196, 150, 78), boya(128, 30, 34), 25)
    m.malzeme("UstaIsleme", r, y, p, met * 0.3)
    r, y, p = deri_dokusu(1024, boya(98, 60, 34), 27)
    m.malzeme("UstaDeri", r, y, p, koyu=0.5, yansima=0.3)
    # Puşi: bordo zemin, ince siyah ve açık kareler
    gb = 1024
    yy_, xx_ = np.mgrid[0:gb, 0:gb].astype(np.float32) / gb * 22
    kare = ((np.abs((xx_ % 1) - 0.5) < 0.10) | (np.abs((yy_ % 1) - 0.5) < 0.10)).astype(np.float32)
    ben = ((np.abs(((xx_ + 0.5) % 1) - 0.5) + np.abs(((yy_ + 0.5) % 1) - 0.5)) < 0.20).astype(np.float32)
    r, y = bez_dokusu(gb, boya(104, 20, 30), 170, 29, 0.2)
    r = karis(r, r * 0.38, kare * 0.6)
    r = karis(r, duz(gb, boya(190, 170, 150)) * (0.7 + 0.3 * kp.dokuma(gb, 170, 4))[..., None], ben * 0.32)
    m.malzeme("UstaPusi", np.clip(r, 0, 1), y, 0.92, koyu=0.5, yansima=0.15)
    # Kuşak: yollu yün
    y0 = np.mgrid[0:512, 0:512][0].astype(np.float32) / 512
    r, y = bez_dokusu(512, boya(150, 128, 92), 60, 31, 0.2)
    yol_r = (np.abs(((y0 * 6) % 1) - 0.5) < 0.22).astype(np.float32)
    m.malzeme("UstaKusak", karis(r, r * np.array([0.72, 0.20, 0.22]), yol_r), y * 1.5, 0.95, koyu=0.75, yansima=0.2)
    r, y = kp.teller(1024, 4, boya(26, 20, 17), boya(66, 52, 44), 61, 220, 0.10)
    m.malzeme("UstaBiyik", r, y, 0.6, 0, 0.8, maske=True, koyu=0.45, yansima=0.15)
    r, y, p, met = kp.demir(512, 33, boya(110, 108, 106), boya(190, 188, 184))
    m.malzeme("UstaCelik", r, y, p * 0.7, met)

    n = 36
    # Yelek: önü açık
    yel = b.govde(1.465, 0.90, n, 0.013, 97, aralik=(0.30, TAU - 0.30), en_cok=0.205)
    ys = np.linspace(1.465, 0.90, n)
    yel.r = np.maximum(yel.r, ara([(0.9, 0.158), (1.05, 0.128), (1.15, 0.12)], ys)[:, None]) + 0.012 * yumusak(0, 1, (1.05 - ys) / 0.15)[:, None]
    dikili = kumas(m, b, yel, "UstaYelek", 0.30, kapat=(1.522, 0.092, 0.096, -0.040), kalin=0.005, ustunde=0.012)
    yel = Yuzey(dikili, yel.acilar)
    s_ = lambda yy: 6 + (1.465 - np.asarray(yy)) / 0.565 * (n - 1)
    for a0 in (0.37, TAU - 0.37):
        kenar_seridi(m, yel, np.concatenate([np.linspace(0.3, 5.5, 8), s_(np.linspace(1.46, 0.91, 36))]), a0, "UstaIsleme", 0.0095, b.ag, 0.07, 0.17, True)
        kenar_seridi(m, yel, s_(np.linspace(1.36, 1.10, 18)), a0 + (0.30 if a0 < 1 else -0.30), "UstaIsleme", 0.0095, b.ag, 0.10, 0.17, True)
    kenar_seridi(m, yel, s_(0.925), np.linspace(0.32, TAU - 0.32, 90), "UstaIsleme", 0.0095, b.ag, 1.1, 0.17)

    # Kuşak: üst üste sarılı üç kat
    for i, (yy, ek) in enumerate(((1.075, 0.016), (1.045, 0.021), (1.012, 0.017))):
        tam = b.govde(1.12, 0.96, 12, 0.012, 97)
        tam.r = tam.r + 0.006 * np.sin(tam.acilar * 2 + i)[None]
        kemer(m, b, tam, (1.12 - yy) / 0.16 * 11 + 0 * i, 1.75, "UstaKusak", ek, 0.010, olcek=0.20)

    # Deri önlük: göğüsten dize
    n = 40
    on = b.govde(1.32, 0.46, n, 0.030, 41, aralik=(-1.12, 1.12), en_cok=0.24)
    ys = np.linspace(1.32, 0.46, n)
    on.r = np.maximum(on.r, ara([(0.46, 0.235), (0.8, 0.205), (1.0, 0.178), (1.1, 0.165), (1.32, 0.12)], ys)[:, None])
    on.r = cv2.GaussianBlur(on.r.astype(np.float32), (0, 0), 2.2, borderType=cv2.BORDER_REPLICATE).astype(float)
    yari = ara([(0.46, 1.0), (0.98, 1.08), (1.06, 0.98), (1.14, 0.72), (1.32, 0.60)], ys)[:, None]
    q, _ = on.yuzeyde(np.arange(n)[:, None] * np.ones((1, 41)), np.linspace(-1, 1, 41)[None] * yari, 0.004 * np.sin(np.linspace(-1, 1, 41) * 9)[None] * yumusak(0, 1, (0.95 - ys) / 0.4)[:, None])
    on_ag = lambda v: np.where((v[:, 1] > 1.0)[:, None], b.ag(v), b.etek_ag(v, 0.98, 0.5, 0.92, 0.25))
    v, f, sr = kalinlik(q.reshape(-1, 3), n, 41, 0.005)
    m.ekle(v, f, izgara_uv(q, 0.42)[sr], on_ag(v), "UstaDeri")
    # Kenar dikişi
    for kk in (1.6, 38.4):
        ic = np.array([np.interp(kk, np.arange(41), q[i, :, e]) for i in range(n) for e in range(3)]).reshape(n, 3)
        d = yol(ic, 70) + Z * 0.0025
        percin(m, d, np.tile(Z, (70, 1)), 0.0024, "UstaKusak", on_ag(d))
    # Cep
    s0 = np.linspace((1.32 - 0.84) / 0.86 * 39, (1.32 - 0.68) / 0.86 * 39, 8)[:, None] * np.ones((1, 12))
    c, _ = on.yuzeyde(s0, np.linspace(-0.42, 0.42, 12)[None] * np.ones((8, 1)), 0.010 + 0.007 * np.sin(np.linspace(0.1, 3.0, 12))[None] * np.ones((8, 1)))
    v, f, sr = kalinlik(c.reshape(-1, 3), 8, 12, 0.004)
    m.ekle(v, f, izgara_uv(c, 0.3)[sr], on_ag(v), "UstaDeri")
    # Boyun askısı ve bel bağı
    for yan in (1, -1):
        k0 = q[0, 38 if yan > 0 else 2]
        hat = yol([k0 + Z * 0.003, [yan * 0.088, 1.42, 0.075], [yan * 0.092, 1.488, 0.005], [yan * 0.070, 1.512, -0.070], [0, 1.505, -0.118]], 30)
        # Askı gövdenin üstünde dursun
        o = np.stack([0 * hat[:, 0], hat[:, 1], np.interp(hat[:, 1], [1.3, 1.45, 1.56], [-0.02, -0.045, -0.03])], 1)
        d = hat - o
        r0 = kp.isin(o, birim(d), np.vstack([b.v, dikili.reshape(-1, 3)]), np.vstack([b.gf, izgara(*dikili.shape[:2]) + len(b.v)]))
        hat = o + birim(d) * np.maximum(np.linalg.norm(d, axis=1), np.nan_to_num(r0, nan=0) + 0.008)[:, None]
        t_ = birim(np.gradient(hat, axis=0)); dis = birim(hat - o); y_ = np.cross(t_, dis)
        gr = np.stack([hat + y_ * e for e in (-0.012, 0, 0.012)], 1)
        v, f, sr = kalinlik(gr.reshape(-1, 3), 30, 3, 0.003)
        m.ekle(v, f, izgara_uv(gr, 0.3)[sr], b.ag(v), "UstaDeri")

    # Puşi: başa sarılı, ensede ucu sarkar
    n, k = 46, 121
    t, a = np.linspace(0, 1, n)[:, None], np.linspace(-np.pi, np.pi, k)[None]
    yer = 1.722 - 0.030 * (1 - np.cos(a)) / 2
    tep = 1.838
    y_ = yer + (tep - yer) * t
    dar = (1 - np.clip((t - 0.18) / 0.82, 0, 1) ** 2.3) ** 0.55
    faz = t * 2.3 + 0.95 * np.sin(a * 0.5 + 0.4) ** 2 + 0.30 * np.sin(a + 0.5) + 0.10 * np.sin(3 * a + 5 * t)
    kat = np.abs(np.sin(np.pi * faz)) ** 0.55
    ince = gurultu(256, 30, 41, 3)[(t * 200).astype(int) % 256, ((a + np.pi) / TAU * 255).astype(int) % 256]
    kal = 0.010 + 0.016 * np.sin(np.pi * np.clip(t * 1.5, 0, 1)) + 0.012 * kat + 0.003 * np.sin(faz * 15 + a * 3) * kat + 0.004 * (ince - 0.5)
    p = oval(a, y_, 0.090, 0.112, -0.014, kal)
    p[..., 0] *= dar
    p[..., 2] = -0.014 + (p[..., 2] + 0.014) * dar
    p[:, -1] = p[:, 0]
    uv = np.stack(np.broadcast_arrays(a / TAU * 2 + 0.12 * faz, t * 0.55 + 0.03 * np.sin(2 * a)), -1).reshape(-1, 2)
    m.ekle(p.reshape(-1, 3), izgara(n, k), uv, bas(p.reshape(-1, 3)), "UstaPusi")
    # Alt kenarın içe dönüşü
    ic = oval(a, yer + 0 * a, 0.084, 0.106, -0.014)
    al = np.concatenate([p[:1], ic.reshape(1, k, 3)])
    m.ekle(al.reshape(-1, 3), izgara(2, k), np.stack(np.broadcast_arrays(a / TAU * 1.6, np.array([[0], [0.03]])), -1).reshape(-1, 2), bas(al.reshape(-1, 3)), "UstaPusi")
    for x0, uz, en_ in ((0.022, 0.20, 0.040), (-0.020, 0.25, 0.036)):
        t_ = np.linspace(0, 1, 16)[:, None]
        u = np.linspace(-1, 1, 9)[None]
        z_ = ara([(0, -0.128), (0.25, -0.150), (0.6, -0.142), (1, -0.170)], t_)
        g = np.stack([x0 * (1 + t_) + u * en_ * (0.6 + 0.5 * t_), 1.722 - uz * t_ - 0.004 * u ** 2, z_ + 0.007 * np.sin(u * 7 + x0 * 90) * (0.4 + t_)], -1)
        wb = yumusak(0, 1, (g[..., 1].reshape(-1) - 1.50) / 0.15)[:, None]
        m.ekle(g.reshape(-1, 3), izgara(16, 9), np.stack(np.broadcast_arrays(u * 0.10, t_ * 0.35), -1).reshape(-1, 2), m.ag(144, Head=1) * wb + m.ag(144, spine_03=1) * (1 - wb), "UstaPusi")

    # Bıyık: gür, uçları aşağı
    rn = np.random.default_rng(43)
    yol_, en, no = [], [], []
    for yan in (1, -1):
        for kat in range(3):
            for i in range(20):
                u = i / 19
                c = np.array([yan * (0.001 + 0.024 * u), 1.6475 - 0.0030 * kat - 0.0040 * u ** 2, 0.0995 - 0.0010 * kat - 0.013 * u ** 2])
                uz = rn.uniform(0.020, 0.030) * (0.75 + 0.5 * u)
                yol_.append([c, c + np.array([yan * uz * 0.45, -0.0045, 0.0045 - 0.004 * u]), c + np.array([yan * uz * 0.85, -0.012 - 0.004 * u, -0.004 - 0.006 * u]), c + np.array([yan * uz * 1.05, -0.021 - 0.009 * u, -0.012 - 0.006 * u])])
                en.append(0.0105); no.append([yan * 0.35, 0.35, 1])
    tutam(m, yol_, en, no, "UstaBiyik", 44, bas)

    # Sağ elinde yarım ay saraç bıçağı
    ind, ser, ort_ = m.yer["index_01_r"], m.yer["pinky_01_r"], m.yer["middle_01_r"]
    ek = birim(ind - ser)
    avuc = ort_ + np.array([-0.030, -0.030, 0])
    el = m.ag(1, hand_r=1)
    v, f, uv, _ = supur(np.linspace(avuc - ek * 0.055, avuc + ek * 0.060, 10), 0.0125 * np.array([.7, 1, 1.05, 1, .92, .92, 1, 1.05, .95, .8]), 12)
    m.ekle(v, f, uv, np.repeat(el, len(v), 0), "UstaDeri")
    v, f, uv, _ = supur(np.linspace(avuc + ek * 0.055, avuc + ek * 0.090, 5), np.full(5, 0.0055), 8)
    m.ekle(v, f, uv, np.repeat(el, len(v), 0), "UstaCelik")
    yan_ = birim(np.cross(ek, Y))
    th = np.linspace(-1.25, 1.25, 21)
    o = avuc + ek * 0.075
    dis = np.stack([o + ek * np.cos(q) * 0.055 + yan_ * np.sin(q) * 0.055 for q in th])
    ic_ = np.stack([o + ek * (0.010 + 0.008 * np.cos(q)) + yan_ * np.sin(q) * 0.047 for q in th])
    gr = np.stack([ic_, ic_ * 0.5 + dis * 0.5, dis])
    v, f, sr = kalinlik(gr.reshape(-1, 3), 3, 21, 0.0022)
    m.ekle(v, f, np.stack(np.meshgrid(th * 0.1, np.array([0, .05, .1])), -1).reshape(-1, 2)[sr], np.repeat(el, len(v), 0), "UstaCelik")

    def yuz(c, yer):
        c = leke(c, yer, (0.034, 1.685, 0.088), (0.022, 0.008, 0.05), np.array([0.72, 0.62, 0.60]), 0.6)
        c = leke(c, yer, (0.03, 1.60, 0.07), (0.05, 0.030, 0.06), np.array([0.74, 0.72, 0.74]), 0.55)
        for q in (1.700, 1.694, 1.688):
            cz = np.exp(-((yer[..., 1] - q - (np.abs(yer[..., 0]) - 0.058) * (q - 1.694) * 60) / 0.0008) ** 2) * (np.abs(np.abs(yer[..., 0]) - 0.060) < 0.009) * (yer[..., 2] > 0.03)
            c = karis(c, c * 0.86, cz)
        return c
    m.yaz(os.path.join(KOK, "deri_ustasi.glb"), "DeriUstasi_Body", ("Male_Peasant_Arms", "Male_Peasant_Body", "Male_Peasant_Feet", "Male_Peasant_Legs", "Face", "Face.001", "Sphere.005_Retopology.004", "Cylinder.002", "Skin_Arms"),
          ("Idle_Loop", "Walk_Loop", "Jog_Fwd_Loop", "Sprint_Loop", "Jump_Loop", "Idle_Talking_Loop", "Dance_Loop"),
          {"T_Superhero_Male_Dark": yuz_boyasi(m, "Sphere.005_Retopology.004", yuz), "T_Hair_1_BaseColor": koyu_kil((0.11, 0.085, 0.07)),
           "T_Peasant_BaseColor": lambda g: hsv(g, lambda h, s, v: (np.where((h > 0.09) & (h < 0.2) & (s > 0.55), 0.065, h), np.where(s > 0.55, s * 0.75, s), np.where((h > 0.09) & (h < 0.2) & (s > 0.55), v * 0.62, v)))})


if __name__ == "__main__":
    for ad in sys.argv[1:] or ("dehak", "dew", "sahmaran", "deri_ustasi"):
        globals()[ad]()
