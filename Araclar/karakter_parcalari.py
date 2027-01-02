"""
Hikâye karakterlerini kuran araçlar (Araclar/hikaye_karakterleri.py kullanır).

Hazır bir Quaternius gövdesinin üstüne giysi, zırh, saç ve yılan gibi parçalar örer: kumaş gövdeye ışın atılarak
oturtulur, kemik ağırlıkları altındaki gövdeden alınır, dokular burada çizilir. İskelet ve animasyonlar değişmez.
Eksenler glTF'nin: X karakterin solu, Y yukarı, Z ön; metre.
"""
import json
import os
import struct

import cv2
import numpy as np

from kol_ekle import dizi, glb_oku, glb_yaz, iskelet

TAU = 2 * np.pi


def yumusak(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def ara(noktalar, x):
    """[(x, değer)] arasında doğrusal."""
    n = np.array(noktalar, float)
    return np.interp(x, n[:, 0], n[:, 1])


def birim(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def yol(noktalar, n):
    """Noktalardan geçen Catmull-Rom eğrisinin eşit aralıklı n örneği."""
    p = np.array(noktalar, float)
    p = np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    sik = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, 40, endpoint=i == len(p) - 3)[:, None]
        a, b, c, d = p[i - 1:i + 3]
        sik.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    sik = np.vstack(sik)
    u = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(sik, axis=0), axis=1))])
    return np.stack([np.interp(np.linspace(0, u[-1], n), u, sik[:, k]) for k in range(3)], 1)


def izgara(n, m, kapali=False):
    """n sıra, m sütunluk ızgaranın üçgenleri. kapali: son sütun ilkine bağlanmaz, dikiş için tekrar edilir."""
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
    a = (i * m + j).ravel()
    return np.concatenate([np.stack([a, a + 1, a + m + 1], 1), np.stack([a, a + m + 1, a + m], 1)])


def normaller(v, f):
    """Üst üste duran (dikişteki) noktalar tek sayılarak yumuşak normal."""
    _, yer = np.unique(np.round(v, 5), axis=0, return_inverse=True)
    yer = yer.ravel()
    yuz = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    top = np.zeros((yer.max() + 1, 3))
    for k in range(3):
        np.add.at(top, yer[f[:, k]], yuz)
    return birim(top)[yer]


def isin(bas, yon, v, f, uzak=True):
    """Her ışının üçgenlere çarptığı en uzak (ya da en yakın) mesafe; çarpmazsa nan."""
    a, e1, e2 = v[f[:, 0]], v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]]
    sonuc = np.full(len(bas), np.nan)
    for k in range(0, len(bas), 256):
        o, d = bas[k:k + 256, None], yon[k:k + 256, None]
        p = np.cross(d, e2[None])
        det = (e1 * p).sum(-1)
        with np.errstate(all="ignore"):
            t = o - a
            u = (t * p).sum(-1) / det
            q = np.cross(t, e1[None])
            w = (d * q).sum(-1) / det
            r = (e2 * q).sum(-1) / det
        r = np.where((np.abs(det) > 1e-12) & (u >= -1e-4) & (w >= -1e-4) & (u + w <= 1.0001) & (r > 0), r, np.nan)
        with np.errstate(all="ignore"):
            bos = np.isnan(r).all(1)
            r[bos] = -1
            sonuc[k:k + 256] = np.where(bos, np.nan, np.nanmax(r, 1) if uzak else np.nanmin(r, 1))
    return sonuc


class Parca:
    def __init__(self, v, f, uv, w, malzeme):
        self.v, self.f, self.uv, self.w, self.malzeme = np.asarray(v, float), np.asarray(f), np.asarray(uv, float), w, malzeme


class Model:
    def __init__(self, yol_):
        self.j, self.b = glb_oku(yol_)
        self.adlar, self.ters = iskelet(self.j, self.b)
        self.yer = {a: y for a, y in zip(self.adlar, np.linalg.inv(self.ters)[:, :3, 3])}
        self.malzemeler, self.parcalar = {}, []

    def k(self, ad):
        return self.adlar.index(ad)

    def ag(self, n, **paylar):
        """n noktanın hepsine aynı ağırlık."""
        w = np.zeros((n, len(self.adlar)))
        for ad, p in paylar.items():
            w[:, self.k(ad)] = p
        return w

    def mesh(self, *adlar):
        """Hazır parçaların köşeleri, üçgenleri ve yoğun ağırlıkları, birleştirilmiş."""
        vs, fs, ws, uv, kay = [], [], [], [], 0
        for m in self.j["meshes"]:
            if m["name"] not in adlar:
                continue
            for p in m["primitives"]:
                o = p["attributes"]
                v = dizi(self.j, self.b, o["POSITION"]).astype(float)
                e, a = dizi(self.j, self.b, o["JOINTS_0"]).astype(int), dizi(self.j, self.b, o["WEIGHTS_0"]).astype(float)
                w = np.zeros((len(v), len(self.adlar)))
                for k in range(4):
                    np.add.at(w, (np.arange(len(v)), e[:, k]), a[:, k])
                vs.append(v); ws.append(w / w.sum(1, keepdims=True)); uv.append(dizi(self.j, self.b, o["TEXCOORD_0"]))
                fs.append(dizi(self.j, self.b, p["indices"]).reshape(-1, 3).astype(int) + kay)
                kay += len(v)
        return np.vstack(vs), np.vstack(fs), np.vstack(ws), np.vstack(uv)

    def yakin_ag(self, v, bv, bw, k=6):
        """Gövdenin en yakın noktalarından alınan ağırlık."""
        w = np.zeros((len(v), bw.shape[1]))
        for i in range(0, len(v), 512):
            d = np.linalg.norm(v[i:i + 512, None] - bv[None], axis=-1)
            s = np.argpartition(d, k, 1)[:, :k]
            p = 1 / (np.take_along_axis(d, s, 1) + 0.004) ** 2
            w[i:i + 512] = (bw[s] * (p / p.sum(1, keepdims=True))[..., None]).sum(1)
        return w

    def ekle(self, v, f, uv, w, malzeme):
        assert malzeme in self.malzemeler, malzeme
        assert len(v) == len(uv) == len(w), (len(v), len(uv), len(w))
        self.parcalar.append(Parca(v, f, uv, w, malzeme))

    def malzeme(self, ad, renk, yuk=None, puruz=0.8, metal=0.0, guc=1.0, normal=None, cift=True, maske=False, isima=None, isima_gucu=1.0, koyu=1.0, yansima=None):
        """renk: RGB(A) 0-1 resim. yuk: yükseklik resmi, normal haritası ondan çıkar. puruz/metal: sayı ya da resim.
        koyu: rengi ışık değeriyle çarpar. yansima: kumaş ve kıl için düşük yansıma (Unreal'da olağanı 0,5); yoksa koyu renkler güneşte griye döner."""
        if koyu != 1.0:
            renk = np.dstack([renk[..., :3] * koyu ** (1 / 2.2), renk[..., 3:]])
        h, g = renk.shape[:2]
        if normal is None:
            y = np.zeros((h, g), np.float32) if yuk is None else yuk.astype(np.float32)
            dx = (np.roll(y, -1, 1) - np.roll(y, 1, 1)) * guc
            dy = (np.roll(y, -1, 0) - np.roll(y, 1, 0)) * guc
            normal = birim(np.dstack([-dx, dy, np.ones_like(y)])) * 0.5 + 0.5
        orm = np.dstack([np.ones((h, g)), np.broadcast_to(puruz, (h, g)), np.broadcast_to(metal, (h, g))])
        self.malzemeler[ad] = dict(renk=renk, normal=normal, orm=orm, cift=cift, maske=maske, isima=isima, isima_gucu=isima_gucu, yansima=yansima)

    # --- yazma

    def yaz(self, cikti, govde_adi, kalan, eylemler, renk_degistir=None, malzeme_degistir=None):
        """kalan: hazır parçalardan tutulacaklar. eylemler: tutulacak animasyonlar. renk_degistir: doku adı -> işlev(BGRA)."""
        j, b = self.j, self.b
        yeni, veri = {k: v for k, v in j.items() if k in ("asset", "scene", "scenes", "extensionsUsed")}, bytearray()
        yeni.update(buffers=[{"byteLength": 0}], bufferViews=[], accessors=[], images=[], textures=[], materials=[], meshes=[], animations=[])
        yeni["samplers"] = [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}]

        def gorunum(ham, hedef=None):
            veri.extend(b"\0" * (-len(veri) % 4))
            g = {"buffer": 0, "byteOffset": len(veri), "byteLength": len(ham)}
            if hedef:
                g["target"] = hedef
            yeni["bufferViews"].append(g)
            veri.extend(ham)
            return len(yeni["bufferViews"]) - 1

        def erisim(d, bilesen, tur, hedef=None, sinir=False, olcekli=False):
            a = {"bufferView": gorunum(d.tobytes(), hedef), "componentType": bilesen, "count": len(d), "type": tur}
            if sinir:
                a.update(min=[float(x) for x in d.min(0)], max=[float(x) for x in d.max(0)])
            if olcekli:
                a["normalized"] = True
            yeni["accessors"].append(a)
            return len(yeni["accessors"]) - 1

        tasinan = {}

        def tasi(i, hedef=None):
            if i not in tasinan:
                a = j["accessors"][i]
                tasinan[i] = erisim(dizi(j, b, i), a["componentType"], a["type"], hedef, "min" in a, a.get("normalized", False))
            return tasinan[i]

        def resim(goruntu, ad):
            tamam, ham = cv2.imencode(".png", goruntu, [cv2.IMWRITE_PNG_COMPRESSION, 9])
            assert tamam
            yeni["images"].append({"name": ad, "mimeType": "image/png", "bufferView": gorunum(ham.tobytes())})
            yeni["textures"].append({"sampler": 0, "source": len(yeni["images"]) - 1, "name": ad})
            return len(yeni["textures"]) - 1

        eski_doku, eski_malzeme = {}, {}

        def dokuyu_tasi(t):
            kaynak = j["textures"][t]["source"]
            if kaynak not in eski_doku:
                r = j["images"][kaynak]
                g = j["bufferViews"][r["bufferView"]]
                ham = np.frombuffer(bytes(b[g.get("byteOffset", 0):g.get("byteOffset", 0) + g["byteLength"]]), np.uint8)
                goruntu = cv2.imdecode(ham, cv2.IMREAD_UNCHANGED)
                if max(goruntu.shape[:2]) > 1024:
                    goruntu = cv2.resize(goruntu, (1024, 1024), interpolation=cv2.INTER_AREA)
                if renk_degistir and r["name"] in renk_degistir:
                    goruntu = renk_degistir[r["name"]](goruntu)
                eski_doku[kaynak] = resim(goruntu, r["name"])
            return eski_doku[kaynak]

        def malzemeyi_tasi(i):
            if i not in eski_malzeme:
                m = json.loads(json.dumps(j["materials"][i]))
                for yer in (m.get("pbrMetallicRoughness", {}).get("baseColorTexture"), m.get("pbrMetallicRoughness", {}).get("metallicRoughnessTexture"),
                            m.get("normalTexture"), m.get("occlusionTexture"), m.get("emissiveTexture")):
                    if yer:
                        yer["index"] = dokuyu_tasi(yer["index"])
                if malzeme_degistir and m["name"] in malzeme_degistir:
                    malzeme_degistir[m["name"]](m)
                yeni["materials"].append(m)
                eski_malzeme[i] = len(yeni["materials"]) - 1
            return eski_malzeme[i]

        # İskelet düğümleri olduğu gibi kalır, hazır parça düğümlerinden yalnız istenenler
        tut, harita = [], {}
        for i, d in enumerate(j["nodes"]):
            if "mesh" not in d or j["meshes"][d["mesh"]]["name"] in kalan:
                harita[i] = len(tut)
                tut.append(json.loads(json.dumps(d)))
        for d in tut:
            if "children" in d:
                d["children"] = [harita[c] for c in d["children"] if c in harita]
            if "mesh" in d:
                eski = j["meshes"][d["mesh"]]
                m = {"name": eski["name"], "primitives": []}
                for p in eski["primitives"]:
                    # COLOR_0 taşınmaz: karakterlerin malzemesi onu kullanmıyor
                    m["primitives"].append({"attributes": {a: tasi(x, 34962) for a, x in p["attributes"].items() if a != "COLOR_0"},
                                            "indices": tasi(p["indices"], 34963), "material": malzemeyi_tasi(p["material"])})
                yeni["meshes"].append(m)
                d["mesh"] = len(yeni["meshes"]) - 1
        yeni["nodes"] = tut
        yeni["scenes"] = [{**s, "nodes": [harita[n] for n in s["nodes"] if n in harita]} for s in j["scenes"]]
        deri = j["skins"][0]
        yeni["skins"] = [{**{k: v for k, v in deri.items() if k != "skeleton"}, "joints": [harita[k] for k in deri["joints"]], "inverseBindMatrices": tasi(deri["inverseBindMatrices"])}]

        for a in j["animations"]:
            if a["name"] in eylemler:
                yeni["animations"].append({"name": a["name"], "channels": [{"sampler": c["sampler"], "target": {**c["target"], "node": harita[c["target"]["node"]]}} for c in a["channels"]],
                                           "samplers": [{**s, "input": tasi(s["input"]), "output": tasi(s["output"])} for s in a["samplers"]]})

        # Yeni parçalar tek gövdede, malzeme başına bir bölüm
        ilkel, toplam = [], 0
        for ad, m in self.malzemeler.items():
            ps = [p for p in self.parcalar if p.malzeme == ad]
            if not ps:
                continue
            kay, vs, fs, uvs, ws, ns = 0, [], [], [], [], []
            for p in ps:
                vs.append(p.v); uvs.append(p.uv); ws.append(p.w); ns.append(normaller(p.v, p.f)); fs.append(p.f + kay)
                kay += len(p.v)
            v, f, uv, w, n = np.vstack(vs), np.vstack(fs), np.vstack(uvs), np.vstack(ws), np.vstack(ns)
            sira = np.argsort(-w, 1, kind="stable")[:, :4]
            guc = np.take_along_axis(w, sira, 1)
            guc /= guc.sum(1, keepdims=True)
            toplam += len(f)

            def rgb(x):
                kanal = [2, 1, 0, 3] if x.shape[2] == 4 else [2, 1, 0]
                return (np.clip(x[..., kanal], 0, 1) * 255 + 0.5).astype(np.uint8)
            tanim = {"name": f"MI_{ad}", "doubleSided": m["cift"], "pbrMetallicRoughness": {"baseColorTexture": {"index": resim(rgb(m["renk"]), f"T_{ad}_Renk")},
                     "metallicRoughnessTexture": {"index": resim(rgb(m["orm"]), f"T_{ad}_ORM")}}, "normalTexture": {"index": resim(rgb(m["normal"]), f"T_{ad}_Normal")}}
            if m["maske"]:
                tanim.update(alphaMode="MASK", alphaCutoff=0.4)
            ekler = {}
            if m["isima"] is not None:
                tanim["emissiveFactor"] = list(m["isima"])
                ekler["KHR_materials_emissive_strength"] = {"emissiveStrength": m["isima_gucu"]}
            if m["yansima"] is not None:
                ekler["KHR_materials_specular"] = {"specularFactor": m["yansima"]}
            if ekler:
                tanim["extensions"] = ekler
                yeni["extensionsUsed"] = sorted(set(yeni.get("extensionsUsed", [])) | set(ekler))
            yeni["materials"].append(tanim)
            ilkel.append({"attributes": {"POSITION": erisim(v.astype(np.float32), 5126, "VEC3", 34962, True), "NORMAL": erisim(n.astype(np.float32), 5126, "VEC3", 34962),
                          "TEXCOORD_0": erisim(uv.astype(np.float32), 5126, "VEC2", 34962), "JOINTS_0": erisim(sira.astype(np.uint16), 5123, "VEC4", 34962),
                          "WEIGHTS_0": erisim(guc.astype(np.float32), 5126, "VEC4", 34962)},
                          "indices": erisim(f.reshape(-1, 1).astype(np.uint32), 5125, "SCALAR", 34963), "material": len(yeni["materials"]) - 1})
        yeni["meshes"].append({"name": govde_adi, "primitives": ilkel})
        yeni["nodes"].append({"name": govde_adi, "mesh": len(yeni["meshes"]) - 1, "skin": 0})
        kok = next((i for i, d in enumerate(tut[:-1]) if any("mesh" in tut[c] for c in d.get("children", []) if c < len(tut))), None)
        (yeni["nodes"][kok].setdefault("children", []) if kok is not None else yeni["scenes"][0]["nodes"]).append(len(yeni["nodes"]) - 1)
        if not yeni["animations"]:
            del yeni["animations"]
        glb_yaz(cikti, yeni, veri)
        print(f"{os.path.basename(cikti)}: yeni {toplam} üçgen, {len(ilkel)} malzeme, {os.path.getsize(cikti) / 1e6:.1f} MB")


class Tup:
    """Bir eksenin çevresine sarılan kumaş ya da levha: r[sıra, açı] eksenden uzaklık."""

    def __init__(self, orta, a_yon, b_yon, acilar, r):
        self.orta, self.a, self.b, self.acilar, self.r = np.asarray(orta, float), np.asarray(a_yon, float), np.asarray(b_yon, float), np.asarray(acilar, float), r

    def nokta(self, ek=0.0):
        yon = self.a[:, None] * np.sin(self.acilar)[None, :, None] + self.b[:, None] * np.cos(self.acilar)[None, :, None]
        return self.orta[:, None] + yon * (self.r + ek)[..., None]

    def yuzeyde(self, s, aci, ek=0.0):
        """Kesirli sıra ve açıdaki yüzey noktası."""
        s, aci = np.broadcast_arrays(np.asarray(s, float), np.asarray(aci, float))
        i = np.clip(np.floor(s).astype(int), 0, len(self.orta) - 2)
        t = np.clip(s - i, 0, 1)
        u = np.interp(((aci - self.acilar[0]) % TAU) + self.acilar[0], self.acilar, np.arange(len(self.acilar)))
        k = np.clip(np.floor(u).astype(int), 0, len(self.acilar) - 2)
        z = u - k
        r = (self.r[i, k] * (1 - z) + self.r[i, k + 1] * z) * (1 - t) + (self.r[i + 1, k] * (1 - z) + self.r[i + 1, k + 1] * z) * t + ek
        ar = lambda d: d[i] * (1 - t)[..., None] + d[i + 1] * t[..., None]
        yon = birim(ar(self.a) * np.sin(aci)[..., None] + ar(self.b) * np.cos(aci)[..., None])
        return ar(self.orta) + yon * r[..., None], yon


class Yuzey:
    """Dikilmiş kumaşın kendisi: Tup gibi sorulur, ama itilmiş ve yakası kapanmış son hâline oturur."""

    def __init__(self, p, acilar):
        self.p, self.acilar = p, acilar
        self.n = normaller(p.reshape(-1, 3), izgara(*p.shape[:2])).reshape(p.shape)
        disa = ((p - p.mean(1, keepdims=True)) * self.n).sum()
        self.n = self.n * (1 if disa > 0 else -1)

    def yuzeyde(self, s, aci, ek=0.0):
        s, aci = np.broadcast_arrays(np.asarray(s, float), np.asarray(aci, float))
        i = np.clip(np.floor(s).astype(int), 0, len(self.p) - 2)
        t = np.clip(s - i, 0, 1)[..., None]
        u = np.interp(((aci - self.acilar[0]) % TAU) + self.acilar[0], self.acilar, np.arange(len(self.acilar)))
        k = np.clip(np.floor(u).astype(int), 0, len(self.acilar) - 2)
        z = (u - k)[..., None]
        al = lambda d: (d[i, k] * (1 - z) + d[i, k + 1] * z) * (1 - t) + (d[i + 1, k] * (1 - z) + d[i + 1, k + 1] * z) * t
        yon = birim(al(self.n))
        return al(self.p) + yon * np.asarray(ek, float)[..., None], yon


def sar(m, orta, a_yon, b_yon, bv, bf, bosluk=0.01, aci_sayisi=72, yumusatma=1.6, en_cok=None, aralik=(-np.pi, np.pi)):
    """Gövdeyi saran tüp: ışınla ölçülen yüzeyin biraz dışında, yumuşatılmış ama gövdeye girmeyen."""
    acilar = np.linspace(aralik[0], aralik[1], aci_sayisi)
    orta, a_yon, b_yon = np.asarray(orta, float), np.asarray(a_yon, float), np.asarray(b_yon, float)
    yon = a_yon[:, None] * np.sin(acilar)[None, :, None] + b_yon[:, None] * np.cos(acilar)[None, :, None]
    bas = np.broadcast_to(orta[:, None], yon.shape)
    r = isin(bas.reshape(-1, 3), yon.reshape(-1, 3), bv, bf).reshape(yon.shape[:2])
    for i in range(len(r)):
        dolu = ~np.isnan(r[i])
        r[i] = np.interp(acilar, acilar[dolu], r[i][dolu]) if dolu.sum() > 3 else np.nan
    satir = np.isnan(r).any(1)
    if satir.any():
        iyi = np.flatnonzero(~satir)
        for i in np.flatnonzero(satir):
            r[i] = r[iyi[np.argmin(np.abs(iyi - i))]]
    if en_cok is not None:
        r = np.minimum(r, np.broadcast_to(np.asarray(en_cok, float).reshape(-1, 1) if np.ndim(en_cok) == 1 else en_cok, r.shape))
    tam = abs(aralik[1] - aralik[0] - TAU) < 1e-6
    govde = r.copy()
    if tam:
        genis = np.hstack([r[:, -13:-1], r, r[:, 1:13]])
        r = cv2.GaussianBlur(genis.astype(np.float32), (0, 0), yumusatma, borderType=cv2.BORDER_REPLICATE)[:, 12:-12].astype(float)
        r[:, -1] = r[:, 0]
    else:
        r = cv2.GaussianBlur(r.astype(np.float32), (0, 0), yumusatma, borderType=cv2.BORDER_REPLICATE).astype(float)
    return Tup(orta, a_yon, b_yon, acilar, np.maximum(r, govde - 0.002) + bosluk)


def ag_yumusat(w, n, m, tur=6, kapali=True):
    g = w.reshape(n, m, -1)
    for _ in range(tur):
        y = np.concatenate([g[:1], g, g[-1:]])
        yan = np.concatenate([g[:, -2:-1], g, g[:, 1:2]], 1) if kapali else np.concatenate([g[:, :1], g, g[:, -1:]], 1)
        g = 0.4 * g + 0.15 * (y[:-2] + y[2:] + yan[:, :-2] + yan[:, 2:])
        if kapali:
            g[:, -1] = g[:, 0]
    return g.reshape(n * m, -1)


def izgara_uv(p, olcek):
    """Izgaranın kumaş gibi açılmış hâli: u açı boyunca, v sıra boyunca metre."""
    en = np.linalg.norm(np.diff(p, axis=1), axis=-1).mean(0)
    boy = np.linalg.norm(np.diff(p, axis=0), axis=-1).mean(1)
    u, v = np.concatenate([[0], np.cumsum(en)]) / olcek, np.concatenate([[0], np.cumsum(boy)]) / olcek
    # Dikişte desen kırılmasın
    if np.allclose(p[:, 0], p[:, -1], atol=1e-4) and u[-1] > 0.5:
        u *= round(u[-1]) / u[-1]
    return np.stack(np.broadcast_arrays(u[None], v[:, None]), -1).reshape(-1, 2)


def kalinlik(v, n, m, ne):
    """Açık ızgaraya arka yüz ve kenar ekler: v ön yüz, ne kadar içeri (ızgara normaline göre)."""
    f = izgara(n, m)
    nn = normaller(v, f)
    i = np.arange(n * m).reshape(n, m)
    kenar = np.concatenate([i[0], i[1:, -1], i[-1, ::-1][1:], i[::-1, 0][1:-1], i[0, :1]])
    k = len(kenar)
    yan = np.vstack([v[kenar], (v - nn * ne)[kenar]])
    fy = np.array([[a, a + k, a + 1 + k] for a in range(k - 1)] + [[a, a + 1 + k, a + 1] for a in range(k - 1)])
    vv = np.vstack([v, v - nn * ne, yan])
    # Hangi yöne dönük olduğu önemsiz: malzeme çift yüzlü, normal dışarı baksın
    return vv, np.vstack([f, f[:, ::-1] + n * m, fy + 2 * n * m]), np.concatenate([i.ravel(), i.ravel(), kenar, kenar])


def supur(eksen, yaricap, dilim=14, yukari=(0, 1, 0), basik=1.0):
    """Eğri boyunca süpürülen, kalınlığı değişen boru; ilk ve son halka kapalı. Köşeler, üçgenler, uv ve halka sırası."""
    p = np.asarray(eksen, float)
    t = birim(np.gradient(p, axis=0))
    n = np.zeros_like(p)
    n[0] = birim(np.cross(np.cross(t[0], yukari), t[0]))
    for i in range(1, len(p)):
        n[i] = birim(n[i - 1] - t[i] * (n[i - 1] @ t[i]))
    y = np.cross(t, n)
    a = np.linspace(0, TAU, dilim + 1)
    yc = np.broadcast_to(np.asarray(yaricap, float), (len(p),)) if np.ndim(yaricap) < 2 else np.asarray(yaricap)
    v = p[:, None] + (n[:, None] * np.cos(a)[None, :, None] * basik + y[:, None] * np.sin(a)[None, :, None]) * (yc[:, None, None] if yc.ndim == 1 else yc[..., None])
    boy = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    uv = np.stack(np.broadcast_arrays(a[None] / TAU, boy[:, None]), -1)
    k, m = v.shape[:2]
    f = izgara(k, m)[:, ::-1]
    vv, uu, sira = v.reshape(-1, 3), uv.reshape(-1, 2), np.repeat(np.arange(k), m)
    for uc in (0, k - 1):
        o = len(vv)
        vv, uu, sira = np.vstack([vv, p[uc]]), np.vstack([uu, [0.5, boy[uc]]]), np.append(sira, uc)
        h = np.arange(m - 1) + uc * m
        f = np.vstack([f, np.stack([h, h + 1, np.full(m - 1, o)], 1)[:, ::-1 if uc else 1]])
    return vv, f, uu, sira


def kart(yol_, en, normal, sutun, sutunlar, n):
    """Saç teli kartı: yol boyunca şerit. normal: şeridin baktığı yön."""
    p = yol(yol_, n)
    t = birim(np.gradient(p, axis=0))
    yan = birim(np.cross(np.broadcast_to(normal, t.shape), t))
    yuz = np.cross(t, yan)
    s = np.linspace(0, 1, n)[:, None]
    en = en * (0.75 + 0.5 * np.sin(np.pi * np.minimum(s, 0.75)))
    v = np.stack([p - yan * en / 2 - yuz * en * 0.12, p, p + yan * en / 2 - yuz * en * 0.12], 1)
    u = (sutun + np.array([0.02, 0.5, 0.98])) / sutunlar
    uv = np.stack(np.broadcast_arrays(u[None], 0.01 + s * 0.98), -1)
    return v.reshape(-1, 3), izgara(n, 3), uv.reshape(-1, 2), np.repeat(s[:, 0], 3)


# --- dokular: yükseklik ve renk resimleri, hepsi 0-1 RGB ve dört yandan döşenebilir

def gurultu(b, hucre, tohum, oktav=3):
    r, top, guc = np.random.default_rng(tohum), np.zeros((b, b), np.float32), 1.0
    for o in range(oktav):
        n = max(2, int(b / hucre * 2 ** o))
        d = np.pad(r.random((n, n)).astype(np.float32), 2, mode="wrap")
        k = b / n
        buyuk = cv2.resize(d, None, fx=k, fy=k, interpolation=cv2.INTER_CUBIC)
        o2 = int(round(2 * k))
        top += guc * cv2.resize(buyuk[o2:o2 + int(round(n * k)), o2:o2 + int(round(n * k))], (b, b))
        guc *= 0.5
    return (top - top.min()) / (top.max() - top.min())


def boya(*c):
    return np.array(c, np.float32) / 255


def karis(a, b, t):
    return a * (1 - t[..., None]) + b * t[..., None]


def dokuma(b, tel, tohum):
    """Bez dokuması: atkı ve çözgü iplikleri."""
    y, x = np.mgrid[0:b, 0:b].astype(np.float32) * tel / b * np.pi
    g = 0.7 + 0.6 * gurultu(b, 40, tohum)
    ust = np.sin(x) * np.sin(y) > 0
    return np.where(ust, np.abs(np.sin(x)) ** 0.6, np.abs(np.sin(y)) ** 0.6) * g


def demir(b, tohum, koyu=boya(46, 45, 46), acik=boya(118, 114, 110), pas=boya(74, 44, 28)):
    """Dövme demir: çekiç izleri, çizikler, girintilerde pas."""
    r = np.random.default_rng(tohum)
    iz, leke = gurultu(b, b / 14, tohum, 2), gurultu(b, b / 5, tohum + 1, 5)
    cizik = np.zeros((b, b), np.float32)
    for _ in range(420):
        x, y, a, u = r.integers(0, b), r.integers(0, b), r.normal(0.6, 0.5), r.integers(b // 60, b // 9)
        cv2.line(cizik, (int(x), int(y)), (int(x + np.cos(a) * u), int(y + np.sin(a) * u)), float(r.uniform(0.2, 1)), 1, cv2.LINE_AA)
    renk = karis(np.broadcast_to(koyu, (b, b, 3)), np.broadcast_to(acik, (b, b, 3)), np.clip(0.25 + 0.5 * iz + 0.35 * cizik, 0, 1))
    pasli = yumusak(0.56, 0.74, leke)
    renk = karis(renk, np.broadcast_to(pas, (b, b, 3)) * (0.7 + 0.6 * gurultu(b, 12, tohum + 2))[..., None], pasli * 0.75)
    return renk, iz * 3.0 - cizik * 0.25 + leke * 0.8, np.clip(0.36 + 0.42 * pasli + 0.16 * (1 - iz), 0, 1), 1 - pasli * 0.7


def zincir(b, sira):
    """Zırh halkaları: her halka komşularının altından üstünden geçer."""
    y, x = np.mgrid[0:b, 0:b].astype(np.float32) / b * sira
    yuk = np.zeros((b, b), np.float32)
    for kx, ky, yon in ((0, 0, 1), (0.5, 0.5, -1), (0.5, 0, -1), (0, 0.5, 1)):
        u, v = (x + kx) % 1 - 0.5, (y + ky) % 1 - 0.5
        d = np.abs(np.hypot(u, v * 1.15) - 0.36)
        yuk = np.maximum(yuk, np.clip(1 - (d / 0.105) ** 2, 0, 1) ** 0.5 * (0.75 + 0.5 * yon * u))
    return yuk


def pullar(b, sira, sivri=0.5):
    """Üst üste binen yılan pulları; yükseklik ve her pulun kimliği."""
    y, x = np.mgrid[0:b, 0:b].astype(np.float32) / b * sira
    yuk, kim = np.full((b, b), -1, np.float32), np.zeros((b, b), np.float32)
    for dy in (2, 1, 0, -1):
        s = np.floor(y) + dy
        kay = (s % 2) * 0.5
        u, v = (x + kay) % 1 - 0.5, y - s
        # v: 0 kökte, 1,7 uçta
        en = 0.60 * np.clip(1 - ((v - 0.55) / 1.15) ** 2, 0, 1) ** sivri
        icte = (np.abs(u) < en) & (v > -0.5) & (v < 1.7)
        k = np.abs(u) / np.maximum(en, 1e-3)
        h = 0.25 + 0.5 * v / 1.7 + 0.25 * (1 - k ** 2) + 0.18 * np.clip(1 - np.abs(u) / 0.06, 0, 1)
        ust = icte & (h > yuk)
        yuk = np.where(ust, h, yuk)
        kim = np.where(ust, np.modf(np.sin((np.floor(x + kay) % sira) * 12.9 + (s % sira) * 78.2) * 43758)[0] ** 2, kim)
    return np.clip(yuk, 0, 1), kim


def teller(b, sutun, renk, ucak, tohum, sik=150, kivrim=0.12):
    """Saç, sakal ve kürk için saydam kartlar: her sütunda bir tutam, kökü üstte."""
    r = np.random.default_rng(tohum)
    g = b // sutun
    alfa, ton, yuk = np.zeros((b, b), np.float32), np.full((b, b), 0.5, np.float32), np.zeros((b, b), np.float32)
    for s in range(sutun):
        for t in range(sik):
            x0 = r.beta(1.6, 1.6)
            uc = np.clip(x0 + r.normal(0, 0.14) + (0.5 - x0) * 0.5, 0.06, 0.94)
            boy = np.clip(r.normal(0.88, 0.13), 0.4, 1.0) * (1 - 0.35 * abs(x0 - 0.5) * 2)
            faz, buk = r.uniform(0, TAU), r.normal(0, kivrim)
            v = np.linspace(0, boy, 40)
            x = x0 + (uc - x0) * v ** 1.4 + buk * np.sin(v * 5 + faz) * v * 0.5
            nok = np.stack([s * g + np.clip(x, 0.03, 0.97) * g, v * (b - 1)], 1)
            en, c, h = r.uniform(1.6, 3.4) * b / 1024, float(r.uniform(0, 1)), float(t / sik)
            for i in range(39):
                kal = max(1, int(round(en * (1 - 0.65 * v[i] / boy))))
                a, z = tuple(int(q * 16) for q in nok[i]), tuple(int(q * 16) for q in nok[i + 1])
                cv2.line(alfa, a, z, 1.0, kal, cv2.LINE_AA, 4)
                cv2.line(ton, a, z, c, kal, cv2.LINE_8, 4)
                cv2.line(yuk, a, z, h, kal, cv2.LINE_8, 4)
    v = np.linspace(0, 1, b)[:, None] * np.ones((1, b))
    c = karis(np.broadcast_to(renk, (b, b, 3)), np.broadcast_to(ucak, (b, b, 3)), np.clip(yumusak(0.2, 1, v) * 0.7 + (ton - 0.5) * 0.8, 0, 1))
    c = c * (0.62 + 0.55 * yuk + 0.25 * ton)[..., None]
    return np.dstack([np.clip(c, 0, 1), np.clip(alfa, 0, 1)]), yuk * 1.5
