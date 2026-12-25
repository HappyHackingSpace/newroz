"""
Kısa kollu kıyafetlerin altına çıplak önkol ve elleri ekler: Quaternius'un kıyafet paketindeki köylü erkeğin
kolu dirseğin biraz altında bitiyor, altındaki ten ayrı pakette (Universal Base Characters).

  python Araclar/kol_ekle.py <Superhero_Male_FullBody.gltf> Kaynaklar/Modeller/kawa.glb [halk_erkek.glb ...]

Ten modeli aynı iskeleti kullanır ama başparmaklarının bağlama duruşu farklıdır; tepe noktaları karakterin
duruşuna taşınır. Kolluğun içinde kalan ten, dışarı taşmasın diye kolluğa göre daraltılır ve onun ağırlıklarını
alır. Parmak boğumlarında ağırlıklar yumuşatılır; yoksa parmak bükülünce deri basamak gibi kırılır. Dosyada kol zaten varsa yenisi eklenmez.
"""
import json
import os
import struct
import sys

import numpy as np

PARCA = "Skin_Arms"
TEN = "MI_Superhero_Male"
KOLLUK = "Male_Peasant_Arms"
KESIM = 0.43  # m; dirseğin yanı, kolluğun içinde kalır
KOLLUK_UCU = 0.52
GECIS = 0.10  # kolluktan çıkınca ten bu kadar yolda kendi kalınlığına döner
PARMAKLAR = ("thumb_", "index_", "middle_", "ring_", "pinky_")
YUMUSATMA = 24  # tur
TUR = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
BOY = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def glb_oku(yol):
    with open(yol, "rb") as f:
        veri = f.read()
    if veri[:4] != b"glTF":
        sys.exit(f"{yol}: glb değil (git lfs pull çalıştırıldı mı?)")
    boy = struct.unpack("<I", veri[12:16])[0]
    ikili = struct.unpack("<I", veri[20 + boy:24 + boy])[0]
    return json.loads(veri[20:20 + boy]), bytearray(veri[28 + boy:28 + boy + ikili])


def glb_yaz(yol, belge, ikili):
    ikili += b"\0" * (-len(ikili) % 4)
    belge["buffers"][0]["byteLength"] = len(ikili)
    metin = json.dumps(belge, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
    metin += b" " * (-len(metin) % 4)
    with open(yol, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 28 + len(metin) + len(ikili)))
        f.write(struct.pack("<I4s", len(metin), b"JSON") + metin)
        f.write(struct.pack("<I4s", len(ikili), b"BIN\0") + ikili)


def dizi(belge, ikili, sira):
    a = belge["accessors"][sira]
    v = belge["bufferViews"][a["bufferView"]]
    tur, en = np.dtype(TUR[a["componentType"]]), BOY[a["type"]]
    bas = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    adim = v.get("byteStride") or tur.itemsize * en
    ham = np.frombuffer(bytes(ikili), np.uint8)
    yerler = bas + np.arange(a["count"])[:, None] * adim + np.arange(tur.itemsize * en)
    return ham[yerler].copy().view(tur).reshape(a["count"], en)


def iskelet(belge, ikili):
    """Kemik adları ve bağlama matrisleri (dünya -> kemik)."""
    deri = belge["skins"][0]
    ters = dizi(belge, ikili, deri["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(np.float64)
    return [belge["nodes"][k]["name"] for k in deri["joints"]], ters


def kollar(yol):
    """Ten modelinin KESIM'den ötesi."""
    with open(yol, encoding="utf-8") as f:
        belge = json.load(f)
    with open(os.path.join(os.path.dirname(yol), belge["buffers"][0]["uri"]), "rb") as f:
        ikili = f.read()
    ten = next(p for m in belge["meshes"] for p in m["primitives"] if belge["materials"][p["material"]]["name"] == TEN)
    al = {ad: dizi(belge, ikili, ten["attributes"][ad]) for ad in ("POSITION", "NORMAL", "TEXCOORD_0", "JOINTS_0", "WEIGHTS_0")}
    ucgen = dizi(belge, ikili, ten["indices"]).reshape(-1, 3)
    ucgen = ucgen[(np.abs(al["POSITION"][:, 0]) > KESIM)[ucgen].all(1)]
    kalan, yeni = np.unique(ucgen, return_inverse=True)
    return {ad: d[kalan] for ad, d in al.items()}, yeni.reshape(-1, 3), iskelet(belge, ikili)


def bogumlari_yumusat(konum, ucgen, adlar, ters, eklem, agirlik):
    """Boğumların çevresinde her noktanın ağırlığını komşularınınkiyle karıştırır."""
    # Doku dikişinde üst üste duran noktalar ayrılmasın diye tek nokta sayılır
    _, ilk, yer = np.unique(np.round(konum, 5), axis=0, return_index=True, return_inverse=True)
    yer = yer.ravel()
    kenar = np.unique(np.sort(yer[np.concatenate([ucgen[:, [0, 1]], ucgen[:, [1, 2]], ucgen[:, [2, 0]]])], 1), axis=0)
    kenar = kenar[kenar[:, 0] != kenar[:, 1]]
    a, b = np.concatenate([kenar, kenar[:, ::-1]]).T
    komsu = np.bincount(a, minlength=len(ilk))[:, None]

    w = np.zeros((len(ilk), len(adlar)))
    for k in range(4):
        np.add.at(w, (np.arange(len(ilk)), eklem[ilk, k]), agirlik[ilk, k])
    pay = np.zeros(len(ilk))
    for kemik, merkez in zip(adlar, np.linalg.inv(ters)[:, :3, 3]):
        if kemik.startswith(PARMAKLAR) and "leaf" not in kemik:
            yaricap = 0.03 if "_01_" in kemik else 0.02
            pay = np.maximum(pay, np.clip(1.5 - np.linalg.norm(konum[ilk] - merkez, axis=1) / yaricap, 0, 1))
    pay = pay[:, None] * 0.5
    for _ in range(YUMUSATMA):
        toplam = np.zeros_like(w)
        np.add.at(toplam, a, w[b])
        w = w * (1 - pay) + toplam / komsu * pay
    en = np.argsort(-w, axis=1, kind="stable")[:, :4]
    guc = np.take_along_axis(w, en, 1)
    eklem[:] = en[yer]
    agirlik[:] = (guc / guc.sum(1, keepdims=True))[yer]


def kolluga_sigdir(belge, ikili, adlar, ters, konum, eklem, agirlik):
    """Kolluğun altındaki teni daraltır; eklem ve ağırlıkları kolluğunkiyle karıştırıp en güçlü dördünü döndürür."""
    kolluk = next(m for m in belge["meshes"] if m["name"] == KOLLUK)["primitives"][0]["attributes"]
    k_konum = dizi(belge, ikili, kolluk["POSITION"]).astype(np.float64)
    k_eklem, k_agirlik = dizi(belge, ikili, kolluk["JOINTS_0"]), dizi(belge, ikili, kolluk["WEIGHTS_0"]).astype(np.float64)
    k_agirlik /= k_agirlik.sum(1, keepdims=True)
    yerler = np.linalg.inv(ters)[:, :3, 3]
    for yan, ek in ((1, "_l"), (-1, "_r")):
        dirsek, bilek = yerler[adlar.index("lowerarm" + ek)], yerler[adlar.index("hand" + ek)]

        def silindir(nokta):
            oran = (nokta[:, 0] - dirsek[0]) / (bilek[0] - dirsek[0])
            fark = nokta - (dirsek + oran[:, None] * (bilek - dirsek))
            return np.abs(nokta[:, 0]), np.arctan2(fark[:, 1], fark[:, 2]), np.hypot(fark[:, 1], fark[:, 2])

        kendi = np.flatnonzero(k_konum[:, 0] * yan > 0)
        kx, ka, kr = silindir(k_konum[kendi])
        sira = np.flatnonzero((konum[:, 0] * yan > 0) & (np.abs(konum[:, 0]) < KOLLUK_UCU + GECIS))
        x, a, r = silindir(konum[sira])
        for i, xi, ai, ri in zip(sira, x, a, r):
            icte = min(xi, KOLLUK_UCU)
            aci = np.abs((ka - ai + np.pi) % (2 * np.pi) - np.pi)
            yakin = (np.abs(kx - icte) < 0.035) & (aci < 0.6)
            sinir = kr[yakin].min() - 0.004 if yakin.any() else ri
            cik = np.clip((xi - KOLLUK_UCU) / GECIS, 0, 1)
            cik = cik * cik * (3 - 2 * cik)
            oran = min(1.0, sinir / ri) * (1 - cik) + cik
            eksen = dirsek + (konum[i, 0] - dirsek[0]) / (bilek[0] - dirsek[0]) * (bilek - dirsek)
            konum[i] = eksen + (konum[i] - eksen) * oran

            es = kendi[np.argmin((kx - icte) ** 2 + (aci * 0.05) ** 2)]
            toplam = {}
            for j, w in zip(eklem[i], agirlik[i]):
                toplam[int(j)] = toplam.get(int(j), 0) + w * cik
            for j, w in zip(k_eklem[es], k_agirlik[es]):
                toplam[int(j)] = toplam.get(int(j), 0) + w * (1 - cik)
            en = (sorted(toplam.items(), key=lambda c: -c[1]) + [(0, 0.0)] * 4)[:4]
            eklem[i] = [j for j, _ in en]
            agirlik[i] = np.array([w for _, w in en]) / sum(w for _, w in en)


def ekle(yol, parca, ucgen, ten_iskeleti):
    belge, ikili = glb_oku(yol)
    if any(d.get("name") == PARCA for d in belge["nodes"]):
        print(f"{yol}: kol zaten var")
        return
    adlar, ters = iskelet(belge, ikili)
    ten_adlari, ten_ters = ten_iskeleti
    cevir = np.array([adlar.index(ad) for ad in ten_adlari])
    tasi = np.linalg.inv(ters[cevir]) @ ten_ters

    agirlik = parca["WEIGHTS_0"].astype(np.float64)
    agirlik /= agirlik.sum(1, keepdims=True)
    eklem = parca["JOINTS_0"].astype(np.int64)
    # Taşımadan önce: keskin ağırlıklar duruş farkını da basamak gibi bırakır
    bogumlari_yumusat(parca["POSITION"].astype(np.float64), ucgen, ten_adlari, ten_ters, eklem, agirlik)
    karisik = np.einsum("vk,vkij->vij", agirlik, tasi[eklem])
    konum = np.einsum("vij,vj->vi", karisik[:, :3, :3], parca["POSITION"]) + karisik[:, :3, 3]
    normal = np.einsum("vij,vj->vi", karisik[:, :3, :3], parca["NORMAL"])
    normal /= np.linalg.norm(normal, axis=1, keepdims=True)
    eklem = cevir[eklem]
    kolluga_sigdir(belge, ikili, adlar, ters, konum, eklem, agirlik)

    def yaz(veri, tur, bicim, hedef, sinir=False):
        ikili.extend(b"\0" * (-len(ikili) % 4))
        belge["bufferViews"].append({"buffer": 0, "byteOffset": len(ikili), "byteLength": veri.nbytes, "target": hedef})
        ikili.extend(veri.tobytes())
        a = {"bufferView": len(belge["bufferViews"]) - 1, "componentType": tur, "count": len(veri), "type": bicim}
        if sinir:
            a.update(min=veri.min(0).tolist(), max=veri.max(0).tolist())
        belge["accessors"].append(a)
        return len(belge["accessors"]) - 1

    nitelik = {
        "POSITION": yaz(konum.astype(np.float32), 5126, "VEC3", 34962, True),
        "NORMAL": yaz(normal.astype(np.float32), 5126, "VEC3", 34962),
        "TEXCOORD_0": yaz(parca["TEXCOORD_0"].astype(np.float32), 5126, "VEC2", 34962),
        "JOINTS_0": yaz(eklem.astype(np.uint16), 5123, "VEC4", 34962),
        "WEIGHTS_0": yaz(agirlik.astype(np.float32), 5126, "VEC4", 34962),
    }
    malzeme = next(i for i, m in enumerate(belge["materials"]) if m["name"] == TEN)
    belge["meshes"].append({"name": PARCA, "primitives": [{
        "attributes": nitelik, "indices": yaz(ucgen.reshape(-1, 1).astype(np.uint16), 5123, "SCALAR", 34963), "material": malzeme}]})
    belge["nodes"].append({"name": PARCA, "mesh": len(belge["meshes"]) - 1, "skin": 0})
    bas = next(i for i, d in enumerate(belge["nodes"]) if d.get("name") == "Skin")
    ust = next(d for d in belge["nodes"] if bas in d.get("children", []))
    ust["children"].append(len(belge["nodes"]) - 1)
    glb_yaz(yol, belge, ikili)
    print(f"{yol}: {len(konum)} tepe noktası, {len(ucgen)} üçgen eklendi")


if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    kaynak = kollar(sys.argv[1])
    for hedef in sys.argv[2:]:
        ekle(hedef, *kaynak)
