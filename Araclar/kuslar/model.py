"""Kuş modelleri: gövde kesitlerden, kanat ve kuyruk doku.py'nin çizdiği tüylerin üstüne ince ağlardan kurulur.

  blender -b --factory-startup -P Araclar/kuslar/model.py -- <doku klasörü> <çıktı klasörü>

Her kuş için SM_<ad>_Duran ve/ya da SM_<ad>_Ucan .glb yazar. İkinci ve üçüncü UV kanalı oyundaki hareketi taşır:
UV1 = (kanat mı, başın payı), UV2 = (hangi bacak: -1, 0, 1; 0). Malzeme bunlarla kanadı çırpar, başı eğer, adım attırır.
"""

import math
import os
import random
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import olcu

KENAR = 12


def uv(bolme, x, y):
    """Bölmenin içindeki yer: x soldan, y üstten, 0-1."""
    pay = 0.004
    x, y = min(1 - pay, max(pay, x)), min(1 - pay, max(pay, y))
    return bolme[0] + (bolme[2] - bolme[0]) * x, bolme[3] - (bolme[3] - bolme[1]) * y


class Ag:
    def __init__(self):
        self.n, self.y, self.k = [], [], []

    def nokta(self, p, kanat=0.0, bas=0.0, bacak=0.0):
        self.n.append((Vector(p), kanat, bas, bacak))
        return len(self.n) - 1

    def yuz(self, *kose):
        """kose: (nokta no, (u, v))"""
        self.y.append([k[0] for k in kose])
        self.k.append([k[1] for k in kose])

    def izgara(self, noktalar, uvler, ters=False):
        """noktalar[i][j] nokta numaraları"""
        for i in range(len(noktalar) - 1):
            for j in range(len(noktalar[0]) - 1):
                k = [(noktalar[a][b], uvler[a][b]) for a, b in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))]
                self.yuz(*(k[::-1] if ters else k))


def egri(kesit, bol):
    """Kesitlerin arasını Catmull-Rom ile yumuşatır; (yer payı, x, z, en, boy) döner."""
    uz = [0.0]
    for a, b in zip(kesit, kesit[1:]):
        uz.append(uz[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
    P = [kesit[0], *kesit, kesit[-1]]
    cikti = []
    for i in range(len(kesit) - 1):
        for s in range(bol):
            t = s / bol
            q = [
                0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t**3)
                for a, b, c, d in zip(*P[i : i + 4])
            ]
            cikti.append(((uz[i] + (uz[i + 1] - uz[i]) * t) / uz[-1], *q))
    cikti.append((1.0, *kesit[-1]))
    return cikti


def bas_payi(poz, x, z):
    """Boyun kökünden başa doğru 0'dan 1'e çıkan pay."""
    if "boyun" not in poz:
        return 0.0
    (x0, z0), (x1, z1) = poz["boyun"], poz["bas"]
    d = ((x - x0) * (x1 - x0) + (z - z0) * (z1 - z0)) / ((x1 - x0) ** 2 + (z1 - z0) ** 2)
    d = min(1.0, max(0.0, d))
    return d * d * (3 - 2 * d)


def govde(A, poz, bol=2):
    halkalar, uvler = [], []
    K = egri(poz["govde"], bol)
    for i, (p, x, z, en, boy) in enumerate(K):
        a, b = K[max(0, i - 1)], K[min(len(K) - 1, i + 1)]
        t = Vector((b[1] - a[1], 0, b[2] - a[2])).normalized()
        n = Vector((-t.z, 0, t.x))
        h, u = [], []
        for j in range(KENAR + 1):
            f = 2 * math.pi * j / KENAR
            # Karın sırttan biraz daha dolgun
            c, s = math.cos(f), math.sin(f)
            q = Vector((x, 0, z)) + n * boy * c + Vector((0, 1, 0)) * en * s * (1.0 if c > 0 else 1 - 0.10 * c * c)
            h.append(A.nokta(q, bas=bas_payi(poz, x, z)) if j < KENAR else h[0])
            u.append(uv(olcu.GOVDE, p, 1 - abs(1 - 2 * j / KENAR)))
        halkalar.append(h)
        uvler.append(u)
    A.izgara(halkalar, uvler)
    for uc, h, u, ters in ((0, halkalar[0], uvler[0], False), (1, halkalar[-1], uvler[-1], True)):
        k = K[0] if uc == 0 else K[-1]
        m = A.nokta((k[1], 0, k[2]), bas=bas_payi(poz, k[1], k[2]))
        for j in range(KENAR):
            y = [(m, uv(olcu.GOVDE, uc, 0.5)), (h[j], u[j]), (h[j + 1], u[j + 1])]
            A.yuz(*(y[::-1] if ters else y))


def boru(A, yol, bolme, kenar=5, yassi=1.0, bas=None, bacak=0.0, y=0.0):
    """yol: (x, z, yarıçap) ya da (x, z, yarıçap, y)."""
    H, U = [], []
    for i, p in enumerate(yol):
        a, b = yol[max(0, i - 1)], yol[min(len(yol) - 1, i + 1)]
        t = Vector((b[0] - a[0], 0, b[1] - a[1])).normalized()
        n = Vector((-t.z, 0, t.x))
        h, u = [], []
        for j in range(kenar + 1):
            f = 2 * math.pi * j / kenar
            q = (
                Vector((p[0], y + (p[3] if len(p) > 3 else 0), p[1]))
                + n * p[2] * yassi * math.cos(f)
                + Vector((0, 1, 0)) * p[2] * math.sin(f)
            )
            h.append(A.nokta(q, bas=bas or 0.0, bacak=bacak) if j < kenar else h[0])
            u.append(uv(bolme, i / (len(yol) - 1), j / kenar))
        H.append(h)
        U.append(u)
    A.izgara(H, U)


def goz(A, poz):
    x, z, r = poz["goz"]
    # Gözün oturduğu yerde başın yarı eni
    K = egri(poz["govde"], 6)
    en_yakin = min(K, key=lambda k: (k[1] - x) ** 2 + (k[2] - z) ** 2)
    dz = math.hypot(en_yakin[1] - x, en_yakin[2] - z)
    y = en_yakin[3] * math.sqrt(max(0.1, 1 - (dz / en_yakin[4]) ** 2))
    b = bas_payi(poz, x, z)
    for yan in (-1, 1):
        m = A.nokta((x, yan * (y + r * 0.42), z), bas=b)
        h = [
            A.nokta((x + r * math.cos(f), yan * (y - r * 0.12), z + r * math.sin(f)), bas=b)
            for f in [2 * math.pi * j / 8 for j in range(8)]
        ]
        for j in range(8):
            f, g = 2 * math.pi * j / 8, 2 * math.pi * (j + 1) / 8
            k = [
                (m, uv(olcu.GOZ, 0.5, 0.5)),
                (h[j], uv(olcu.GOZ, 0.5 + 0.47 * math.cos(f), 0.5 - 0.47 * math.sin(f))),
                (h[(j + 1) % 8], uv(olcu.GOZ, 0.5 + 0.47 * math.cos(g), 0.5 - 0.47 * math.sin(g))),
            ]
            A.yuz(*(k if yan < 0 else k[::-1]))


def acik_kanat(A, kus, poz):
    k = kus["kanat"]
    x0, y0, z0 = poz["kanat"]
    on, arka = olcu.kanat_siniri(k)
    gen = k["acik"] * 1.02
    S = [0, 0.12, 0.24, 0.36, 0.48, 0.60, 0.72, 0.86, 1.0]
    C = [0, 0.10, 0.28, 0.58, 1.0]
    kalin = 0.045 * (arka - on)
    for yan in (-1, 1):
        for alt in (False, True):
            N, U = [], []
            for s in S:
                sat, us = [], []
                for c in C:
                    # Önde kalın, arkaya incelen kambur kesit; uca doğru yassılaşır
                    z = math.sin(math.pi * min(1, c * 0.9 + 0.1)) * kalin * 1.6 * (1 - 0.6 * s)
                    z += (-1 if alt else 1) * kalin * 0.55 * (1 - c) ** 2 * (1 - 0.8 * s) + (
                        0 if not alt else -0.0012 * k["acik"] / 0.3
                    )
                    sat.append(A.nokta((x0 - on - (arka - on) * c, yan * (y0 + gen * s), z0 + z), kanat=1.0))
                    us.append(uv(olcu.KANAT_ALT if alt else olcu.KANAT_UST, s, c))
                N.append(sat)
                U.append(us)
            A.izgara(N, U, ters=(yan > 0) == alt)


def kapali_kanat(A, kus, poz):
    (x0, z0), (x1, z1) = poz["omuz"], poz["uc"]
    K = egri(poz["govde"], 6)
    L = math.hypot(x1 - x0, z1 - z0)
    ex, ez = (x1 - x0) / L, (z1 - z0) / L
    en = poz["kapaliEn"]
    ince = 0.014 * L / 0.22
    for yan in (-1, 1):
        N, U = [], []
        for i in range(9):
            t = i / 8
            sat, us = [], []
            for j in range(6):
                w = j / 5
                # Üst kenar sırta sarılır, uç kuyruğun üstüne doğru toplanır
                x, z = x0 + ex * L * t, z0 + ez * L * t + (0.5 - w) * en * (1 - 0.15 * t)
                x += -ez * (0.5 - w) * en * 0.5
                k = min(K, key=lambda q: (q[1] - x) ** 2 + ((q[2] - z) * 0.35) ** 2)
                h = max(-0.97, min(0.97, (z - k[2]) / k[4]))
                y = k[3] * math.sqrt(1 - h * h)
                kabar = math.sin(math.pi * min(1, 0.12 + 0.88 * w)) * (1 - 0.35 * t) + 0.25
                fazla = z - k[2] - k[4] * 0.97
                if fazla > 0:
                    # Sırtı aşan pay yukarı değil, ortaya doğru kapanır
                    z, y = z - fazla * 0.92, max(0.0, k[3] * 0.24 - fazla)
                else:
                    y = max(y, 0.10 * en * (1 - 0.5 * t))
                y += ince * kabar * min(1, 0.25 + 4 * t)
                sat.append(A.nokta((x, yan * y, z)))
                us.append(uv(olcu.KAPALI, t, w))
            N.append(sat)
            U.append(us)
        A.izgara(N, U, ters=yan > 0)


def kuyruk(A, kus, poz):
    q = kus["kuyruk"]
    x0, z0, egim, boy, acik = poz["kuyruk"]
    gen = (math.sin(math.radians(q["yay"])) * q["boy"] + q["en"]) * acik
    e = math.radians(egim)
    for alt in (False, True):
        N, U = [], []
        for i in range(3):
            t = i / 2
            sat, us = [], []
            for j in range(5):
                w = j / 4 * 2 - 1
                r = boy * t
                z = z0 + math.sin(e) * r - abs(w) ** 2 * gen * 0.22 * t - (0.0015 if alt else 0)
                sat.append(A.nokta((x0 - math.cos(e) * r, w * gen, z)))
                us.append(uv(olcu.KUYRUK_ALT if alt else olcu.KUYRUK_UST, j / 4, t))
            N.append(sat)
            U.append(us)
        A.izgara(N, U, ters=not alt)


def bacaklar(A, poz):
    ara, p = poz["bacakAra"], poz["parmak"]
    ucan = "geriBacak" in poz
    yol = poz["geriBacak"] if ucan else poz["bacak"]
    for yan in (-1, 1):
        # Budun tüylü üstü gövde renginde, altı pullu
        boru(A, yol, olcu.BACAK, 6, bacak=0 if ucan else yan, y=yan * ara)
        x, z, r = yol[-1][:3]
        for aci, uzun in ((-28, 0.92), (0, 1.0), (28, 0.92), (180, 0.5)):
            if ucan and aci == 180:
                continue
            c, s = math.cos(math.radians(aci)), math.sin(math.radians(aci))
            if ucan:
                # Uçarken parmaklar geriye toplu durur
                h = [(x, z, r), (x - p * uzun * 0.5, z, r * 0.8, s * p * 0.16), (x - p * uzun, z - 0.002, r * 0.25, s * p * 0.22)]
            else:
                h = [
                    (x, max(z, r), r * 0.95),
                    (x + c * p * uzun * 0.5, r * 0.85, r * 0.85, s * p * uzun * 0.5),
                    (x + c * p * uzun, r * 0.35, r * 0.3, s * p * uzun),
                ]
            boru(A, h, olcu.AYAK, 4, bacak=0 if ucan else yan, y=yan * ara)


def kus_yap(ad, durus):
    kus = olcu.KUSLAR[ad]
    poz = kus[durus]
    A = Ag()
    govde(A, poz, 1 if ad == "ebabil" else 3)
    bx, bz = poz["bas"]
    boru(A, poz["gaga"], olcu.GAGA, 6, kus[durus].get("gagaYassi", 1.0), bas=bas_payi(poz, bx, bz))
    goz(A, poz)
    kuyruk(A, kus, poz)
    if "kanat" in poz:
        acik_kanat(A, kus, poz)
    else:
        kapali_kanat(A, kus, poz)
    if "bacak" in poz or "geriBacak" in poz:
        bacaklar(A, poz)
    return A


def yuva_yap():
    """Leylek yuvası: iç içe geçmiş kuru dallar, ortası çukur. Çapı 1,5 m."""
    r = random.Random(12)
    A = Ag()
    for i in range(420):
        kat = r.random()
        f = r.uniform(0, 2 * math.pi)
        R = r.uniform(0.40, 0.68) * (0.80 + 0.20 * kat)
        boy = r.uniform(0.35, 0.85)
        m = Vector((math.cos(f) * R, math.sin(f) * R, 0.04 + 0.50 * kat + r.uniform(-0.02, 0.02)))
        yon = Vector(
            (-math.sin(f) + r.uniform(-0.55, 0.55), math.cos(f) + r.uniform(-0.55, 0.55), r.uniform(-0.22, 0.22))
        ).normalized()
        dal(A, m - yon * boy / 2, m + yon * boy / 2 + Vector((0, 0, r.uniform(-0.04, 0.04))), r.uniform(0.006, 0.014), r)
    # Çukurun dibi: ot ve ince dal
    for i in range(130):
        f, R = r.uniform(0, 2 * math.pi), 0.50 * math.sqrt(r.random())
        m = Vector((math.cos(f) * R, math.sin(f) * R, 0.36 + 0.12 * (R / 0.5) ** 2 + r.uniform(-0.02, 0.02)))
        g = r.uniform(0, math.pi)
        yon = Vector((math.cos(g), math.sin(g), r.uniform(-0.1, 0.1))) * r.uniform(0.15, 0.3)
        dal(A, m - yon, m + yon, r.uniform(0.004, 0.008), r)
    # Dalların arasından dibi görünmesin
    orta = A.nokta((0, 0, 0.36))
    h = [A.nokta((0.52 * math.cos(f), 0.52 * math.sin(f), 0.44)) for f in [2 * math.pi * j / 14 for j in range(14)]]
    d = [A.nokta((0.46 * math.cos(f), 0.46 * math.sin(f), 0.0)) for f in [2 * math.pi * j / 14 for j in range(14)]]
    for j in range(14):
        k = (j + 1) % 14
        A.yuz((orta, (0.5, 0.02)), (h[j], (0.2, 0.05)), (h[k], (0.8, 0.05)))
        A.yuz((h[j], (0.2, 0.05)), (d[j], (0.2, 0.01)), (d[k], (0.8, 0.01)), (h[k], (0.8, 0.05)))
    return A


def dal(A, a, b, kalin, r):
    t = (b - a).normalized()
    n = t.cross(Vector((0, 0, 1)) if abs(t.z) < 0.9 else Vector((1, 0, 0))).normalized()
    m = n.cross(t)
    v0 = r.random() * 0.8 + 0.1
    H, U = [], []
    for i, (p, k) in enumerate(((a, 1.0), (b, 0.45))):
        H.append([A.nokta(p + (n * math.cos(f) + m * math.sin(f)) * kalin * k) for f in (0, 2.09, 4.19)])
        H[-1].append(H[-1][0])
        U.append([(i, v0 + 0.02 * j) for j in range(4)])
    A.izgara(H, U)


def nesne(ad, A, doku):
    me = bpy.data.meshes.new(ad)
    me.from_pydata([p[0] for p in A.n], [], A.y)
    for no in range(3):
        L = me.uv_layers.new(name=f"UV{no}")
        i = 0
        for y, k in zip(A.y, A.k):
            for v, c in zip(y, k):
                _, kanat, bas, bacak = A.n[v]
                # glTF v'yi ters çevirir; oyunda doğru okunsun diye 1 - değer yazılır
                L.data[i].uv = c if no == 0 else (kanat, 1 - bas) if no == 1 else (bacak, 1)
                i += 1
    me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
    mal = bpy.data.materials.new(ad)
    mal.use_nodes = True
    if os.path.exists(doku):
        N = mal.node_tree
        g = N.nodes.new("ShaderNodeTexImage")
        g.image = bpy.data.images.load(doku)
        u = N.nodes.new("ShaderNodeUVMap")
        u.uv_map = "UV0"
        N.links.new(u.outputs[0], g.inputs[0])
        B = N.nodes["Principled BSDF"]
        N.links.new(g.outputs[0], B.inputs["Base Color"])
        N.links.new(g.outputs[1], B.inputs["Alpha"])
        B.inputs["Roughness"].default_value = 0.75
    me.materials.append(mal)
    o = bpy.data.objects.new(ad, me)
    bpy.context.scene.collection.objects.link(o)
    me.calc_loop_triangles()
    print("MODEL", ad, len(me.loop_triangles), "ucgen", [round(x, 3) for x in o.dimensions])
    return o


def hepsi(doku):
    doku = os.path.abspath(doku)
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    sonuc = {}
    for ad, kus in olcu.KUSLAR.items():
        for durus, ek in (("duran", "Duran"), ("ucan", "Ucan")):
            if durus in kus:
                sonuc[f"SM_{ad.capitalize()}_{ek}"] = nesne(
                    f"SM_{ad.capitalize()}_{ek}", kus_yap(ad, durus), os.path.join(doku, f"T_{ad}.png")
                )
    sonuc["SM_LeylekYuvasi"] = nesne("SM_LeylekYuvasi", yuva_yap(), os.path.join(doku, "T_dal.png"))
    return sonuc


if __name__ == "__main__":
    doku, cikti = [os.path.abspath(a) for a in sys.argv[sys.argv.index("--") + 1 :][:2]]
    os.makedirs(cikti, exist_ok=True)
    for ad, o in hepsi(doku).items():
        for x in bpy.data.objects:
            x.select_set(x is o)
        bpy.context.view_layer.objects.active = o
        # Dokular ayrı aktarılır; glb yalnız ağı taşır
        o.data.materials[0].node_tree.nodes.clear()
        bpy.ops.export_scene.gltf(
            filepath=os.path.join(cikti, ad + ".glb"),
            export_format="GLB",
            use_selection=True,
            export_yup=True,
            export_image_format="NONE",
        )
