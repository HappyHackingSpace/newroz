"""
Günlük hayat sahnelerinin hareketlerini (bakırcı, demirci, dengbêj, tandır...) hesaplar.

Karakterlerin iskeleti Kaynaklar/Modeller/*.glb'den okunur. Her sahne, elin ve ayağın nereye değeceğini
ölçüyle söyler; kol ve bacaklar buna göre çözülür. Böylece çekiç tam bakıra, ayak tam yere gelir.
Sonuç Saved/Hayat altına JSON olarak yazılır, Araclar/hayat_aktar.py oradan Unreal'a alır.

  pip install numpy
  python Araclar/hayat_canlandirma.py [klip...]

Eksenler glTF'teki gibi, metre: x karakterin solu, y yukarı, z önü; başlangıç noktası ayaklarının ortası.
"""
import json
import math
import os
import struct
import sys

import numpy as np

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODELLER = os.path.join(KOK, "Kaynaklar", "Modeller")
CIKTI = os.path.join(KOK, "Saved", "Hayat")
FPS = 30


# --- Dönüş ve eğri yardımcıları ---

def v(*a):
    return np.array(a, float)


def birim(a):
    a = np.asarray(a, float)
    return a / max(np.linalg.norm(a), 1e-9)


def don(eksen, derece):
    x, y, z = birim(eksen)
    c, s = math.cos(math.radians(derece)), math.sin(math.radians(derece))
    k = 1 - c
    return np.array([[c + x * x * k, x * y * k - z * s, x * z * k + y * s],
                     [y * x * k + z * s, c + y * y * k, y * z * k - x * s],
                     [z * x * k - y * s, z * y * k + x * s, c + z * z * k]])


def euler(egim=0.0, yana=0.0, yatma=0.0):
    """egim öne, yana sola, yatma sağa (derece)."""
    return don((0, 1, 0), yana) @ don((1, 0, 0), egim) @ don((0, 0, 1), yatma)


def q2m(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def m2q(m):
    t = np.trace(m)
    if t > 0:
        s = math.sqrt(t + 1) * 2
        q = [(m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, s / 4]
    else:
        i = int(np.argmax(np.diag(m)))
        j, k = (i + 1) % 3, (i + 2) % 3
        s = math.sqrt(max(1 + m[i, i] - m[j, j] - m[k, k], 1e-12)) * 2
        q = [0, 0, 0, (m[k, j] - m[j, k]) / s]
        q[i] = s / 4
        q[j] = (m[j, i] + m[i, j]) / s
        q[k] = (m[k, i] + m[i, k]) / s
    q = np.array(q)
    return q / np.linalg.norm(q)


def eksenler(y, z):
    """Y'si verilen yöne, Z'si olabildiğince öteki yöne bakan dönüş."""
    y = birim(y)
    z = birim(np.asarray(z, float) - y * np.dot(y, z))
    return np.column_stack([np.cross(y, z), y, z])


def yumusak(u):
    return u * u * (3 - 2 * u)


def egri(t, sure, *dugumler):
    """Başa dönen eğri. Düğüm: (an, değer) ya da (an, değer, 'vur'); 'vur' bu düğüme hızlanarak gelir, 'sek' yavaşlayarak."""
    d = sorted(dugumler, key=lambda k: k[0])
    t = t % sure
    sonraki = next((i for i, k in enumerate(d) if k[0] > t), len(d))
    a, b = d[sonraki - 1], d[sonraki % len(d)]
    ta = a[0] - (sure if sonraki == 0 else 0)
    tb = b[0] + (sure if sonraki == len(d) else 0)
    u = (t - ta) / max(tb - ta, 1e-6)
    tur = b[2] if len(b) > 2 else ""
    u = u ** 2.4 if tur == "vur" else 1 - (1 - u) ** 2 if tur == "sek" else yumusak(u)
    return np.asarray(a[1], float) * (1 - u) + np.asarray(b[1], float) * u


def dalga(t, sure, kat=1, evre=0.0):
    return math.sin(2 * math.pi * (kat * t / sure + evre))


# --- İskelet ---

# Çocuklar büyüklerin modelini giyer; sahnede küçültülür (hayat.json, boy). Çocukta baş gövdeye göre büyük, omuz dardır.
COCUK_BAS = 1.30
COCUK_OMUZ = {"clavicle_l": 0.80, "clavicle_r": 0.80, "upperarm_l": 0.84, "upperarm_r": 0.84}


class Iskelet:
    def __init__(self, ad):
        self.cocuk = ad.startswith("cocuk_")
        ad = ad.replace("cocuk_", "halk_")
        self.ad = ad
        with open(os.path.join(MODELLER, ad + ".glb"), "rb") as f:
            ham = f.read()
        n = struct.unpack("<I", ham[12:16])[0]
        g = json.loads(ham[20:20 + n])
        ikili = ham[20 + n + 8:]
        self.g, self.ikili = g, ikili
        dugum = g["nodes"]
        ust = {c: i for i, d in enumerate(dugum) for c in d.get("children", [])}
        deri = g["skins"][0]
        a = g["accessors"][deri["inverseBindMatrices"]]
        gor = g["bufferViews"][a["bufferView"]]
        bas = gor.get("byteOffset", 0) + a.get("byteOffset", 0)
        ters = np.frombuffer(ikili, np.float32, 16 * a["count"], bas).reshape(-1, 4, 4).transpose(0, 2, 1).astype(float)
        baglama = {j: np.linalg.inv(m) for j, m in zip(deri["joints"], ters)}

        # Kökten uca sıralı
        sira, isim = [], {}
        kalan = list(deri["joints"])
        while kalan:
            for j in list(kalan):
                if ust.get(j) not in kalan:
                    sira.append(j)
                    kalan.remove(j)
        self.kemik = [dugum[j]["name"] for j in sira]
        no = {j: i for i, j in enumerate(sira)}
        self.ust = [no.get(ust.get(j), -1) for j in sira]
        self.no = {ad: i for i, ad in enumerate(self.kemik)}
        self.R0 = np.array([baglama[j][:3, :3] / np.linalg.norm(baglama[j][:3, :3], axis=0) for j in sira])
        self.p0 = np.array([baglama[j][:3, 3] for j in sira])
        self.yerelR, self.yerelp = [], []
        for i, u in enumerate(self.ust):
            if u < 0:
                self.yerelR.append(self.R0[i])
                self.yerelp.append(self.p0[i])
            else:
                self.yerelR.append(self.R0[u].T @ self.R0[i])
                self.yerelp.append(self.R0[u].T @ (self.p0[i] - self.p0[u]))
        if self.cocuk:
            for ad_, k in COCUK_OMUZ.items():
                self.yerelp[self.no[ad_]] = self.yerelp[self.no[ad_]] * k
            for i, u in enumerate(self.ust):
                if u >= 0:
                    self.p0[i] = self.p0[u] + self.R0[u] @ self.yerelp[i]
        self.boy = lambda a, b: float(np.linalg.norm(self.p0[self.no[a]] - self.p0[self.no[b]]))
        self.kol = (self.boy("upperarm_l", "lowerarm_l"), self.boy("lowerarm_l", "hand_l"))
        self.bacak = (self.boy("thigh_l", "calf_l"), self.boy("calf_l", "foot_l"))
        self.bilek = float(self.p0[self.no["foot_l"]][1])

    def oku(self, i):
        """glb'deki i numaralı dizi."""
        a = self.g["accessors"][i]
        gor = self.g["bufferViews"][a["bufferView"]]
        en = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[a["type"]]
        return np.frombuffer(self.ikili, np.float32, en * a["count"], gor.get("byteOffset", 0) + a.get("byteOffset", 0)).reshape(-1, en).astype(float)

    def hazir_klip(self, ad):
        """glb'deki bir hareketin yerel konum ve dönüşleri, saniyede FPS kare."""
        c = next(x for x in self.g["animations"] if x["name"] == ad)
        dugum = self.g["nodes"]
        no = {i: self.no[d["name"]] for i, d in enumerate(dugum) if d.get("name") in self.no}
        kanal = [(no[k["target"]["node"]], k["target"]["path"], c["samplers"][k["sampler"]]) for k in c["channels"] if k["target"]["node"] in no]
        sure = max(self.oku(x["input"])[-1, 0] for _, _, x in kanal)
        n = round(sure * FPS)
        yer = np.tile(np.array(self.yerelp), (n + 1, 1, 1))
        q = np.tile(np.array([m2q(r) for r in self.yerelR]), (n + 1, 1, 1))
        for i, yol, x in kanal:
            t, d = self.oku(x["input"])[:, 0], self.oku(x["output"])
            if yol == "scale":
                continue
            for f in range(n + 1):
                an = min(f / FPS, t[-1])
                j = min(max(int(np.searchsorted(t, an, side="right")) - 1, 0), len(t) - 1)
                k = min(j + 1, len(t) - 1)
                u = (an - t[j]) / (t[k] - t[j]) if k > j else 0.0
                b = d[k] if yol != "rotation" or np.dot(d[j], d[k]) >= 0 else -d[k]
                deger = d[j] * (1 - u) + b * u
                if yol == "rotation":
                    q[f, i] = deger / np.linalg.norm(deger)
                else:
                    yer[f, i] = deger * (COCUK_OMUZ.get(self.kemik[i], 1.0) if self.cocuk else 1.0)
        return yer, q


class Durus:
    """Bir karenin duruşu: gövde sayılarla, el ve ayaklar hedefle verilir."""

    def __init__(self, isk):
        self.bilek = isk.bilek
        self.legen = v(0, 0.97, 0)
        self.legen_don = np.eye(3)
        self.bel = (0, 0, 0)
        self.boyun = (0, 0, 0)
        self.uzan = v(0, 0, 0)  # el yetişmeyince gövdenin eklediği eğilme
        self.bak = None
        self.bak_pay = 0.75
        self.omuz = {"l": (0, 0), "r": (0, 0)}  # öne, yukarı
        self.ayak = {}
        self.diz = {}
        self.el = {}
        self.basta = {}  # başa değen el: (yer, parmak yönü, avuç yönü, pay), başın kendi eksenlerinde
        self.dirsek = {"l": v(0.6, -0.8, -0.5), "r": v(-0.6, -0.8, -0.5)}
        self.parmak = {"l": 0.35, "r": 0.35}
        self.basparmak = {"l": 0.3, "r": 0.3}
        self.buyume = {}

    def ayak_koy(self, yan, x, z, y=0.0, yon=0.0, topuk=0.0, diz=None):
        """Tabanı yere düz basan ayak; yon burnun sola dönüşü, topuk kalkışı (derece)."""
        self.ayak[yan] = (v(x, y, z), euler(topuk, yon))
        self.diz[yan] = diz if diz is not None else v(math.sin(math.radians(yon)) * 0.6 + x * 0.6, 0.3, 1)


AVUC = 0.032   # bilek–parmak ekseninden avuca
KAVRAMA = 0.088  # bilekten kavrama ortasına


def el_hedefi(yan, nokta, parmak_yonu, basparmak_yonu, avuc=AVUC, ileri=KAVRAMA):
    """Kavradığı nokta verilen elin bilek yeri ve dönüşü. Başparmak yönü sapın baş tarafıdır."""
    R = eksenler(parmak_yonu, basparmak_yonu)
    isaret = 1 if yan == "l" else -1
    return np.asarray(nokta, float) - R @ v(isaret * avuc, ileri, 0), R


def avuc_hedefi(yan, nokta, parmak_yonu, avuc_yonu, avuc=0.022, ileri=0.10):
    """Avucu bir yüzeye değen el: avuc_yonu yüzeye doğru."""
    y = birim(parmak_yonu)
    x = np.asarray(avuc_yonu, float)
    x = birim(x - y * np.dot(x, y)) * (1 if yan == "l" else -1)
    R = np.column_stack([x, y, np.cross(x, y)])
    isaret = 1 if yan == "l" else -1
    return np.asarray(nokta, float) - R @ v(isaret * avuc, ileri, 0), R


def coz(isk, d, uyari):
    """Duruşu çözer. El hedefine yetişmiyorsa gövde omuzu oraya götürecek kadar eğilir."""
    asil = dict(d.el)
    for tur in range(16):
        eksik = {}
        if tur and d.basta:
            B = R[isk.no["Head"]] @ isk.R0[isk.no["Head"]].T
            for yan, (yer, parmak, avuc, pay) in d.basta.items():
                hedef = avuc_hedefi(yan, p[isk.no["Head"]] + B @ v(*yer), B @ v(*parmak), B @ v(*avuc), 0.022, 0.13)
                d.el[yan] = kar(asil[yan], hedef, pay)
        R, p = _coz(isk, d, dict(uyari), eksik)
        if tur and not eksik or eksik and max(np.linalg.norm(e) for e in eksik.values()) < 0.002:
            break
        kok = p[isk.no["spine_01"]]
        for ust, e in eksik.items():
            kol = p[isk.no[ust]] - kok
            d.uzan = d.uzan + np.cross(kol, e) / np.dot(kol, kol) * 0.8
    return _coz(isk, d, uyari, {})


def _coz(isk, d, uyari, eksik):
    n = len(isk.kemik)
    R, p = np.zeros((n, 3, 3)), np.zeros((n, 3))
    ek = {}
    bel = euler(*[a / 3 for a in d.bel])
    uzan = don(d.uzan, math.degrees(np.linalg.norm(d.uzan)) / 3) if np.linalg.norm(d.uzan) > 1e-6 else np.eye(3)
    boyun = euler(*[a / 2 for a in d.boyun])
    govde = d.legen_don

    def yerlestir(i):
        u = isk.ust[i]
        if u < 0:
            R[i], p[i] = isk.R0[i], isk.p0[i]
        else:
            R[i] = R[u] @ isk.yerelR[i]
            p[i] = p[u] + R[u] @ (isk.yerelp[i] * d.buyume.get(isk.kemik[u] + ">", 1.0))

    def uzuv(ust, alt, uc, hedef, hedefR, yon, boylar):
        a, b = boylar
        S = p[isk.no[ust]]
        fark = hedef - S
        uz = np.linalg.norm(fark)
        if uz > (a + b) * 0.999:
            if uz - (a + b) > uyari.get(ust, (0, 0))[0]:
                uyari[ust] = (uz - (a + b), uyari["kare"])
            uz = (a + b) * 0.999
        if ust.startswith("upper") and np.linalg.norm(fark) > (a + b) * 0.985:
            eksik[ust] = birim(fark) * (np.linalg.norm(fark) - (a + b) * 0.985)
        eks = birim(fark)
        cosA = np.clip((a * a + uz * uz - b * b) / (2 * a * uz), -1, 1)
        dik = np.asarray(yon, float)
        dik = birim(dik - eks * np.dot(dik, eks))
        E = S + eks * a * cosA + dik * a * math.sqrt(1 - cosA * cosA)
        W = S + eks * uz
        y1, y2 = birim(E - S), birim(W - E)
        z = y2 - y1 * np.dot(y1, y2)
        # Uzuv dümdüzse bükülme yönü direkten gelir
        z = birim(z) if np.linalg.norm(z) > 1e-3 else -dik
        x = np.cross(y1, z)
        i, j, k = isk.no[ust], isk.no[alt], isk.no[uc]
        R[i] = np.column_stack([x, y1, z])
        p[j] = E
        R[j] = np.column_stack([x, y2, np.cross(x, y2)])
        p[k] = W
        R[k] = hedefR
        if uc.startswith("hand"):
            # Bileğin burulmasının yarıdan çoğunu önkol taşır, yoksa deri bilekte düğümlenir
            goreli = R[j].T @ hedefR
            bur = math.degrees(math.atan2(goreli[0, 2] - goreli[2, 0], goreli[0, 0] + goreli[2, 2]))
            uyari[uc + "_burulma"] = max(uyari.get(uc + "_burulma", 0), abs(bur))
            R[j] = R[j] @ don((0, 1, 0), bur * 0.6)
            bukul = math.degrees(math.acos(np.clip(np.dot(y2, hedefR[:, 1]), -1, 1)))
            uyari[uc + "_bukulme"] = max(uyari.get(uc + "_bukulme", 0), bukul)
        return W

    cozulen = set()
    for i, ad in enumerate(isk.kemik):
        if ad in cozulen:
            continue
        yerlestir(i)
        if ad == "pelvis":
            p[i] = d.legen
            R[i] = govde @ isk.R0[i]
        elif ad.startswith("spine_0"):
            # Eklenen eğim gövdenin kendi eksenlerinde
            R[i] = uzan @ govde @ bel @ govde.T @ R[i]
            govde = uzan @ govde @ bel
        elif ad in ("neck_01", "Head"):
            if d.bak is not None:
                onu = R[i] @ isk.R0[i].T @ v(0, 0, 1)
                hedef = birim(d.bak - (p[i] + v(0, 0.12 if ad == "neck_01" else 0.08, 0)))
                pay = d.bak_pay * (0.4 if ad == "neck_01" else 1.0)
                eksen = np.cross(onu, hedef)
                s = np.linalg.norm(eksen)
                if s > 1e-5:
                    aci = math.degrees(math.atan2(s, np.dot(onu, hedef)))
                    R[i] = don(eksen, min(aci * pay, 50)) @ R[i]
            g = govde
            R[i] = g @ boyun @ g.T @ R[i]
        elif ad.startswith("clavicle"):
            yan = ad[-1]
            one, yukari = d.omuz[yan]
            isaret = 1 if yan == "l" else -1
            R[i] = govde @ euler(0, -isaret * one, isaret * yukari) @ govde.T @ R[i]
        elif ad.startswith("upperarm") and ad[-1] in d.el:
            yan = ad[-1]
            hedef, hR = d.el[yan]
            uzuv("upperarm_" + yan, "lowerarm_" + yan, "hand_" + yan, hedef, hR, d.dirsek[yan], isk.kol)
            cozulen |= {"lowerarm_" + yan, "hand_" + yan}
        elif ad.startswith("thigh") and ad[-1] in d.ayak:
            yan = ad[-1]
            yer, aR = d.ayak[yan]
            k = isk.no["foot_" + yan]
            # Dönüş taban ortasının çevresinde, bilek onunla birlikte gelir
            hedef = yer + aR @ v(0, isk.bilek, 0)
            uzuv("thigh_" + yan, "calf_" + yan, "foot_" + yan, hedef, aR @ isk.R0[k], d.diz[yan], isk.bacak)
            cozulen |= {"calf_" + yan, "foot_" + yan}

    # Parmaklar: her boğum avuca doğru bükülür
    for yan in "lr":
        el = isk.no["hand_" + yan]
        avuc = R[el][:, 0] * (1 if yan == "l" else -1)
        c = d.parmak[yan]
        c = dict(zip(("index", "middle", "ring", "pinky"), c)) if isinstance(c, (tuple, list)) else dict.fromkeys(("index", "middle", "ring", "pinky"), c)
        eksen = np.cross(R[el][:, 1], avuc)
        for ad, oran in c.items():
            bukulme = np.eye(3)
            for bogum, aci in (("01", 78), ("02", 95), ("03", 60)):
                i = isk.no[f"{ad}_{bogum}_{yan}"]
                yerlestir(i)
                bukulme = don(eksen, aci * oran)
                R[i] = bukulme @ R[i]
            yerlestir(isk.no[f"{ad}_04_leaf_{yan}"])
        b = d.basparmak[yan]
        for bogum, aci in (("01", 28), ("02", 38), ("03", 45)):
            i = isk.no[f"thumb_{bogum}_{yan}"]
            yerlestir(i)
            if bogum == "01":
                # Önce avucun karşısına geçer
                R[i] = don(R[el][:, 1], (-1 if yan == "l" else 1) * -45 * b) @ R[i]
            boy = R[i][:, 1]
            hedef = avuc * 0.35 + R[el][:, 2] * -1.0
            R[i] = don(np.cross(boy, hedef), aci * b) @ R[i]
        yerlestir(isk.no[f"thumb_04_leaf_{yan}"])
    return R, p


# --- Oturuşlar ---

def kursu(d, yukseklik, t=0.0, sure=1.0, acik=0.15, one=0.40):
    """Alçak kürsüde oturur."""
    d.legen = v(0, yukseklik + 0.105, -0.02)
    d.legen_don = euler(-8)
    for yan, s in (("l", 1), ("r", -1)):
        d.ayak_koy(yan, s * (acik + 0.03), one, yon=s * 14, diz=v(s * 0.45, 0.6, 1))


def bagdas(d, zemin=0.0):
    """Bağdaş kurar: ayak yanı yerde, bir ayak ötekinin önünde."""
    d.legen = v(0, zemin + 0.125, -0.10)
    d.legen_don = euler(-10)
    # Yatan ayak: burnu karşı yana, üstü öne bakar
    for yan, s, z, x in (("l", 1, 0.27, -0.03), ("r", -1, 0.10, 0.05)):
        burun, ust = birim(v(-s, -0.10, 0.25)), v(0.0, 0.25, 1.0)
        R = eksenler(ust, burun)
        # eksenler Y'yi üste, Z'yi buruna koyar: ayağın duruş dönüşü budur
        bilek = v(x * 1.0 + s * 0.02, zemin + 0.075, z)
        d.ayak[yan] = (bilek - R @ v(0, d.bilek, 0), R)
        d.diz[yan] = v(s, 0.12, 0.55)


def diz_cok(d, zemin=0.0, dik=0.0):
    """Topuklarının üstüne oturur; dik 1 olunca dizlerinin üstünde doğrulur."""
    d.legen = v(0, zemin + 0.33 + 0.20 * dik, -0.10 + 0.20 * dik)
    d.legen_don = euler(4)
    for yan, s in (("l", 1), ("r", -1)):
        burun, ust = v(-s * 0.12, -0.12, -1), v(0, -1, 0.12)
        R = eksenler(ust, burun)
        bilek = v(s * 0.10, zemin + 0.085, -0.15)
        d.ayak[yan] = (bilek - R @ v(0, d.bilek, 0), R)
        d.diz[yan] = v(s * 0.25, -0.35, 1)


def comel(d, zemin=0.0):
    """Çömelir: ayaklar düz, kalça topuklara yakın."""
    d.legen = v(0, zemin + 0.26, -0.16)
    d.legen_don = euler(22)
    for yan, s in (("l", 1), ("r", -1)):
        d.ayak_koy(yan, s * 0.16, 0.05, zemin, yon=s * 22, topuk=8, diz=v(s * 0.55, 0.5, 1))


def dizde_el(d, yan, isk, ileri=0.30, bukuk=0.35):
    """Boştaki el uyluğun üstünde durur (oturan için)."""
    s = 1 if yan == "l" else -1
    kalca = d.legen + d.legen_don @ (isk.p0[isk.no["thigh_" + yan]] - isk.p0[isk.no["pelvis"]])
    # Dizin yerini bacak çözümüyle aynı hesaptan al
    a, b = isk.bacak
    yer, aR = d.ayak[yan]
    bilek = yer + aR @ v(0, isk.bilek, 0)
    fark = bilek - kalca
    uz = min(np.linalg.norm(fark), (a + b) * 0.999)
    eks = birim(fark)
    c = np.clip((a * a + uz * uz - b * b) / (2 * a * uz), -1, 1)
    dik = birim(d.diz[yan] - eks * np.dot(d.diz[yan], eks))
    diz = kalca + eks * a * c + dik * a * math.sqrt(1 - c * c)
    y = birim(diz - kalca)
    ust = birim(v(0, 1, 0) - y * y[1])
    nokta = kalca + (diz - kalca) * (ileri / a) + ust * 0.083
    d.el[yan] = avuc_hedefi(yan, nokta, y + v(-s * 0.35, 0, 0), -ust)
    d.dirsek[yan] = v(s, -0.35, -0.55)
    d.parmak[yan] = bukuk
    d.basparmak[yan] = 0.25


def nefes(d, t, sure, kat=2, guc=1.0):
    b = dalga(t, sure, kat)
    d.bel = (d.bel[0] - 0.9 * b * guc, d.bel[1], d.bel[2])
    for yan in "lr":
        o, y = d.omuz[yan]
        d.omuz[yan] = (o, y + 1.2 * b * guc)


# --- Sahneler. Her biri (duruş, aletler) döndürür; alet: ad -> (tutan el, sap noktası, dönüş) ---

KLIPLER = {}


def klip(sure, *kitler):
    def kaydet(f):
        KLIPLER[f.__name__] = (f, sure, kitler)
        return f
    return kaydet


def alet_eksen(sap, vurus):
    """Aletin dönüşü: Z sap boyunca başa, Y vuruş yönüne."""
    z = birim(sap)
    y = birim(np.asarray(vurus, float) - z * np.dot(vurus, z))
    return np.column_stack([np.cross(y, z), y, z])


def alet_yeri(yan, egik=25.0, doner=0.0):
    """Kavranan aletin el kemiğine göre yeri; sap avuçta parmaklara doğru biraz eğik durur, kendi çevresinde de dönebilir."""
    return v((1 if yan == "l" else -1) * AVUC, KAVRAMA, 0), don((1, 0, 0), -egik) @ don((0, 0, 1), doner)


def tut(d, yan, R, nokta, egik=25.0, doner=0.0, sikma=0.88):
    """Aletin R dönüşü ve elin kavradığı noktasıyla eli yerleştirir."""
    o, r = alet_yeri(yan, egik, doner)
    hR = R @ r.T
    d.el[yan] = (np.asarray(nokta, float) - hR @ o, hR)
    d.parmak[yan] = sikma
    d.basparmak[yan] = 0.9


# Aletin başının ucu: sapı kavranan noktadan (0, yüz, boy) ötede
CEKIC = {"kucuk": (0.045, 0.20), "buyuk": (0.065, 0.27), "kirkit": (0.055, 0.165)}


def cekicle(d, yan, tur, uc, sap, vurus, egik=25.0):
    R = alet_eksen(sap, vurus)
    yuz, boy = CEKIC[tur]
    tut(d, yan, R, np.asarray(uc, float) - R @ v(0, yuz, boy), egik)


@klip(4.8, "halk_erkek")
def Bakirci(d, t, T, isk):
    """Kürsüde oturur, kazığa geçirdiği tası küçük çekiçle döver, tası sol eliyle çevirir."""
    kursu(d, 0.30, acik=0.24, one=0.40)
    vuruslar = [0.5, 1.0, 1.5, 2.0, 2.9, 3.4, 3.9, 4.4]
    dug = []
    for a in vuruslar:
        dug += [(a - 0.30, 1.0, "sek"), (a, 0.0, "vur"), (a + 0.05, 0.06)]
    kalk = float(egri(t, T, *dug))
    d.bel = (26 - 2 * kalk, -4, 0)
    # Vurulan nokta tasın tepesinden yanlarına gezinir
    yer = egri(t, T, (0.0, (0.02, 0.0)), (1.0, (-0.02, 0.01)), (2.0, (0.015, 0.02)), (2.9, (-0.03, 0.0)), (4.4, (0.02, 0.005)))
    uc = v(-0.01 + yer[0], 0.603, 0.47 + yer[1]) + v(-0.03, 0.17, -0.05) * kalk
    sap = birim(v(0.62, 0.10 + 0.95 * kalk, 0.72))
    cekicle(d, "r", "kucuk", uc, sap, v(0, -1, 0.30 * kalk))
    d.dirsek["r"] = v(-0.8, -0.55, -0.4)
    # Sol el tasın ağzını yandan kavrar, vuruşlar arasında biraz çevirir
    cev = float(egri(t, T, (0.0, 0), (2.1, 0), (2.5, 1), (2.75, 0.9), (4.5, 0.9), (4.8, 0)))
    a = math.radians(66 - 22 * cev)
    kenar = v(math.sin(a) * 0.158, 0.475, 0.47 + math.cos(a) * 0.158 * -1)
    disari = v(math.sin(a), 0, -math.cos(a))
    d.el["l"] = avuc_hedefi("l", kenar + disari * 0.012, v(-disari[2] * -0.5, 0.35, 0.9), -disari + v(0, 0.2, 0), ileri=0.11)
    d.parmak["l"] = 0.42
    d.basparmak["l"] = 0.35
    d.dirsek["l"] = v(0.9, -0.5, -0.4)
    d.bak = v(0, 0.56, 0.47)
    nefes(d, t, T, 2, 0.5)
    return {"cekic": ("r", 25.0)}


@klip(4.8, "halk_erkek")
def Demirci(d, t, T, isk):
    """Örsteki kor demiri sol elindeki kıskaçla tutar, ağır çekiçle döver."""
    vuruslar = [0.75, 1.75, 2.75]
    dug = []
    for a in vuruslar:
        dug += [(a - 0.42, 1.0, "sek"), (a, 0.0, "vur"), (a + 0.09, 0.10)]
    dug += [(3.3, 0.35), (4.3, 0.35)]
    kalk = float(egri(t, T, *dug))
    d.legen = v(0.01, 0.905 + 0.02 * kalk, -0.03)
    d.legen_don = euler(8, 8)
    d.ayak_koy("l", 0.17, 0.14, yon=12)
    d.ayak_koy("r", -0.16, -0.17, yon=-28)
    d.bel = (24 - 13 * kalk, 6 - 20 * kalk, 0)
    uc = v(0.0, 0.872, 0.50) + v(-0.10, 0.52, -0.10) * kalk
    sap = birim(v(0.55, 0.05 + 1.5 * kalk, 0.80 - 0.75 * kalk))
    cekicle(d, "r", "buyuk", uc, sap, v(0, -1, 0.9 * kalk))
    d.dirsek["r"] = v(-0.85, -0.35 - 0.2 * kalk, -0.5)
    d.omuz["r"] = (0, 8 * kalk)
    # Kıskaç: ucu demirde, sapı sol elde. Son bölümde demiri çevirip bakar
    bak = float(egri(t, T, (0, 0), (3.0, 0), (3.5, 1), (4.1, 1), (4.6, 0)))
    sapy = birim(v(-0.72, -0.06, 0.70))
    demir = v(0.0, 0.857 + 0.05 * bak, 0.50) - sapy * 0.12
    R = alet_eksen(sapy, don(sapy, 40 * bak) @ v(0, -1, 0))
    tut(d, "l", R, demir - sapy * 0.38, 10, -45)
    d.dirsek["l"] = v(0.8, -0.6, -0.5)
    d.bak = v(0.02, 0.87 + 0.05 * bak, 0.50)
    return {"cekic_buyuk": ("r", 25.0), "kiskac": ("l", 10.0, -45.0)}


@klip(4.0, "halk_erkek")
def Bahcivan(d, t, T, isk):
    """Çapayla toprağı kabartır: indirir, kendine çeker, yeniden kaldırır."""
    dug = [(0.0, 0.15), (0.75, 1.0, "sek"), (1.15, 0.0, "vur"), (1.45, 0.0), (1.75, 0.15), (2.0, 0.15), (2.75, 0.92, "sek"), (3.15, 0.0, "vur"), (3.45, 0.0), (3.8, 0.15)]
    kalk = float(egri(t, T, *dug))
    cek = float(egri(t, T, (0.0, 0.8), (0.7, 0), (1.15, 0), (1.7, 1), (2.0, 0.8), (2.7, 0), (3.15, 0), (3.7, 1)))
    yana = float(egri(t, T, (0.0, 0.0), (1.9, 0.0), (2.7, 1.0), (3.8, 1.0)))
    d.legen = v(0.0, 0.88 + 0.03 * kalk, -0.06)
    d.legen_don = euler(24 - 16 * kalk, -14)
    d.ayak_koy("l", 0.14, 0.27, yon=4)
    d.ayak_koy("r", -0.16, -0.24, yon=-34, topuk=6)
    d.bel = (38 - 34 * kalk, -8, 0)
    # Sapın eğimi; inikken çapanın ucu toprağın 4 cm altında, çekerken sap dikleşir
    egim = math.radians(-50 - 9 * cek + 98 * kalk)
    sag_z = 0.30 - 0.06 * cek - 0.10 * kalk
    yer = math.radians(-50 - 9 * cek)
    inik = 1.04 * -math.sin(yer) + 0.17 * math.cos(yer) - 0.04 + 0.05 * cek
    sag = v(-0.12, inik * (1 - kalk) + 0.98 * kalk, sag_z)
    yon = don((0, 1, 0), 5 + 7 * yana)
    sap = yon @ v(0, math.sin(egim), math.cos(egim))
    R = alet_eksen(sap, yon @ v(0, -math.cos(egim), math.sin(egim)))
    # Eller sapa iki yandan sarılır
    tut(d, "l", R @ don((0, 0, 1), -20), sag + sap * (0.40 - 0.03 * kalk), 28)
    tut(d, "r", R @ don((0, 0, 1), 25), sag, 28)
    d.dirsek["l"] = v(0.8, -0.6, -0.2)
    d.dirsek["r"] = v(-0.8, -0.4, -0.7)
    d.bak = v(0.0, 0.2, 0.95)
    d.bak_pay = 0.6
    return {"capa": ("dunya", (sag, R))}


@klip(8.0, "halk_kadin")
def TandirEkmek(d, t, T, isk):
    """Tandırın başında diz çöker: hamuru elinde açar, eğilip tandırın içine yapıştırır, pişeni alır."""
    yapistir = float(egri(t, T, (0, 0), (2.7, 0), (3.6, 1, "vur"), (4.0, 1), (4.8, 0)))
    al = float(egri(t, T, (0, 0), (4.8, 0), (5.7, 1), (6.0, 1), (6.8, 0)))
    koy = float(egri(t, T, (0, 0), (6.6, 0), (7.2, 1), (7.4, 1), (7.95, 0)))
    ic = max(yapistir, al)
    diz_cok(d, 0.0, 0.25 + 0.75 * ic - 0.25 * koy)
    d.legen = d.legen + v(0, 0, 0.02 * ic)
    d.bel = (12 + 50 * ic + 22 * koy, -24 * koy + 14 * ic, 16 * koy)
    # Hamur açma: iki el karşılıklı, hamur elden ele geçer
    s = math.sin(2 * math.pi * t / 0.62) * (1 if t < 2.6 else 0) * yumusak(min(1, max(0, (2.6 - t) * 3, 0)))
    orta = v(0.0, 0.86, 0.32)
    sag = orta + v(-0.055 - 0.035 * s, 0.015 * s, 0)
    sol = orta + v(0.055 - 0.035 * s, -0.015 * s, 0)
    ekmek = v(-0.275, 0.33, 0.80)     # tandırın iç duvarı
    pisen = v(-0.265, 0.345, 0.83)
    yigin = v(-0.44, 0.215, 0.32)
    r1 = avuc_hedefi("r", sag, v(0.25, 0.75, 0.75), v(1, 0.15, 0))
    r2 = avuc_hedefi("r", ekmek, v(0.05, -0.80, 0.55), v(-1, -0.15, 0.15), ileri=0.09)
    r3 = avuc_hedefi("r", yigin, v(-0.55, -0.35, 0.75), v(0, -1, 0))
    r4 = avuc_hedefi("r", pisen, v(0.05, -0.80, 0.55), v(-1, -0.15, 0.15), ileri=0.09)
    p, R = kar(r1, r2, yapistir)
    p, R = kar((p, R), r4, al)
    p, R = kar((p, R), r3, koy)
    # Tandırın ağzından geçerken bilek ağzın ortasına yakın kalsın
    gecis = 4 * ic * (1 - ic)
    p = p + v(0.16, 0.10, 0.0) * gecis
    d.el["r"] = (p, R)
    l1 = avuc_hedefi("l", sol, v(-0.25, 0.75, 0.75), v(-1, 0.15, 0))
    # Eğilince sol elini tandırın kenarına dayar
    l2 = avuc_hedefi("l", v(0.17, 0.512, 0.585), v(-0.10, 0.05, 1), v(0, -1, -0.1))
    dayan = float(egri(t, T, (0, 0), (2.6, 0), (3.2, 1), (6.2, 1), (7.0, 0)))
    d.el["l"] = kar(l1, l2, dayan)
    d.parmak = {"l": 0.18 + 0.1 * dayan, "r": 0.03}
    d.basparmak = {"l": 0.1, "r": 0.15}
    d.dirsek["r"] = v(-0.9, -0.2 + 0.4 * ic, -0.3)
    d.dirsek["l"] = v(0.9, -0.4, -0.3)
    d.bak = orta * (1 - max(ic, koy)) + v(-0.05, 0.45, 0.65) * ic * (1 - koy) + yigin * koy
    return {"hamur": ("r", 0.0), "ekmek": ("r", 0.0)}


@klip(3.2, "halk_kadin")
def HamurAcan(d, t, T, isk):
    """Yer sofrasında bağdaş kurar, oklavayla hamur açar."""
    bagdas(d)
    ileri = 0.5 - 0.5 * math.cos(2 * math.pi * t / 1.6)
    donus = 7 * dalga(t, T)
    bas = max(0.0, math.sin(2 * math.pi * t / 1.6))
    d.bel = (36 + 13 * ileri, 0, 0)
    orta = v(0, 0.256, 0.37 + 0.15 * ileri)
    yon = don((0, 1, 0), donus) @ v(1, 0, 0)
    for yan, s in (("l", 1), ("r", -1)):
        # Avuçlar oklavanın üstünde, parmaklar öne sarkar
        nokta = orta + yon * s * 0.17 + v(0, 0.016, 0)
        d.el[yan] = avuc_hedefi(yan, nokta, v(-s * 0.18, -0.28, 1), v(0, -1, -0.15), avuc=0.024, ileri=0.075)
        d.dirsek[yan] = v(s, -0.15, -0.5)
        d.parmak[yan] = 0.34
        d.basparmak[yan] = 0.3
        d.omuz[yan] = (6 * ileri, 2 * bas)
    d.bak = v(0, 0.22, 0.52)
    d.bak_pay = 0.4
    return {"oklava": ("dunya", (orta, eksenler(v(0, 1, 0), yon)))}


@klip(6.0, "halk_kadin")
def Kilimci(d, t, T, isk):
    """Tezgâhın önünde oturur: sol eliyle ipi geçirir, sağ elindeki kirkitle vurup sıkıştırır."""
    kursu(d, 0.20, acik=0.22, one=0.34)
    d.legen = d.legen + v(0, -0.028, -0.045)
    gec = float(egri(t, T, (0.0, 0.0), (0.4, 0.0), (2.4, 1.0), (2.8, 1.0), (4.6, 1.0), (5.6, 0.0)))
    icte = float(egri(t, T, (0.0, 1), (2.5, 1), (2.9, 0), (5.2, 0), (5.8, 1)))
    dug = [(0.0, 1.0), (2.6, 1.0)]
    for a in (3.1, 3.55, 4.0, 4.45, 4.9):
        dug += [(a - 0.24, 0.65, "sek"), (a, 0.0, "vur"), (a + 0.05, 0.05)]
    dug += [(5.5, 1.0)]
    kalk = float(egri(t, T, *dug))
    x = float(egri(t, T, (0, -0.22), (2.6, -0.22), (3.1, 0.12), (3.55, 0.04), (4.0, -0.05), (4.45, -0.14), (4.9, -0.22), (5.6, -0.22)))
    d.bel = (13, 5 * dalga(t, T), 0)
    # Kirkit: dişleri aşağı bakar, dokumanın son sırasına iner
    dis = v(x, 0.652 + 0.10 * kalk, 0.470)
    cekicle(d, "r", "kirkit", dis, v(0.18, 0.05 + 0.75 * kalk, 1), v(0, -1, 0.3 * kalk))
    d.dirsek["r"] = v(-0.9, -0.45, -0.4)
    # Sol el ipi çözgülerin arasından geçirir; öteki zaman çözgüye dayanır
    sol = v(0.24 - 0.36 * gec, 0.70 + 0.012 * dalga(t, T, 12) * icte, 0.462 + 0.006 * icte)
    d.el["l"] = avuc_hedefi("l", sol, v(-0.55, 0.55, 0.62), v(-0.35, -0.2, 1), avuc=0.012, ileri=0.165)
    d.parmak["l"] = (0.20, 0.28, 0.42, 0.48)
    d.basparmak["l"] = 0.45
    d.dirsek["l"] = v(0.9, -0.5, -0.4)
    d.bak = v(0.5 * (x + sol[0]), 0.67, 0.48)
    nefes(d, t, T, 2, 0.5)
    return {"kirkit": ("r", 25.0)}


@klip(8.0, "halk_erkek", "halk_ranger")
def TavlaOyna(d, t, T, isk):
    """Kürsüde tavla: zarı sallar, atar, pulu sürer, sonra elini dizine koyup bekler. Karşıdaki yarım tur geriden gelir."""
    kursu(d, 0.36, acik=0.20, one=0.36)
    masa = 0.565
    salla = float(egri(t, T, (0, 0), (0.5, 1), (1.5, 1), (1.75, 0)))
    oyna = float(egri(t, T, (0, 0.3), (0.5, 0.5), (1.7, 1), (3.6, 1), (4.3, 0), (7.5, 0)))
    d.bel = (10 + 17 * oyna, 0, 0)
    titre = v(0.012 * dalga(t, T, 40), 0.018 * dalga(t, T, 40, 0.25), 0) * salla
    bek = Durus(isk)
    kursu(bek, 0.36, acik=0.20, one=0.36)
    dizde_el(bek, "r", isk)
    dizde_el(bek, "l", isk)
    hazir = el_hedefi("r", v(-0.10, masa + 0.17, 0.36), v(0.35, 0.05, 1), v(0.8, 0.5, 0))
    at = avuc_hedefi("r", v(-0.02, masa + 0.055, 0.52), v(0.2, -0.05, 1), v(0.15, -1, 0.1))
    pul1 = avuc_hedefi("r", v(-0.13, masa + 0.004, 0.47), v(0.1, -0.62, 0.8), v(0, -1, -0.3), avuc=0.0, ileri=0.176)
    pul2 = avuc_hedefi("r", v(0.05, masa + 0.004, 0.62), v(0.15, -0.5, 0.85), v(0, -1, -0.3), avuc=0.0, ileri=0.176)
    k = [(0.0, bek.el["r"]), (0.55, hazir), (1.5, hazir), (1.85, at), (2.05, at), (2.5, pul1), (2.7, pul1), (3.25, pul2), (3.45, pul2), (4.3, bek.el["r"]), (8.0, bek.el["r"])]
    for (ta, a), (tb, b) in zip(k, k[1:]):
        if ta <= t <= tb:
            p, R = kar(a, b, yumusak((t - ta) / (tb - ta)))
            # Pulu sürerken elini kaldırmaz, öteki geçişlerde hafif yay çizer
            kald = 0.0 if a is pul1 and b is pul1 else 0.035
            d.el["r"] = (p + v(0, kald * math.sin(math.pi * (t - ta) / (tb - ta)) * (0 if a is b else 1), 0) + titre, R)
            break
    d.parmak["r"] = float(egri(t, T, (0, 0.35), (0.5, 0.80), (1.6, 0.80), (1.85, 0.15), (2.1, 0.2), (2.45, 0.24), (3.5, 0.24), (4.3, 0.35)))
    d.basparmak["r"] = float(egri(t, T, (0, 0.25), (0.5, 0.7), (1.6, 0.7), (1.85, 0.1), (2.45, 0.5), (3.5, 0.5), (4.3, 0.25)))
    d.dirsek["r"] = v(-0.8, -0.7, -0.4)
    # Sol el dizde; sırası öbüründeyken çenesine gider, düşünür
    dizde_el(d, "l", isk)
    dus = float(egri(t, T, (0, 0), (4.8, 0), (5.7, 1), (6.9, 1), (7.8, 0)))
    if dus > 0:
        d.basta["l"] = ((0.028, 0.000, 0.125), (-0.45, 0.80, -0.35), (-0.45, 0.25, -0.85), dus)
        d.dirsek["l"] = v(0.5, -0.9, 0.3)
        d.parmak["l"] = 0.35 + 0.35 * dus
    d.bak = v(0.02, masa, 0.50) * (1 - 0.5 * dus) + v(0.0, 1.15, 1.0) * 0.5 * dus
    nefes(d, t, T, 3, 0.6)
    return {}


@klip(9.6, "kawa", "halk_ranger")
def Dengbej(d, t, T, isk):
    """Bağdaş kurar, sağ elini kulağına atıp uzun havaya başlar; sol eli dizinde ölçü tutar."""
    bagdas(d)
    kulak = float(egri(t, T, (0.0, 1), (5.4, 1), (6.4, 0), (8.2, 0), (9.2, 1)))
    d.bel = (6 - 7 * kulak + 1.5 * dalga(t, T, 2), 3 * dalga(t, T), 2.5 * dalga(t, T, 1, 0.2))
    d.boyun = (-9 * kulak + 3 * dalga(t, T, 3) * kulak + 4 * (1 - kulak), 0, 7 * kulak)
    d.basta["r"] = ((-0.095, 0.075, -0.015), (0.10, 0.90, -0.42), (0.95, 0.0, 0.30), kulak)
    k2 = avuc_hedefi("r", v(-0.30, 0.52 + 0.02 * dalga(t, T, 3), 0.36), v(-0.35, 0.18, 0.9), v(0.15, 1, 0.1))
    d.el["r"] = k2
    d.parmak["r"] = 0.30 - 0.10 * (1 - kulak)
    d.basparmak["r"] = 0.12
    d.dirsek["r"] = v(-1, -0.25 - 0.4 * (1 - kulak), 0.25 * kulak)
    d.omuz["r"] = (0, 6 * kulak)
    dizde_el(d, "l", isk, 0.40, 0.25)
    # Dizinde ölçü tutar: bilek yerinden az kalkar
    p, R = d.el["l"]
    vur = max(0.0, dalga(t, T, 8)) ** 2
    d.el["l"] = (p + v(0, 0.022 * vur, 0), don((1, 0, 0), -6 * vur) @ R)
    nefes(d, t, T, 3, 1.4)
    return {}


@klip(8.0, "halk_erkek", "halk_kadin", "halk_ranger")
def BagdasDinle(d, t, T, isk):
    """Bağdaş kurmuş dinler, ara sıra başını sallar."""
    bagdas(d)
    d.bel = (11, 3 * dalga(t, T), 0)
    d.boyun = (4 + 3 * dalga(t, T, 2) + 4 * max(0, dalga(t, T, 5)) * float(egri(t, T, (0, 0), (3, 0), (3.6, 1), (5, 1), (5.6, 0))), 9 * dalga(t, T, 1, 0.3), 0)
    dizde_el(d, "l", isk, 0.38)
    dizde_el(d, "r", isk, 0.34)
    nefes(d, t, T, 2)
    return {}


@klip(8.0, "halk_erkek", "halk_kadin", "halk_ranger")
def BagdasKonus(d, t, T, isk):
    """Bağdaş kurmuş anlatır: sağ eli konuşur, sonra dizine iner."""
    bagdas(d)
    anlat = float(egri(t, T, (0, 0), (0.7, 1), (4.6, 1), (5.4, 0)))
    d.bel = (9 + 4 * anlat, 5 * dalga(t, T), 0)
    d.boyun = (2 + 3 * dalga(t, T, 4) * anlat, 10 * dalga(t, T, 1, 0.15), 3 * dalga(t, T, 2))
    dizde_el(d, "l", isk, 0.38)
    dizde_el(d, "r", isk, 0.34)
    yer = egri(t, T, (0, (-0.24, 0.46, 0.34)), (1.2, (-0.20, 0.53, 0.38)), (1.8, (-0.28, 0.47, 0.42)), (2.5, (-0.14, 0.55, 0.36)), (3.2, (-0.30, 0.50, 0.40)), (4.2, (-0.22, 0.46, 0.38)))
    egim = float(egri(t, T, (0, 0.2), (1.2, 0.8), (2.0, 0.1), (2.8, 0.9), (3.6, 0.3)))
    soz = avuc_hedefi("r", yer, v(0.25 - 0.3 * egim, 0.25, 0.9), v(0.9 - 0.7 * egim, 0.35 + 0.6 * egim, 0.1))
    d.el["r"] = kar(d.el["r"], soz, anlat)
    d.dirsek["r"] = v(-0.9, -0.7, -0.4)
    d.parmak["r"] = 0.35 - 0.12 * anlat
    nefes(d, t, T, 2)
    return {}


@klip(6.0, "halk_erkek")
def Kahveci(d, t, T, isk):
    """Ocağın başında durur, tepsideki fincanlara sırayla mırra döker."""
    d.legen = v(0.0, 0.955, -0.02)
    d.legen_don = euler(4, 0)
    d.ayak_koy("l", 0.13, 0.05, yon=10)
    d.ayak_koy("r", -0.13, -0.05, yon=-16)
    dok = float(egri(t, T, *[k for a in (0.0, 2.0, 4.0) for k in ((a + 0.05, 0), (a + 0.6, 1), (a + 1.35, 1), (a + 1.75, 0))]))
    x = float(egri(t, T, (0.05, 0.14), (1.75, 0.14), (2.05, 0.0), (3.75, 0.0), (4.05, -0.14), (5.6, -0.14), (6.0, 0.14)))
    d.bel = (17 + 2 * dok, 0, 0)
    # İbriğin emziği fincanın üstünde kalır, ibrik onun çevresinde eğilir. Alet: Z kulptan emziğe, Y aşağı
    agiz = v(x, 1.035 + 0.05 * (1 - dok), 0.47)
    aci = 38 * dok
    ileri = don((1, 0, 0), aci) @ v(0, 0, 1)
    asagi = don((1, 0, 0), aci) @ v(0, -1, 0)
    ileri, asagi = don((0, 1, 0), 38) @ ileri, don((0, 1, 0), 38) @ asagi
    R = alet_eksen(ileri, asagi)
    kulp = agiz - R @ v(0, -0.055, 0.255)
    # Kulp dik: parmaklar yandan sarar, başparmak üstte
    hR = eksenler(don((0, 1, 0), 20) @ ileri, -asagi)
    d.el["r"] = (kulp - hR @ v(-AVUC, KAVRAMA, 0), hR)
    d.parmak["r"] = 0.86
    d.basparmak["r"] = 0.8
    d.dirsek["r"] = v(-0.9, -0.45, -0.35)
    # Sol el tepsinin kenarında
    d.el["l"] = avuc_hedefi("l", v(0.262, 0.925, 0.43), v(-0.40, -0.10, 0.9), v(-0.55, -0.85, 0), avuc=0.02, ileri=0.12)
    d.parmak["l"] = 0.38
    d.basparmak["l"] = 0.3
    d.dirsek["l"] = v(0.9, -0.6, -0.4)
    d.bak = v(x, 0.93, 0.47)
    nefes(d, t, T, 2, 0.6)
    return {"ibrik": ("dunya", (kulp, R))}


@klip(6.0, "cocuk_erkek")
def AsikAtan(d, t, T, isk):
    """Çömelmiş çocuk: aşığı sallayıp yere atar, ötekileri bekler."""
    comel(d)
    at = float(egri(t, T, (0, 0), (0.9, 0), (1.25, 1, "vur"), (1.7, 1), (2.6, 0)))
    ger = float(egri(t, T, (0, 0), (0.5, 1), (0.9, 1), (1.2, 0)))
    d.bel = (16 + 12 * at, 6 * at, 0)
    dizde_el(d, "l", isk, 0.42)
    dizde_el(d, "r", isk, 0.42)
    hazir = el_hedefi("r", v(-0.20, 0.42, 0.34), v(0.15, -0.1, 1), v(0.9, 0.4, 0))
    atti = avuc_hedefi("r", v(-0.06, 0.22, 0.62), v(0.1, -0.15, 1), v(0.2, 0.75, 0.4))
    tut_ = float(egri(t, T, (0, 0), (0.45, 1), (1.9, 1), (2.7, 0)))
    d.el["r"] = kar(kar(d.el["r"], hazir, tut_), atti, at)
    d.el["r"] = (d.el["r"][0] + v(0, 0.0, -0.08) * ger + v(0, 0.015 * dalga(t, T, 30) * ger, 0), d.el["r"][1])
    d.parmak["r"] = float(egri(t, T, (0, 0.35), (0.5, 0.8), (1.1, 0.75), (1.25, 0.1), (1.9, 0.2), (2.6, 0.35)))
    d.basparmak["r"] = d.parmak["r"] * 0.8
    d.dirsek["r"] = v(-0.9, -0.5, -0.5)
    sevin = float(egri(t, T, (0, 0), (3.6, 0), (4.1, 1), (4.7, 1), (5.2, 0)))
    d.boyun = (-6 * sevin, 12 * sevin * dalga(t, T, 4), 0)
    d.bak = v(0, 0.05 + 0.6 * sevin, 0.75)
    d.bak_pay = 0.7
    nefes(d, t, T, 2)
    return {"asik_el": ("r", 0.0)}


def kar(a, b, u):
    """İki el hedefinin arası."""
    if u <= 0:
        return a
    if u >= 1:
        return b
    fark = m2q(a[1].T @ b[1])
    if fark[3] < 0:
        fark = -fark
    aci = 2 * math.degrees(math.acos(min(1.0, fark[3])))
    R = a[1] @ don(fark[:3], aci * u) if aci > 1e-3 else a[1]
    return a[0] * (1 - u) + b[0] * u, R


def uret(ad, kit):
    isk = uret.iskeletler.setdefault(kit, Iskelet(kit))
    f, sure, _ = KLIPLER[ad]
    n = round(sure * FPS)
    uyari, kareler, aletler = {}, [], {}
    for i in range(n + 1):
        t = (i % n) / FPS
        uyari["kare"] = i
        d = Durus(isk)
        alet = f(d, t, sure, isk) or {}
        R, p = coz(isk, d, uyari)
        kareler.append((R, p))
        for a, (yan, *ek) in alet.items():
            if yan == "dunya":
                yer, aR = ek[0]
                elR, elp = R[isk.no["hand_r"]], p[isk.no["hand_r"]]
                aletler.setdefault(a, {"kemik": "hand_r", "kare": []})["kare"].append((aR, np.asarray(yer), elR.T @ (yer - elp), elR.T @ aR))
            else:
                elR, elp = R[isk.no["hand_" + yan]], p[isk.no["hand_" + yan]]
                o, r = alet_yeri(yan, *ek)
                aletler.setdefault(a, {"kemik": "hand_" + yan, "kare": []})["kare"].append((elR @ r, elp + elR @ o, o, r))
    return isk, kareler, aletler, uyari


uret.iskeletler = {}


def kaydet(isk, ad, yer, q, aletler):
    ad = "Cocuk" + ad if isk.cocuk else ad
    os.makedirs(CIKTI, exist_ok=True)
    with open(os.path.join(CIKTI, f"{isk.ad}_{ad}.json"), "w", encoding="utf-8") as f:
        json.dump({"klip": ad, "kit": isk.ad, "fps": FPS, "kemik": isk.kemik, "aletler": aletler,
                   "olcek": {"Head": COCUK_BAS} if isk.cocuk else {},
                   "yer": np.round(yer, 5).tolist(), "q": np.round(q, 6).tolist()}, f)


def gecis(isk, ad, yer, q):
    """Ayakta beklerken işe geçiş (oturma, eğilme): bir saniyede ilk kareye varır. Tersten oynatılınca kalkış olur."""
    bas_yer, bas_q = isk.hazir_klip("Idle_Loop")
    n = round(1.1 * FPS)
    yer2, q2 = np.zeros((n + 1, *yer[0].shape)), np.zeros((n + 1, *q[0].shape))
    for f in range(n + 1):
        u = yumusak(f / n)
        yer2[f] = bas_yer[0] * (1 - u) + yer[0] * u
        for i in range(len(isk.kemik)):
            a, b = bas_q[0][i], q[0][i]
            b = b if np.dot(a, b) >= 0 else -b
            c = min(1.0, float(np.dot(a, b)))
            w = math.acos(c)
            k = a * (1 - u) + b * u if w < 1e-3 else (a * math.sin((1 - u) * w) + b * math.sin(u * w)) / math.sin(w)
            q2[f, i] = k / np.linalg.norm(k)
    kaydet(isk, ad + "Gir", yer2, q2, {})


def yaz(ad, kit):
    isk, kareler, aletler, uyari = uret(ad, kit)
    n = len(isk.kemik)
    yerel_p = np.zeros((len(kareler), n, 3))
    yerel_q = np.zeros((len(kareler), n, 4))
    for f, (R, p) in enumerate(kareler):
        for i, u in enumerate(isk.ust):
            Ru, pu = (np.eye(3), np.zeros(3)) if u < 0 else (R[u], p[u])
            yerel_p[f, i] = Ru.T @ (p[i] - pu)
            q = m2q(Ru.T @ R[i])
            if f and np.dot(q, yerel_q[f - 1, i]) < 0:
                q = -q
            yerel_q[f, i] = q
    # Alet ele çakılı olmalı: karelerdeki kayması ölçülür
    alet_yaz = {}
    for a, k in aletler.items():
        o = np.array([x[2] for x in k["kare"]])
        kayma = float(np.max(np.linalg.norm(o - o[0], axis=1)))
        acilar = [math.degrees(math.acos(np.clip((np.trace(k["kare"][0][3].T @ x[3]) - 1) / 2, -1, 1))) for x in k["kare"]]
        alet_yaz[a] = {"kemik": k["kemik"], "yer": o[0].tolist(), "q": m2q(k["kare"][0][3]).tolist(), "kayma": kayma, "donme": max(acilar)}
    kaydet(isk, ad, yerel_p, yerel_q, alet_yaz)
    gecis(isk, ad, yerel_p, yerel_q)
    print(f"{ad:14} {kit:12} {len(kareler)} kare",
          " ".join(f"{k}:{x['kayma'] * 100:.1f}cm/{x['donme']:.0f}°" for k, x in alet_yaz.items()),
          " ".join(f"{k}={x[0] * 100:.1f}cm@{x[1]}" for k, x in uyari.items() if k.startswith(("upper", "thigh")) and x[0] > 0.003),
          " ".join(f"{k}={x:.0f}" for k, x in sorted(uyari.items()) if (k.endswith("burulma") and x > 95) or (k.endswith("bukulme") and x > 65)))


if __name__ == "__main__":
    secilen = sys.argv[1:]
    for ad_, (_, _, kitler_) in KLIPLER.items():
        if not secilen or ad_ in secilen:
            for kit_ in kitler_:
                yaz(ad_, kit_)
    # Çocuklar da yürür, bekler, koşar: büyüklerin hareketi çocuğun ölçüsüyle
    if not secilen or "Cocuk" in secilen:
        isk_ = Iskelet("cocuk_erkek")
        for ad_ in ("Idle_Loop", "Idle_Talking_Loop", "Walk_Loop", "Jog_Fwd_Loop", "Dance_Loop"):
            yer_, q_ = isk_.hazir_klip(ad_)
            kaydet(isk_, ad_, yer_, q_, {})
            print(f"Cocuk{ad_:20} {len(yer_)} kare")
