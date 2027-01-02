"""
Dicle kıyısının modellerini (#103) kurar: Fiskaya'nın kayalığı ve havuzu, su kemeri, değirmen ve çarkı, iskele,
sandal, kelek, pınar ve dere taşları. Hepsi burada hesapla kurulur, dışarıdan model alınmaz.
Çıktı: Kaynaklar/Modeller/dicle_kiyisi/*.glb. Unreal'a Araclar/dicle_kiyisi_kur.py aktarır.

  blender -b --factory-startup -P Araclar/dicle_modelleri.py [-- model adı...]

Eksenler: X doğu, Y kuzey, Z yukarı, metre. Köşe rengi: R ortam gölgesi, G ıslaklık, B yosun.
"""
import math
import os
import random
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector as V, noise

CIKTI = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Kaynaklar", "Modeller", "dicle_kiyisi")
# Dokunun kaç metrede bir yinelendiği
OLCEK = {"Kaya": 3.5, "Tas": 2.4, "Ahsap": 1.0, "Deri": 0.9, "Cakil": 1.6, "Demir": 1.0, "Bez": 0.9, "Karanlik": 1.0, "Su": 0.35, "Kopuk": 1.0}
TAU = 2 * math.pi


class Model:
    """Köşe, yüz ve yüz başına UV biriktirir; sonunda tek ağ olur."""

    def __init__(self, ad, tohum=1):
        self.ad, self.k, self.y, self.uv, self.m, self.duz = ad, [], [], [], [], []
        self.r = random.Random(tohum)
        self.malzeme = []
        # Suyun köşe renkleri: R opaklık, G köpük; yalnız su modellerinde dolu
        self.renk = []

    def ekle(self, koseler, yuzler, malzeme, uvler=None, duz=False):
        o = len(self.k)
        if malzeme not in self.malzeme:
            self.malzeme.append(malzeme)
        s = OLCEK[malzeme]
        koseler = [V(p) for p in koseler]
        self.k += koseler
        for i, f in enumerate(yuzler):
            self.y.append([j + o for j in f])
            self.m.append(self.malzeme.index(malzeme))
            self.duz.append(duz)
            if uvler:
                self.uv.append(uvler[i])
                continue
            # Yüzün baktığı yönden izdüşüm
            p = [koseler[j] for j in f]
            n = V((0, 0, 0))
            for a, b in zip(p, p[1:] + p[:1]):
                n += a.cross(b)
            e = max(range(3), key=lambda q: abs(n[q]))
            self.uv.append([((q.y, q.z) if e == 0 else (q.x, q.z) if e == 1 else (q.x, q.y)) for q in p])
            self.uv[-1] = [(a / s, b / s) for a, b in self.uv[-1]]

    def kutu(self, a, b, malzeme, bol=0.0, girinti=0.0, don=None, tohum=0.0):
        """a'dan b'ye kutu; bol: yüzleri bu aralıkla böl, girinti: yüzeyi bu kadar dalgalandır (m)."""
        a, b = V(a), V(b)
        # Yerinde duran parçalar aynı gürültüyü okur ki komşu duvarların köşeleri birleşik kalsın
        tohum = tohum if don else 0.0
        n = [max(1, int(math.ceil((b[i] - a[i]) / bol))) if bol else 1 for i in range(3)]
        ks, dizin, fs = [], {}, []

        def kose(i, j, l):
            t = (i, j, l)
            if t not in dizin:
                p = V((a.x + (b.x - a.x) * i / n[0], a.y + (b.y - a.y) * j / n[1], a.z + (b.z - a.z) * l / n[2]))
                if girinti:
                    p += noise.noise_vector(p * 1.3 + V((tohum, 0, 0))) * girinti + noise.noise_vector(p * 4.1 + V((tohum, 9, 0))) * girinti * 0.4
                dizin[t] = len(ks)
                ks.append(don @ p if don else p)
            return dizin[t]

        for i in range(n[0]):
            for j in range(n[1]):
                fs.append((kose(i, j, 0), kose(i, j + 1, 0), kose(i + 1, j + 1, 0), kose(i + 1, j, 0)))
                fs.append((kose(i, j, n[2]), kose(i + 1, j, n[2]), kose(i + 1, j + 1, n[2]), kose(i, j + 1, n[2])))
        for i in range(n[0]):
            for l in range(n[2]):
                fs.append((kose(i, 0, l), kose(i + 1, 0, l), kose(i + 1, 0, l + 1), kose(i, 0, l + 1)))
                fs.append((kose(i, n[1], l), kose(i, n[1], l + 1), kose(i + 1, n[1], l + 1), kose(i + 1, n[1], l)))
        for j in range(n[1]):
            for l in range(n[2]):
                fs.append((kose(0, j, l), kose(0, j, l + 1), kose(0, j + 1, l + 1), kose(0, j + 1, l)))
                fs.append((kose(n[0], j, l), kose(n[0], j + 1, l), kose(n[0], j + 1, l + 1), kose(n[0], j, l + 1)))
        self.ekle(ks, fs, malzeme, duz=not girinti)

    def tahta(self, a, b, en, kalin, yuz=(0, 0, 1), egri=0.006, malzeme="Ahsap", pah=0.008):
        """a'dan b'ye uzanan tahta; damar boyuna gider. yuz: geniş yüzün baktığı yön."""
        a, b = V(a), V(b)
        d = b - a
        boy = d.length
        d.normalize()
        yan = V(yuz).cross(d).normalized()
        ust = d.cross(yan).normalized()
        w, h, c = en / 2, kalin / 2, min(pah, kalin * 0.3, en * 0.3)
        kesit = [(-w + c, h), (w - c, h), (w, h - c), (w, -h + c), (w - c, -h), (-w + c, -h), (-w, -h + c), (-w, h - c)]
        n = max(1, int(boy / 0.6))
        u0, v0, s = self.r.random(), self.r.random(), OLCEK[malzeme]
        ks = []
        for i in range(n + 1):
            m = a + d * boy * i / n + yan * self.r.uniform(-egri, egri) + ust * self.r.uniform(-egri, egri)
            ks += [m + yan * x + ust * z for x, z in kesit]
        cevre = [0.0]
        for p, q in zip(kesit, kesit[1:] + kesit[:1]):
            cevre.append(cevre[-1] + math.dist(p, q))
        fs, uv = [], []
        for i in range(n):
            for j in range(8):
                k = (j + 1) % 8
                fs.append((i * 8 + j, (i + 1) * 8 + j, (i + 1) * 8 + k, i * 8 + k))
                v = [v0 + boy * i / n / s / 1.6, v0 + boy * (i + 1) / n / s / 1.6]
                u = [u0 + cevre[j] / s, u0 + cevre[j + 1] / s]
                uv.append([(u[0], v[0]), (u[0], v[1]), (u[1], v[1]), (u[1], v[0])])
        for o, ters in ((0, False), (n * 8, True)):
            f = [o + j for j in range(8)]
            t = [(u0 + kesit[j][0] / s, v0 + kesit[j][1] / s * 0.4) for j in range(8)]
            fs.append(f[::-1] if ters else f)
            uv.append(t[::-1] if ters else t)
        self.ekle(ks, fs, malzeme, uv, duz=True)

    def boru(self, yol, yaricap, malzeme="Ahsap", kenar=9, puruz=0.04, kapat=True, basik=1.0):
        """Noktalardan geçen yuvarlak kesit: kazık, sırık, ip."""
        yol = [V(p) for p in yol]
        R = yaricap if isinstance(yaricap, (list, tuple)) else [yaricap] * len(yol)
        s = OLCEK[malzeme]
        ks, u0, v = [], self.r.random(), self.r.random()
        boy = [v]
        for p, q in zip(yol, yol[1:]):
            boy.append(boy[-1] + (q - p).length / s / 1.6)
        yana = None
        for i, p in enumerate(yol):
            t = (yol[min(i + 1, len(yol) - 1)] - yol[max(i - 1, 0)]).normalized()
            yana = (yana - t * yana.dot(t)).normalized() if yana and (yana - t * yana.dot(t)).length > 0.01 else t.orthogonal().normalized()
            dik = t.cross(yana)
            for j in range(kenar):
                a = TAU * j / kenar
                ks.append(p + (yana * math.cos(a) + dik * math.sin(a) * basik) * R[i] * (1 + self.r.uniform(-puruz, puruz)))
        cevre = max(1, round(TAU * max(R) / s)) if TAU * max(R) / s > 0.6 else TAU * max(R) / s
        fs, uv = [], []
        for i in range(len(yol) - 1):
            for j in range(kenar):
                k = (j + 1) % kenar
                fs.append((i * kenar + j, i * kenar + k, (i + 1) * kenar + k, (i + 1) * kenar + j))
                a, b = u0 + cevre * j / kenar, u0 + cevre * (j + 1) / kenar
                uv.append([(a, boy[i]), (b, boy[i]), (b, boy[i + 1]), (a, boy[i + 1])])
        if kapat:
            for i, ters in ((0, True), (len(yol) - 1, False)):
                f = [i * kenar + j for j in range(kenar)]
                t = [(0.5 + R[i] / s * math.cos(TAU * j / kenar), 0.5 + R[i] / s * math.sin(TAU * j / kenar)) for j in range(kenar)]
                fs.append(f[::-1] if ters else f)
                uv.append(t[::-1] if ters else t)
        self.ekle(ks, fs, malzeme, uv)

    def tas(self, yer, boyut, malzeme="Kaya", don=None, koseli=0.42, ayrinti=2):
        """Kırık, köşeli bir kaya parçası."""
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=ayrinti, radius=1)
        me = bpy.context.object.data
        t = V((self.r.random() * 90, self.r.random() * 90, 3))
        kes = [(V((self.r.gauss(0, 1), self.r.gauss(0, 1), self.r.gauss(0, 1))).normalized(), self.r.uniform(1 - koseli, 0.92)) for _ in range(13)]
        aci = Matrix.Rotation(self.r.uniform(0, TAU), 3, "Z") if don is None else don
        ks = []
        for q in me.vertices:
            p = q.co.normalized()
            for n, uzak in kes:
                fazla = p.dot(n) - uzak
                if fazla > 0:
                    p -= n * fazla
            p *= 1 + 0.10 * noise.noise(p * 2.2 + t)
            ks.append(V(yer) + aci @ V((p.x * boyut[0], p.y * boyut[1], p.z * boyut[2])))
        fs = [tuple(f.vertices) for f in me.polygons]
        bpy.data.objects.remove(bpy.context.object)
        self.ekle(ks, fs, malzeme)

    def orgu(self, a, b, kalin, yukari, malzeme="Tas", boy_z=0.22):
        """Duvarın üstüne, a'dan b'ye tek tek harpuşta taşı dizer; yukari: taşların üst kotu, boy_z: yüksekliği."""
        a, b = V(a), V(b)
        d = b - a
        boy = d.length
        d.normalize()
        aci = math.atan2(d.y, d.x)
        g = 0.0
        while g < boy - 0.05:
            u = min(self.r.uniform(0.38, 0.72), boy - g)
            m = a + d * (g + u / 2)
            don = Matrix.Translation(m) @ Matrix.Rotation(aci + self.r.uniform(-0.02, 0.02), 4, "Z")
            h = self.r.uniform(-0.015, 0.02)
            self.kutu((-u / 2 + 0.008, -kalin / 2 - self.r.uniform(0.02, 0.06), yukari - boy_z), (u / 2 - 0.008, kalin / 2 + self.r.uniform(0.02, 0.06), yukari + h),
                      malzeme, bol=0.24, girinti=0.018, don=don, tohum=self.r.random() * 50)
            g += u

    def kemer(self, merkez, aciklik, uzengi, kalin, derin, eksen, malzeme="Tas", adet=13, basik=1.0):
        """Kemer taşları: merkez açıklığın yerdeki ortası, uzengi kemerin başladığı kot; eksen: kemerin geçtiği yön (x ya da y)."""
        r, s, pah = aciklik / 2, OLCEK[malzeme], 0.010
        for i in range(adet):
            a, b = math.pi * i / adet, math.pi * (i + 1) / adet
            ks, duzlem = [], []
            dis = kalin + self.r.uniform(-0.03, 0.03)
            # Her taş ayrı yontulmuş gibi: ön yüzün kenarı pahlı, dokusu komşusundan farklı yerden
            on = [derin / 2 + self.r.uniform(0.0, 0.012) for _ in range(2)]
            yer = (self.r.random() * 7, self.r.random() * 7)
            for ek, ic in ((-on[0], pah), (-on[0] + pah, 0.0), (on[1] - pah, 0.0), (on[1], pah)):
                for aci, R in ((a + ic / r, r + ic), (b - ic / r, r + ic), (b - ic / r, r + dis - ic), (a + ic / r, r + dis - ic)):
                    yan, z = math.cos(aci) * R, uzengi + math.sin(aci) * R * basik
                    ks.append((merkez[0] + ek, merkez[1] + yan, z) if eksen == "x" else (merkez[0] + yan, merkez[1] + ek, z))
                    duzlem.append(((aci - a) * r + yer[0], R - r + yer[1], ek))
            fs, uv = [(0, 1, 2, 3), (15, 14, 13, 12)], []
            for kat in range(3):
                for q in range(4):
                    w = (q + 1) % 4
                    fs.append((kat * 4 + q, kat * 4 + 4 + q, kat * 4 + 4 + w, kat * 4 + w))
            for n, f in enumerate(fs):
                yanal = n >= 2 and (n - 2) % 4 in (1, 3)
                uv.append([((duzlem[q][1] if yanal else duzlem[q][0]) / s, (duzlem[q][1] if n < 2 else duzlem[q][2] + yer[1]) / s) for q in f])
            self.ekle(ks, fs, malzeme, uv, duz=True)

    def bitir(self, islak=None, yosun=None, golge=True, sekil=None):
        """Ağı kurar, ortam gölgesini köşelere pişirir ve glb olarak yazar."""
        me = bpy.data.meshes.new(self.ad)
        me.from_pydata([tuple(p) for p in self.k], [], self.y)
        for ad in self.malzeme:
            me.materials.append(bpy.data.materials.get(ad) or bpy.data.materials.new(ad))
        me.polygons.foreach_set("material_index", self.m)
        katman = me.uv_layers.new(name="UVMap")
        katman.data.foreach_set("uv", [x for f in self.uv for w in f for x in w])
        ob = bpy.data.objects.new(self.ad, me)
        bpy.context.collection.objects.link(ob)
        bpy.context.view_layer.objects.active = ob
        ob.select_set(True)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.normals_make_consistent(inside=False)
        bpy.ops.object.mode_set(mode="OBJECT")
        bpy.ops.object.shade_smooth_by_angle(angle=math.radians(38))
        renk = me.color_attributes.new("Renk", "BYTE_COLOR", "CORNER")
        me.color_attributes.active_color = renk
        if golge:
            sc = bpy.context.scene
            sc.render.engine = "CYCLES"
            sc.cycles.device = "CPU"
            sc.cycles.samples = 24
            sc.render.threads_mode = "FIXED"
            sc.render.threads = 8
            sc.world = sc.world or bpy.data.worlds.new("d")
            sc.world.light_settings.distance = 1.6
            sc.render.bake.target = "VERTEX_COLORS"
            bpy.ops.object.bake(type="AO")
        n = len(me.loops)
        ao = np.ones(n * 4, np.float32)
        if golge:
            renk.data.foreach_get("color_srgb", ao)
        ao = ao.reshape(-1, 4)
        # Gölge köşenin bütün yüzlerinde ortak olsun
        kose = np.empty(n, np.int32)
        me.loops.foreach_get("vertex_index", kose)
        sonuc = np.ones((n, 4), np.float32)
        sonuc[:, 0] = np.clip(ao[:, 0], 0.12, 1)
        P = np.array([tuple(p) for p in self.k])
        N = np.empty(len(P) * 3, np.float32)
        me.vertices.foreach_get("normal", N)
        N = N.reshape(-1, 3)
        for kanal, islev in ((1, islak), (2, yosun)):
            d = np.array([islev(V(p), V(q)) if islev else 0.0 for p, q in zip(P, N)], np.float32)
            sonuc[:, kanal] = np.clip(d, 0, 1)[kose]
        if self.renk:
            sonuc[:, :3] = np.array(self.renk, np.float32)[kose]
        renk.data.foreach_set("color_srgb", sonuc.ravel())
        os.makedirs(CIKTI, exist_ok=True)
        yol = os.path.join(CIKTI, self.ad + ".glb")
        bpy.ops.export_scene.gltf(filepath=yol, export_format="GLB", use_selection=True, export_animations=False, export_yup=True,
                                  export_vertex_color="ACTIVE", export_all_vertex_colors=False, export_tangents=False)
        ob.select_set(False)
        ob.hide_render = True
        print("MODEL", self.ad, len(self.k), "köşe", sum(len(f) - 2 for f in self.y), "üçgen", os.path.getsize(yol) // 1024, "KB")


def yumusak(a, b, x):
    t = min(max((x - a) / (b - a), 0), 1)
    return t * t * (3 - 2 * t)


# --- Fiskaya: yamacın kotu (yerel X'e göre), kayalık, suyun çıktığı ağız, havuz ---------------------------
YAMAC = [(-60, 13.2), (-46.5, 13.2), (-42.5, 13.0), (-38.5, 12.35), (-34.5, 11.35), (-30.5, 10.1), (-26.5, 8.6), (-22.5, 7.0), (-18.5, 5.3),
         (-14.5, 3.65), (-10.5, 2.2), (-6.5, 1.0), (-2.5, 0.1), (1.5, -0.3), (90, -0.3)]
KAYA_UST = 9.9
YUZ = -9.0
HAVUZ, HAVUZ_R, HAVUZ_SU = V((-4.3, 0, 0)), 4.0, 2.9


def yamac(x):
    for (a, p), (b, q) in zip(YAMAC, YAMAC[1:]):
        if x <= b:
            return p + (q - p) * (x - a) / (b - a)
    return YAMAC[-1][1]


def hucreler(noktalar, sinir):
    """Voronoi hücreleri: her nokta için, komşularla ortadan kesilmiş çokgen."""
    P = np.array(noktalar)
    for i, p in enumerate(P):
        c = [np.array(q, float) for q in ((p[0] - sinir, p[1] - sinir), (p[0] + sinir, p[1] - sinir), (p[0] + sinir, p[1] + sinir), (p[0] - sinir, p[1] + sinir))]
        uz = np.hypot(*(P - p).T)
        for j in np.argsort(uz)[1:18]:
            m, n = (p + P[j]) / 2, P[j] - p
            yeni = []
            for a, b in zip(c, c[1:] + c[:1]):
                da, db = np.dot(a - m, n), np.dot(b - m, n)
                if da <= 0:
                    yeni.append(a)
                if da * db < 0:
                    yeni.append(a + (b - a) * da / (da - db))
            c = yeni
            if len(c) < 3:
                break
        if len(c) >= 3:
            yield i, c


def fiskaya():
    m = Model("SM_Fiskaya", 5)
    r = m.r
    # Bazalt sütunları: önde ince, geride kalın
    nokta = []
    for _ in range(16000):
        x, y = r.uniform(-32, -5.5), r.uniform(-27, 27)
        ara = (0.80 if abs(y) < 9 else 1.05) if x > -13 else 1.6
        if all((x - a) ** 2 + (y - b) ** 2 > ara * ara for a, b in nokta):
            nokta.append((x, y))
    for i, c in hucreler(nokta, 2.2):
        x, y = nokta[i]
        yan = 1 - yumusak(9.0, 25.0, abs(y) + 5.5 * noise.noise(V((x * 0.12, y * 0.16, 1))))
        # Kayalığın önü düz değil: girinti çıkıntılı ve basamaklı iner
        on = YUZ + 1.7 * noise.noise(V((y * 0.22, 4.2, 0))) + 0.8 * noise.noise(V((y * 0.7, 1.2, 0)))
        on = on * (1 - yumusak(0, 2.2, 2.2 - min(abs(y), 2.2)) * 0.6) + YUZ * yumusak(0, 2.2, 2.2 - min(abs(y), 2.2)) * 0.6
        inis = 1 - yumusak(on - 1.4, on + 2.1, x)
        zemin = yamac(x)
        ust = zemin + max(0, KAYA_UST - zemin) * yan * inis + 0.5 * noise.noise(V((x * 0.35, y * 0.35, 7)))
        ust = zemin + round((ust - zemin) / 0.42) * 0.42 + r.uniform(-0.1, 0.1)
        # Suyun yatağı
        if abs(y) < 1.15 and x < on + 0.4:
            ust = min(ust, KAYA_UST - 0.62)
        if math.hypot(x - HAVUZ.x, y - HAVUZ.y) < HAVUZ_R - 0.4:
            ust = min(ust, 2.2)
        if ust < zemin + 0.05:
            continue
        alt = min(yamac(x + 1.2), zemin) - 0.9
        merkez = np.mean(c, axis=0)
        ks, n = [], len(c)
        kat = max(2, int((ust - alt) / 0.8))
        egik = V((r.uniform(-0.03, 0.05), r.uniform(-0.03, 0.03), 0))
        for q in range(kat + 1):
            z = alt + (ust - alt) * q / kat
            daral = 0.985 - (0.07 if q == kat else 0) + 0.02 * r.uniform(-1, 1)
            for p in c:
                w = merkez + (p - merkez) * daral
                ks.append(V((w[0], w[1], z)) + egik * (z - alt) + noise.noise_vector(V((w[0], w[1], z)) * 1.7) * 0.07)
        ks.append(V((merkez[0], merkez[1], ust + r.uniform(0.0, 0.10))) + egik * (ust - alt))
        fs = [(q * n + j, q * n + (j + 1) % n, (q + 1) * n + (j + 1) % n, (q + 1) * n + j) for q in range(kat) for j in range(n)]
        fs += [(kat * n + j, kat * n + (j + 1) % n, len(ks) - 1) for j in range(n)]
        m.ekle(ks, fs, "Kaya")
    # Dökülmüş bloklar
    for _ in range(150):
        y = r.uniform(-25, 25)
        x = r.uniform(-9.5, 3.5) - abs(y) * 0.05
        if math.hypot(x - HAVUZ.x, y) < HAVUZ_R + 0.7 or (x > -1 and abs(y) < 2.2):
            continue
        b = r.uniform(0.25, 1.0) ** 1.4 * (1.25 if x < -4 else 0.8)
        m.tas((x, y, yamac(x) + b * 0.15), (b, b * r.uniform(0.7, 1.1), b * r.uniform(0.55, 0.85)))
    # Havuzun taş örgüsü
    n = 30
    for i in range(n):
        a, b = TAU * i / n, TAU * (i + 1) / n
        orta = (a + b) / 2
        if math.cos(orta) < -0.55 or abs(math.sin(orta)) < 0.09 and math.cos(orta) > 0:
            continue
        p = HAVUZ + V((math.cos(orta), math.sin(orta), 0)) * HAVUZ_R
        don = Matrix.Translation((p.x, p.y, 0)) @ Matrix.Rotation(orta, 4, "Z")
        g = HAVUZ_R * math.sin(math.pi / n) * 1.16
        m.kutu((-0.42, -g, yamac(p.x) - 0.8), (0.42, g, HAVUZ_SU + 0.12), "Tas", bol=0.45, girinti=0.03, don=don, tohum=i)
        m.tas((p.x, p.y, HAVUZ_SU + 0.14), (0.52, g * 0.98, 0.17), "Kaya", don=Matrix.Rotation(orta, 3, "Z"), koseli=0.25)
    # Dipte çakıl
    m.boru([(HAVUZ.x, 0, 1.6), (HAVUZ.x, 0, 2.3)], 3.8, "Cakil", 24)
    # Suyun kayadan çıktığı kemerli ağız: demir kafesli, iki yanı örme
    x0, taban = -26.0, KAYA_UST - 0.9
    for y0, y1 in ((-2.6, -0.85), (0.85, 2.6)):
        m.kutu((x0 - 4.5, y0, taban - 0.6), (x0, y1, taban + 2.75), "Tas", bol=0.45, girinti=0.03, tohum=y0)
    m.kutu((x0 - 4.5, -0.9, taban + 2.05), (x0, 0.9, taban + 2.75), "Tas", bol=0.45, girinti=0.03)
    m.kemer((x0 + 0.02, 0, 0), 1.7, taban + 1.1, 0.34, 0.5, "x")
    m.orgu((x0 - 0.15, -2.7, 0), (x0 - 0.15, 2.7, 0), 0.7, taban + 2.95)
    m.kutu((x0 - 4.4, -0.95, taban - 0.4), (x0 - 2.2, 0.95, taban + 2.1), "Karanlik")
    for i in range(6):
        m.boru([(x0 - 0.35, -0.7 + 0.28 * i, taban - 0.1), (x0 - 0.35, -0.7 + 0.28 * i, taban + 1.95)], 0.018, "Demir", 6, 0.1)
    for z in (0.7, 1.35):
        m.boru([(x0 - 0.35, -0.85, taban + z), (x0 - 0.35, 0.85, taban + z)], 0.02, "Demir", 6, 0.1)

    def islak(p, n):
        su = 1 - yumusak(1.2, 3.4, abs(p.y) + 0.8 * noise.noise(p * 0.9))
        dus = su * yumusak(-28, -25, p.x) * (1 - yumusak(-0.6, 0.6, p.x))
        havuz = 1 - yumusak(HAVUZ_SU + 0.0, HAVUZ_SU + 0.5, p.z) if math.hypot(p.x - HAVUZ.x, p.y) < HAVUZ_R + 0.1 else 0
        return max(dus, havuz)

    def yosun(p, n):
        k = 1 - yumusak(1.5, 6.5, abs(p.y))
        return max(0, (0.15 + 0.85 * k) * yumusak(0.15, 0.8, n.z + 0.35 * k) * yumusak(-0.15, 0.35, noise.noise(p * 0.8) + 0.25 * k))

    m.bitir(islak, yosun)


# --- Su kemeri: havuzdan değirmene ----------------------------------------------------------------------
KANAL_BAS, KANAL_SON, KANAL_SU = -0.7, 46.0, (2.78, 2.56)


def kanal_kot(x):
    return KANAL_SU[0] + (KANAL_SU[1] - KANAL_SU[0]) * (x - KANAL_BAS) / (KANAL_SON - KANAL_BAS)


def su_kemeri():
    m = Model("SM_SuKemeri", 9)
    ayak = [(KANAL_BAS, 11.0)] + [(11.0 + 4.3 * i + 3.1, 11.0 + 4.3 * (i + 1)) for i in range(4)]
    ayak[-1] = (ayak[-1][0], KANAL_SON)
    for i, (a, b) in enumerate(ayak):
        m.kutu((a, -0.52, -0.9), (b, 0.52, 2.1 if i else 2.15), "Tas", bol=0.5, girinti=0.028, tohum=i)
    # Kemerli açıklıklar: altından geçilir
    for i in range(4):
        orta = 11.0 + 4.3 * i + 1.55
        m.kemer((orta, 0, 0), 3.1, 1.42, 0.30, 1.06, "y", adet=15, basik=0.56)
        # Kemerin üstündeki dolgu
        for j in range(12):
            x0, x1 = orta - 1.55 + 3.1 * j / 12, orta - 1.55 + 3.1 * (j + 1) / 12
            u = min(1, max(abs(x0 - orta), abs(x1 - orta)) / 1.55)
            z = 1.42 + 0.56 * 1.55 * math.sqrt(max(0, 1 - min(abs(x0 - orta), abs(x1 - orta)) ** 2 / 1.55 ** 2)) + 0.12
            m.kutu((x0, -0.47, min(z, 2.42)), (x1, 0.47, 2.44), "Tas", bol=0.5, girinti=0.01)
    # Üstte açık su yolu: taban ve iki yan taşı
    x = KANAL_BAS
    while x < KANAL_SON - 0.01:
        b = min(x + 2.0, KANAL_SON)
        z = kanal_kot((x + b) / 2)
        m.kutu((x, -0.5, 2.05), (b, 0.5, z - 0.2), "Tas", bol=0.5, girinti=0.015, tohum=x)
        x = b
    for y in (-0.42, 0.42):
        for a in np.arange(KANAL_BAS, KANAL_SON, 6.0):
            b = min(a + 6.0, KANAL_SON)
            m.orgu((a, y, 0), (b, y, 0), 0.2, kanal_kot((a + b) / 2) + 0.12, boy_z=0.38)

    def islak(p, n):
        sizinti = yumusak(0.25, 0.55, noise.noise(V((p.x * 0.8, 3, 0)))) * yumusak(0.2, 2.6, p.z)
        return max(1 - yumusak(0.28, 0.38, abs(p.y)) if p.z > 2.2 else 0, sizinti * 0.8)

    def yosun(p, n):
        return yumusak(0.05, 0.4, noise.noise(p * 0.9)) * (0.35 + 0.65 * yumusak(1.2, 2.7, p.z)) * (1 if n.z > -0.3 else 0.2)

    m.bitir(islak, yosun)


# --- Değirmen: L biçimli, bazalt duvarlı, toprak damlı -------------------------------------------------------
KAT = 2.9
CARK = V((52.6, 0, 0.95))


def degirmen():
    m = Model("SM_Degirmen", 21)
    r = m.r
    D = dict(bol=0.5, girinti=0.03)
    x0, x1, y0, y1, dam = 46.0, 55.4, -3.3, 3.3, 5.75
    k = 0.65
    # Çarkın döndüğü göz: doğu yüzünde kemerli açık
    for a, b in ((y0, -1.6), (1.6, y1)):
        m.kutu((x0, a, -0.9), (x1, b, KAT - 0.14), "Tas", tohum=a, **D)
    m.kemer((x1 - 0.295, 0, 0), 3.2, 1.15, 0.36, 0.62, "x", adet=15, basik=0.72)
    for j in range(14):
        a, b = -1.6 + 3.2 * j / 14, -1.6 + 3.2 * (j + 1) / 14
        z = 1.15 + 0.72 * 1.6 * math.sqrt(max(0, 1 - min(abs(a), abs(b)) ** 2 / 2.56)) + 0.16
        m.kutu((x1 - 0.5, a, min(z, KAT - 0.16)), (x1, b, KAT - 0.03), "Tas", bol=0.5, girinti=0.03)
    # Arkada, kanalın girdiği yerde duvar
    m.kutu((x0, -1.62, -0.9), (x0 + 0.6, 1.62, 1.95), "Tas", tohum=4, **D)
    for a, b in ((-1.62, -0.5), (0.5, 1.62)):
        m.kutu((x0, a, 1.9), (x0 + 0.6, b, KAT - 0.14), "Tas", tohum=b, **D)
    # Gözün tavanı: döşemeyi taşıyan kirişler, üstünde döşeme tahtaları
    for x in np.arange(x0 + 0.9, x1 - 0.5, 0.95):
        if abs(x - CARK.x) < 0.3:
            x += 0.45
        m.boru([(x, -1.75, KAT - 0.22), (x, 0, KAT - 0.23), (x, 1.75, KAT - 0.22)], 0.10)
    y = y0 + k
    while y < y1 - k - 0.01:
        e = min(r.uniform(0.19, 0.27), y1 - k - y)
        for a, b in ((x0 + k, 50.5), (50.5, x1 - k)):
            m.tahta((a, y + e / 2, KAT - 0.05), (b, y + e / 2, KAT - 0.05), e - 0.008, 0.07)
        y += e
    # Üst katın duvarları; kapı kuzeyde, terasa açılır
    kapi, pencere = (47.1, 48.35, KAT + 2.0), (52.2, 52.95, KAT + 0.95, KAT + 1.7)

    def duvar_x(ya, yb, bosluklar, tohum):
        """X boyunca giden duvar; bosluklar: (x0, x1, z0, z1)."""
        x = x0
        for a, b, z0, z1 in bosluklar:
            m.kutu((x, ya, KAT - 0.18), (a, yb, dam), "Tas", tohum=tohum + x, **D)
            if z0 > KAT:
                m.kutu((a, ya, KAT - 0.18), (b, yb, z0), "Tas", tohum=tohum + a, **D)
            m.kutu((a, ya, z1), (b, yb, dam), "Tas", tohum=tohum + b, **D)
            for z in np.arange(ya + 0.09, yb, 0.16):
                m.tahta((a - 0.22, z, z1 + 0.03), (b + 0.22, z, z1 + 0.03), 0.15, 0.12)
            x = b
        m.kutu((x, ya, KAT - 0.18), (x1, yb, dam), "Tas", tohum=tohum + x, **D)

    duvar_x(y1 - k, y1, [(kapi[0], kapi[1], KAT, kapi[2]), (*pencere[:2], *pencere[2:])], 31)
    duvar_x(y0, y0 + k, [(49.0, 49.7, KAT + 0.95, KAT + 1.7), (*pencere[:2], *pencere[2:])], 41)
    m.kutu((x0, y0 + k, KAT - 0.18), (x0 + k, y1 - k, dam), "Tas", tohum=51, **D)
    for a, b in ((y0 + k, -0.4), (0.4, y1 - k)):
        m.kutu((x1 - k, a, KAT - 0.18), (x1, b, dam), "Tas", tohum=a, **D)
    m.kutu((x1 - k, -0.4, KAT - 0.18), (x1, 0.4, KAT + 0.95), "Tas", tohum=6, **D)
    m.kutu((x1 - k, -0.4, KAT + 1.75), (x1, 0.4, dam), "Tas", tohum=7, **D)
    for z in np.arange(x1 - k + 0.09, x1, 0.16):
        m.tahta((z, -0.62, KAT + 1.78), (z, 0.62, KAT + 1.78), 0.15, 0.12)
    # Pencere parmaklıkları
    for py in (y1 - k / 2, y0 + k / 2):
        for px in (52.4, 52.58, 52.76):
            m.boru([(px, py, KAT + 0.9), (px, py, KAT + 1.75)], 0.022, kenar=7)
    # Dam: yuvarlak kirişler duvardan taşar, üstünde hasır tahta, sıkıştırılmış toprak
    for x in np.arange(x0 + 0.5, x1, 0.62):
        t = r.uniform(0.42, 0.62)
        m.boru([(x, y0 - t, dam + 0.02), (x + r.uniform(-0.04, 0.04), 0, dam + 0.05), (x, y1 + t, dam + 0.02)], r.uniform(0.075, 0.1))
    y = y0 - 0.32
    while y < y1 + 0.32:
        m.tahta((x0 - 0.3, y, dam + 0.13), (x1 + 0.3, y, dam + 0.13), 0.15, 0.03, egri=0.012)
        y += 0.165
    m.kutu((x0 - 0.34, y0 - 0.36, dam + 0.15), (x1 + 0.34, y1 + 0.36, dam + 0.47), "Cakil", bol=0.55, girinti=0.05)
    # Kuzeydeki kanat: üstü teras, altı ambar
    w0, w1, h1 = 46.0, 50.4, 7.8
    m.kutu((w0, y1 - 0.02, -0.9), (w1, h1, KAT - 0.18), "Tas", tohum=70, **D)
    for x in np.arange(w0 + 0.35, w1, 0.62):
        m.boru([(x, h1 - 0.3, KAT - 0.28), (x, h1 + r.uniform(0.3, 0.5), KAT - 0.28)], 0.085)
    for i, a in enumerate(np.arange(w0, w1 - 0.1, 0.88)):
        for j, b in enumerate(np.arange(y1, h1, 0.9)):
            m.kutu((a + 0.01, b + 0.01, KAT - 0.2), (a + 0.87, b + 0.89, KAT + r.uniform(-0.03, 0.0)), "Tas", bol=0.3, girinti=0.012, tohum=i * 7 + j)
    m.orgu((w0 + 0.2, y1, 0), (w0 + 0.2, h1, 0), 0.36, KAT + 0.3, boy_z=0.36)
    m.orgu((w0, h1 - 0.2, 0), (w1, h1 - 0.2, 0), 0.36, KAT + 0.3, boy_z=0.36)
    # Terasa çıkan taş merdiven, avludan
    adet = 15
    for i in range(adet):
        a = 50.4 + 0.31 * i
        ust = KAT - KAT * (i + 1) / (adet + 1)
        m.kutu((a, y1 + 0.02, -0.7), (a + 0.33, y1 + 1.5, ust), "Tas", bol=0.4, girinti=0.012, tohum=i + 80)
    # Ambar kapısı (kapalı) ve avlu duvarı
    for i in range(5):
        m.tahta((50.44, 5.75 + 0.22 * i, 0.0), (50.44, 5.75 + 0.22 * i, 1.85), 0.21, 0.05, yuz=(1, 0, 0))
    for z in (0.4, 1.45):
        m.tahta((50.49, 5.66, z), (50.49, 6.76, z), 0.12, 0.04, yuz=(1, 0, 0))
    m.tahta((50.42, 5.5, 1.94), (50.42, 6.92, 1.94), 0.2, 0.18)
    for a, b in (((50.4, h1 - 0.25), (59.5, h1 - 0.25)), ((59.25, h1), (59.25, 6.0)), ((59.25, 3.6), (59.25, 1.9))):
        lo, hi = (min(a[0], b[0]), min(a[1], b[1])), (max(a[0], b[0]), max(a[1], b[1]))
        e = 0.22
        m.kutu((lo[0] - (e if lo[0] == hi[0] else 0), lo[1] - (e if lo[1] == hi[1] else 0), -0.8), (hi[0] + (e if lo[0] == hi[0] else 0), hi[1] + (e if lo[1] == hi[1] else 0), 1.0), "Tas", tohum=a[0], **D)
        m.orgu((*a, 0), (*b, 0), 0.5, 1.16)
    # Oluk: suyu kanaldan çarkın kaşıklarına indiren ahşap yalak
    a, b = V((46.2, 0, 2.28)), V((51.75, -0.86, 1.12))
    d = (b - a).normalized()
    yan = V((0, 0, 1)).cross(d).normalized()
    ust = d.cross(yan)
    m.tahta(a, b, 0.5, 0.06, yuz=ust)
    for s in (-1, 1):
        m.tahta(a + yan * 0.25 * s + ust * 0.16, b + yan * 0.25 * s + ust * 0.16, 0.36, 0.05, yuz=yan)
    for t in (0.35, 0.7):
        p = a.lerp(b, t)
        for s in (-1, 1):
            m.boru([p + yan * 0.34 * s + V((0, 0, 0.1)), (p.x, p.y + 0.42 * s, -0.4)], 0.06, kenar=8)
        m.tahta(p - yan * 0.42 - ust * 0.09, p + yan * 0.42 - ust * 0.09, 0.1, 0.1)
    # Çark gözünün tabanı ve mil yatağı
    m.kutu((x0 + 0.5, -1.62, -0.6), (x1 - 0.05, 1.58, 0.02), "Cakil", bol=0.5, girinti=0.05)
    m.tas((CARK.x, CARK.y, 0.08), (0.5, 0.44, 0.3))
    # Üst katta alt taş, tekne, çuvallar
    m.boru([(CARK.x, 0, KAT - 0.02), (CARK.x, 0, KAT + 0.34)], 0.78, "Kaya", 28, 0.012)
    for i in range(18):
        a, b = TAU * i / 18, TAU * (i + 1) / 18
        R = 0.98
        o = (a + b) / 2
        m.tahta((CARK.x + R * math.cos(o), R * math.sin(o), KAT), (CARK.x + R * math.cos(o), R * math.sin(o), KAT + 0.5), 0.345, 0.03, yuz=(math.cos(o), math.sin(o), 0))
    for s in (-1, 1):
        for q in (-1, 1):
            m.boru([(CARK.x + 0.75 * s, 1.12 * q, KAT), (CARK.x + 0.5 * s, 0.55 * q, KAT + 1.55)], 0.04, kenar=7)
        m.tahta((CARK.x + 0.52 * s, -0.7, KAT + 1.5), (CARK.x + 0.52 * s, 0.7, KAT + 1.5), 0.09, 0.07)
    ks = [(CARK.x + a * sx, a * sy, z) for a, z in ((0.55, KAT + 1.95), (0.12, KAT + 1.02), (0.51, KAT + 1.95), (0.09, KAT + 1.06)) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    fs = [(j, (j + 1) % 4, 4 + (j + 1) % 4, 4 + j) for j in range(4)] + [(8 + (j + 1) % 4, 8 + j, 12 + j, 12 + (j + 1) % 4) for j in range(4)] + [(4 + 0 + j - 4, 8 + j, 8 + (j + 1) % 4, (j + 1) % 4) for j in range(4)]
    m.ekle(ks, fs, "Ahsap", duz=True)
    # Duvardaki küçük rafta yağ kandili (ışığını Veri/dicleKiyisi.json verir)
    m.tahta((52.0, y0 + k, KAT + 1.32), (52.0, y0 + k + 0.2, KAT + 1.32), 0.3, 0.035)
    m.boru([(52.0, y0 + k + 0.1, KAT + 1.335), (52.0, y0 + k + 0.1, KAT + 1.35), (52.0, y0 + k + 0.1, KAT + 1.385), (52.0, y0 + k + 0.1, KAT + 1.40)], [0.045, 0.062, 0.06, 0.035], "Bez", 12, 0.02)
    for x, y, z, yat in ((54.2, 2.0, 0, 0), (53.7, 2.25, 0, 0), (54.3, 1.45, 0, 0), (54.05, 1.95, 0.52, 1), (50.0, -2.2, 0, 0), (50.5, -2.25, 0, 0), (47.2, -2.1, 0, 0)):
        cuval(m, (x, y, KAT + z), yat)

    def islak(p, n):
        goz = (1 - yumusak(1.3, 2.3, p.z)) * (1 if abs(p.y) < 1.75 else 0)
        dip = 0.5 * (1 - yumusak(0.0, 0.5, p.z + 0.25 * noise.noise(p)))
        return max(goz, dip if p.z < 1 else 0)

    def yosun(p, n):
        alt = (1 - yumusak(0.2, 1.7, p.z)) * yumusak(-0.1, 0.35, noise.noise(p * 0.9))
        ot = 0.9 * yumusak(0.6, 0.9, n.z) * yumusak(-0.25, 0.25, noise.noise(p * 0.7)) if p.z > dam + 0.3 else 0
        return max(alt, ot)

    m.bitir(islak, yosun)


def cuval(m, yer, yatik=0, boy=0.62):
    """Dolu, ağzı bağlı bez çuval."""
    r = m.r
    t = V((r.random() * 50, 0, 0))
    ks, fs, n = [], [], 18
    kesit = [(0.0, 0.004), (0.0, 0.17), (0.03, 0.25), (0.11, 0.285), (0.26, 0.28), (0.42, 0.262), (0.54, 0.215), (0.60, 0.13), (0.63, 0.06), (0.66, 0.05), (0.70, 0.085), (0.725, 0.07), (0.71, 0.004)]
    aci = Matrix.Rotation(r.uniform(0, TAU), 3, "Z")
    if yatik:
        aci = aci @ Matrix.Rotation(math.radians(84), 3, "Y")
    for z, R in kesit:
        for j in range(n):
            a = TAU * j / n
            p = V((math.cos(a) * R * 1.1, math.sin(a) * R * 0.86, z * boy / 0.7))
            p += noise.noise_vector(p * 5 + t) * 0.045
            # Ağzı büzülünce oluşan kıvrımlar
            p *= 1 + 0.10 * yumusak(0.45, 0.62, z) * (j % 2)
            ks.append(V(yer) + aci @ p + V((0, 0, 0.2 if yatik else 0)))
    for i in range(len(kesit) - 1):
        fs += [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j) for j in range(n)]
    m.ekle(ks, fs, "Bez")


def degirmen_carki():
    """Yatay çark, düşey mili ve milin ucunda dönen üst taş. Merkezi milin ortası, Z=0 çarkın hizası."""
    m = Model("SM_DegirmenCarki", 3)
    m.boru([(0, 0, -0.78), (0, 0, -0.35), (0, 0, 0.5), (0, 0, 1.9)], [0.07, 0.14, 0.13, 0.10], kenar=12)
    m.boru([(0, 0, -0.17), (0, 0, 0.17)], 0.26, kenar=16)
    for z in (-0.13, 0.13):
        m.boru([(0, 0, z - 0.025), (0, 0, z + 0.025)], 0.272, "Demir", 20, 0.0)
    n = 20
    for i in range(n):
        a = TAU * i / n
        d, t = V((math.cos(a), math.sin(a), 0)), V((-math.sin(a), math.cos(a), 0))
        # Kaşık: suyu yakalasın diye eğik ve içe bükük üç tahta
        for j, (kay, egim) in enumerate(((-0.105, 0.95), (0.0, 0.62), (0.105, 0.30))):
            yuz = (t * math.cos(egim) + V((0, 0, 1)) * math.sin(egim)).normalized()
            dik = d.cross(yuz)
            p = d * 0.5 + dik * kay
            m.tahta(p, p + d * 0.62, 0.115, 0.022, yuz=yuz, egri=0.002, pah=0.004)
        m.tahta(d * 0.22, d * 0.62, 0.09, 0.06, yuz=(0, 0, 1), egri=0.0)
    # Kaşıkları tutan çember
    k = 40
    m.boru([(math.cos(TAU * i / k) * 0.86, math.sin(TAU * i / k) * 0.86, -0.13) for i in range(k + 1)], 0.022, kenar=6, kapat=False)
    # Üst taş
    ust = KAT + 0.36 - CARK.z
    R, h = 0.74, 0.2
    ks, fs, n = [], [], 32
    for q, (rr, z) in enumerate(((R, 0), (R, h * 0.85), (R * 0.94, h), (0.15, h * 1.15), (0.13, 0))):
        ks += [(rr * math.cos(TAU * j / n), rr * math.sin(TAU * j / n), ust + z) for j in range(n)]
    for i in range(5):
        fs += [(i * n + j, i * n + (j + 1) % n, ((i + 1) % 5) * n + (j + 1) % n, ((i + 1) % 5) * n + j) for j in range(n)]
    m.ekle(ks, fs, "Kaya")
    m.tahta((-0.16, 0, ust + 0.1), (0.16, 0, ust + 0.1), 0.06, 0.05, malzeme="Demir")
    m.bitir(lambda p, n: 1 - yumusak(0.3, 0.9, p.z), lambda p, n: 0.35 * yumusak(0.0, 0.5, noise.noise(p * 3)) if p.z < 0.4 else 0)


# --- İskele: Z=0 döşemenin üstü; kıyıdan (X=0) nehre uzanır ----------------------------------------------------
def iskele():
    m = Model("SM_Iskele", 13)
    r = m.r
    boy, en, alt = 10.5, 2.3, -1.42
    for x in (0.4, 3.0, 5.6, 8.2, 10.3):
        for s in (-1, 1):
            y = s * (en / 2 - 0.12)
            ust = 0.75 if x in (5.6, 10.3) else -0.06
            m.boru([(x + r.uniform(-0.05, 0.05), y + 0.05 * s, -6.6), (x, y, -2.0), (x + r.uniform(-0.03, 0.03), y, ust)], [0.135, 0.12, 0.105])
        m.tahta((x, -en / 2 - 0.12, -0.2), (x, en / 2 + 0.12, -0.2), 0.16, 0.16)
        if x < 10:
            m.tahta((x + 0.1, -en / 2 + 0.06, -0.3), (x + 2.4, -en / 2 + 0.06, -1.5), 0.13, 0.05, yuz=(0, 1, 0))
    for y in (-0.82, 0, 0.82):
        for a, b in ((-0.6, 5.0), (4.7, boy)):
            m.tahta((a, y + (0.07 if a > 0 else 0), -0.1), (b, y + (0.07 if a > 0 else 0), -0.1), 0.1, 0.11)
    x = -0.7
    while x < boy:
        e = r.uniform(0.17, 0.26)
        m.tahta((x + e / 2, -en / 2 - r.uniform(0, 0.1), -0.022 + r.uniform(-0.006, 0.006)), (x + e / 2 + r.uniform(-0.015, 0.015), en / 2 + r.uniform(0, 0.1), -0.022 + r.uniform(-0.006, 0.006)),
                e - r.uniform(0.012, 0.03), 0.045, egri=0.004)
        x += e
    # Kıyıdan döşemeye çıkan rampa
    for i in range(5):
        y = -0.92 + 0.46 * i
        m.tahta((-2.5, y, -0.50), (-0.45, y + r.uniform(-0.02, 0.02), 0.0), 0.43, 0.05, egri=0.004)
    # Uçta suya inen basamaklar ve alçak sahanlık
    for i in range(6):
        z = -0.203 * (i + 1)
        for q in range(2):
            m.tahta((boy + 0.09 + 0.33 * i + 0.16 * q, -0.75, z), (boy + 0.09 + 0.33 * i + 0.16 * q, 0.75, z), 0.15, 0.045, egri=0.003)
    for s in (-1, 1):
        m.tahta((boy - 0.05, 0.72 * s, -0.16), (boy + 2.12, 0.72 * s, alt - 0.06), 0.2, 0.06, yuz=(0, 1, 0))
    a0, a1, yy = boy + 1.95, boy + 5.0, 2.1
    for x in (a0 + 0.15, a1 - 0.15):
        for y in (-yy + 0.12, 0, yy - 0.12):
            if y == 0 and x < a0 + 1:
                continue
            m.boru([(x, y, -6.6), (x, y, -2.4), (x + r.uniform(-0.03, 0.03), y, alt + (0.72 if x > a0 + 1 else 0.0))], [0.13, 0.115, 0.1])
        m.tahta((x, -yy, alt - 0.17), (x, yy, alt - 0.17), 0.14, 0.15)
    y = -yy
    while y < yy - 0.02:
        e = min(r.uniform(0.18, 0.25), yy - y)
        m.tahta((a0, y + e / 2, alt - 0.022), (a1, y + e / 2, alt - 0.022 + r.uniform(-0.005, 0.005)), e - r.uniform(0.012, 0.028), 0.045, egri=0.004)
        y += e
    # Bağlama halatları
    for y in (-yy + 0.12, yy - 0.12):
        p = V((a1 - 0.15, y, alt + 0.45))
        for q in range(4):
            m.boru([p + V((0.118 * math.cos(TAU * i / 12), 0.118 * math.sin(TAU * i / 12), 0.035 * q + 0.035 * i / 12)) for i in range(13)], 0.019, "Bez", 6, 0.05, kapat=False)
    for q in range(5):
        R = 0.13 + 0.045 * q
        m.boru([(1.2 + R * math.cos(TAU * i / 18), 0.8 + R * math.sin(TAU * i / 18), 0.03 + 0.012 * (q % 2)) for i in range(19)], 0.021, "Bez", 6, 0.05, kapat=False)
    m.bitir(lambda p, n: 1 - yumusak(-2.0, -1.55, p.z + 0.1 * noise.noise(p * 2)), lambda p, n: 0.7 * (1 - yumusak(-2.2, -1.5, p.z)) * yumusak(-0.2, 0.3, noise.noise(p * 2)))


# --- Sandal: Z=0 su hattı, X ileri ------------------------------------------------------------------------
def sandal():
    m = Model("SM_Sandal", 17)
    r = m.r
    B, N = 4.7, 22

    def kesit(t, q):
        """t: kıçtan başa 0-1, q: omurgadan küpeşteye 0-1."""
        q = max(q, 0)
        en = 0.74 * (0.70 + 0.30 * yumusak(0, 0.45, t))
        if t > 0.45:
            en = 0.74 * (1 - ((t - 0.45) / 0.55) ** 2.4)
        dip = -0.17 + 0.42 * max(0, (t - 0.72) / 0.28) ** 2 + 0.10 * max(0, (0.2 - t) / 0.2) ** 2
        ust = 0.36 + 0.27 * max(0, (t - 0.35) / 0.65) ** 2 + 0.06 * max(0, (0.3 - t) / 0.3) ** 2
        aci = q * math.pi / 2
        y = en * (math.sin(aci) ** 0.62 * 0.88 + 0.12 * q)
        z = dip + (ust - dip) * (1 - math.cos(aci)) ** 0.9
        x = -B / 2 + B * t + 0.16 * q * t ** 4
        return V((x, y, z))

    sira = 7
    s = OLCEK["Ahsap"]
    for yan in (-1, 1):
        for k in range(sira):
            q0, q1 = k / sira, (k + 1) / sira
            u0, v0 = r.random(), r.random()
            # Kapalı bir tahta: dış yüz, üst kenar, iç yüz, alt kenar
            ks, fs, uv = [], [], []
            for i in range(N + 1):
                t = i / N
                for q, kay in ((q0, 0.026), (q1 + 0.012, 0.012), (q1 + 0.012, -0.010), (q0, 0.002)):
                    p = kesit(t, min(q, 1))
                    n = (kesit(t, min(q + 0.03, 1.02)) - kesit(t, q - 0.03)).cross(kesit(min(t + 0.02, 1), q) - kesit(max(t - 0.02, 0), q)).normalized()
                    if n.y < 0:
                        n = -n
                    # Bindirme: her kaplama tahtasının alt kenarı bir öncekinin üstüne biner
                    p = p + n * kay
                    ks.append(V((p.x, max(p.y, 0) * yan, p.z)))
            en = (0, 0.17, 0.19, 0.36, 0.38)
            for i in range(N):
                a, b = v0 + B * i / N / 1.6, v0 + B * (i + 1) / N / 1.6
                for j in range(4):
                    l = (j + 1) % 4
                    fs.append((i * 4 + j, i * 4 + l, i * 4 + 4 + l, i * 4 + 4 + j))
                    uv.append([(u0 + en[j], a), (u0 + en[j + 1], a), (u0 + en[j + 1], b), (u0 + en[j], b)])
            for f in ((0, 1, 2, 3), (N * 4 + 3, N * 4 + 2, N * 4 + 1, N * 4)):
                fs.append(f)
                uv.append([(u0, v0), (u0 + 0.17, v0), (u0 + 0.17, v0 + 0.02), (u0, v0 + 0.02)])
            m.ekle(ks, fs, "Ahsap", uv)
        # Küpeşte
        yol = [kesit(i / 14, 1) for i in range(15)]
        for a, b in zip(yol, yol[1:]):
            m.tahta((a.x, a.y * yan, a.z + 0.02), (b.x + 0.01, b.y * yan, b.z + 0.02), 0.075, 0.045, egri=0.0)
        # Iskarmozlar
        p = kesit(0.42, 1)
        for x in (-0.07, 0.07):
            m.boru([(p.x + x, p.y * yan, p.z), (p.x + x, p.y * yan, p.z + 0.17)], 0.014, kenar=7)
        # Kürekler içeride yatar
        m.boru([(-1.55, 0.30 * yan, 0.33), (0.6, 0.34 * yan, 0.37)], 0.024, kenar=8)
        m.tahta((0.55, 0.34 * yan, 0.37), (1.25, 0.35 * yan, 0.39), 0.14, 0.022, yuz=(0, 0.25 * yan, 1))
    # Kıç aynası, baş bodoslaması
    ks = [kesit(0, i / 8) for i in range(9)]
    tam = [V((p.x, -p.y, p.z)) for p in ks[::-1]] + ks[1:]
    icte = [p + V((0.045, 0, 0)) for p in tam]
    n = len(tam)
    m.ekle(tam + icte, [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(j, j + n, (j + 1) % n + n, (j + 1) % n) for j in range(n)], "Ahsap", duz=True)
    m.boru([kesit(0.97, 0) + V((0.0, 0, -0.02)), kesit(1, 0.45) + V((0.03, 0, 0)), kesit(1, 0.8) + V((0.04, 0, 0)), kesit(1, 1) + V((0.05, 0, 0.12))], 0.042, kenar=8)
    m.tahta((-B / 2 + 0.05, 0, -0.19), (B * 0.28, 0, -0.19), 0.07, 0.07)
    # Eğriler, taban tahtaları, oturaklar
    for t in np.arange(0.1, 0.93, 0.1):
        for yan in (-1, 1):
            yol = [kesit(t, q) + V((0, -0.028, 0.012)) for q in np.linspace(0.12, 0.96, 7)]
            m.boru([V((p.x, p.y * yan, p.z)) for p in yol], 0.021, kenar=6)
    for i in range(7):
        y = -0.54 + 0.18 * i
        m.tahta((-2.27, y, 0.13), (1.55 - 0.5 * abs(y), y * 0.92, 0.13), 0.178, 0.022, egri=0.002)
    for t, z in ((0.13, 0.27), (0.47, 0.25), (0.74, 0.30)):
        p = kesit(t, 0.86)
        for dx in (-0.075, 0.075):
            m.tahta((p.x + dx, -p.y, z), (p.x + dx, p.y, z), 0.145, 0.032, egri=0.001)
    m.boru([(1.7, 0.0, 0.32), (1.85, 0.12, 0.34), (1.75, 0.2, 0.33), (1.6, 0.08, 0.33), (1.72, -0.05, 0.35), (1.9, 0.05, 0.36)], 0.016, "Bez", 6, 0.05)
    m.bitir(lambda p, n: 1 - yumusak(0.0, 0.10, p.z + 0.03 * noise.noise(p * 3)), lambda p, n: 0.3 * (1 - yumusak(-0.12, 0.02, p.z)))


# --- Kelek: şişirilmiş tulumların üstünde sırıklardan sal. Z=0 su hattı -------------------------------------
def kelek():
    m = Model("SM_Kelek", 23)
    r = m.r
    for i in range(6):
        for j in range(4):
            x, y = -2.3 + 0.92 * i + r.uniform(-0.04, 0.04), -1.42 + 0.95 * j + r.uniform(-0.04, 0.04)
            t = V((r.random() * 60, 0, 0))
            n, yol = 14, [(-0.50, 0.05), (-0.46, 0.13), (-0.36, 0.215), (-0.12, 0.25), (0.14, 0.245), (0.34, 0.19), (0.43, 0.10), (0.52, 0.055), (0.55, 0.07)]
            ks = []
            for a, R in yol:
                for q in range(n):
                    w = TAU * q / n
                    p = V((math.cos(w) * R * 1.05, a, math.sin(w) * R * 0.95))
                    p += noise.noise_vector(p * 4 + t) * 0.022
                    ks.append(p + V((x, y, 0.02)))
            fs = [(a * n + q, a * n + (q + 1) % n, (a + 1) * n + (q + 1) % n, (a + 1) * n + q) for a in range(len(yol) - 1) for q in range(n)]
            fs += [tuple(range(n))[::-1], tuple(range((len(yol) - 1) * n, len(yol) * n))]
            m.ekle(ks, fs, "Deri")
            # Bağlanmış bacaklar
            for sx in (-1, 1):
                for a in (-0.3, 0.27):
                    m.boru([(x + 0.17 * sx, y + a, 0.13), (x + 0.23 * sx, y + a * 1.08, 0.235)], [0.05, 0.026], "Deri", 7, 0.08)
    for j in range(9):
        y = -1.75 + 0.437 * j
        m.boru([(-2.9 + r.uniform(-0.15, 0.1), y, 0.30), (0, y + r.uniform(-0.04, 0.04), 0.31), (2.8 + r.uniform(-0.1, 0.2), y, 0.30)], [0.045, 0.05, 0.038], kenar=8)
    x = -2.72
    while x < 2.7:
        R = r.uniform(0.032, 0.048)
        m.boru([(x, -1.98 + r.uniform(-0.12, 0.08), 0.355 + R), (x + r.uniform(-0.03, 0.03), 0, 0.36 + R), (x + r.uniform(-0.03, 0.03), 1.98 + r.uniform(-0.08, 0.12), 0.355 + R)], [R, R, R * 0.8], kenar=7)
        x += R * 2 + r.uniform(0.004, 0.05)
    # Sırıkları birbirine bağlayan halatlar
    for y in (-1.6, -0.75, 0.75, 1.6):
        m.boru([(-2.75 + 0.25 * i, y + r.uniform(-0.02, 0.02), 0.45 + 0.012 * (i % 2)) for i in range(23)], 0.013, "Bez", 5, 0.08)
    for x, y, yat in ((-1.3, 0.5, 0), (-0.75, 0.6, 0), (-1.05, 0.05, 0), (-0.5, 0.1, 1), (-1.35, -0.45, 1), (0.1, 0.65, 0)):
        cuval(m, (x, y, 0.42), yat)
    # Dümen küreği ve sırık
    m.boru([(-3.6, 0.2, -0.15), (-1.7, -0.1, 0.9)], 0.032, kenar=8)
    m.tahta((-4.3, 0.31, -0.52), (-3.5, 0.18, -0.09), 0.2, 0.025, yuz=(0.4, 0, 1))
    m.tahta((-2.5, -0.35, 0.62), (-2.5, 0.4, 0.62), 0.09, 0.09)
    for y in (-0.3, 0.35):
        m.boru([(-2.5, y, 0.4), (-2.5, y, 0.75)], 0.035, kenar=7)
    m.boru([(-1.9, 1.55, 0.47), (2.6, 1.3, 0.47)], 0.024, kenar=7)
    m.bitir(lambda p, n: 1 - yumusak(0.05, 0.16, p.z + 0.03 * noise.noise(p * 3)), None)


# --- Pınar: yamacın dibinde taş yalaklı küçük kaynak. Z=0 yer, X öne ------------------------------------------
def pinar():
    m = Model("SM_Pinar", 29)
    r = m.r
    for a, b in ((-1.5, -0.65), (0.65, 1.5)):
        m.kutu((-1.5, a, -0.8), (-0.35, b, 1.55), "Tas", bol=0.4, girinti=0.02)
    m.kutu((-1.5, -0.65, -0.8), (-0.8, 0.65, 1.55), "Tas", bol=0.4, girinti=0.02)
    for j in range(12):
        a, b = -0.65 + 1.3 * j / 12, -0.65 + 1.3 * (j + 1) / 12
        z = 0.78 + math.sqrt(max(0, 0.65 ** 2 - min(abs(a), abs(b)) ** 2)) + 0.1
        m.kutu((-0.8, a, min(z, 1.5)), (-0.36, b, 1.55), "Tas")
    m.orgu((-0.75, -1.55, 0), (-0.75, 1.55, 0), 1.0, 1.72)
    # Sivri kemerli sığ niş, kaya suyunun aktığı taş oluk
    m.kemer((-0.36, 0, 0), 1.3, 0.78, 0.22, 0.2, "x", adet=11)
    m.kutu((-0.85, -0.09, 0.80), (0.02, 0.09, 0.90), "Tas", bol=0.1, girinti=0.008)
    # Yalak
    for a, b in (((-0.8, -0.65, -0.4), (-0.35, 0.65, 0.3)), ((-0.4, -0.95, -0.4), (0.75, -0.78, 0.5)), ((-0.4, 0.78, -0.4), (0.75, 0.95, 0.5)), ((0.6, -0.95, -0.4), (0.78, 0.95, 0.5)), ((-0.4, -0.95, -0.4), (0.75, 0.95, 0.14))):
        m.kutu(a, b, "Tas", bol=0.2, girinti=0.012)
    for _ in range(46):
        a = r.uniform(-2.0, 2.0)
        R = r.uniform(1.5, 3.4)
        x, y = -0.6 + math.cos(a) * R * 0.7, math.sin(a) * R
        if x > 0.5 and abs(y) < 0.7 or (abs(y) < 1.1 and x < 1.0):
            continue
        b = r.uniform(0.12, 0.42)
        m.tas((x, y, b * 0.2), (b, b * r.uniform(0.7, 1.1), b * 0.65))
    for s in (-1, 1):
        for i in range(5):
            b = r.uniform(0.45, 0.85)
            m.tas((-1.4 + r.uniform(-0.5, 0.4), s * (1.7 + 0.55 * i), b * 0.35), (b, b, b * r.uniform(0.7, 1.0)))
    m.bitir(lambda p, n: (1 - yumusak(0.4, 0.95, p.z)) * (1 if -0.5 < p.x < 0.72 and abs(p.y) < 0.9 else 0),
            lambda p, n: yumusak(-0.1, 0.35, noise.noise(p * 1.2)) * (0.3 + 0.7 * yumusak(0.2, 0.8, n.z)))


def dere_taslari():
    for i, (a, b, c) in enumerate(((1, 0.85, 0.55), (1, 0.7, 0.62), (0.9, 1, 0.45))):
        m = Model(f"SM_DereTasi{i + 1}", 40 + i)
        m.tas((0, 0, 0), (a / 2, b / 2, c / 2), koseli=0.22, ayrinti=2)
        m.bitir(lambda p, n: 1 - yumusak(-0.05, 0.1, p.z), lambda p, n: 0.6 * yumusak(0.4, 0.9, n.z) * yumusak(-0.1, 0.3, noise.noise(p * 3)), golge=False)


def su(m, yol, en, malzeme, opak=1.0, kopuk=0.0, dalga=0.0, bol=6):
    """Noktalardan geçen su şeridi; en, opak ve kopuk noktadan noktaya değişebilir. UV metre: U yana, V akış boyunca."""
    yol = [V(p) for p in yol]
    n = len(yol)
    dizi = [x if isinstance(x, (list, tuple)) else [x] * n for x in (en, opak, kopuk)]
    s, ks, uv, akis = OLCEK[malzeme], [], [], 0.0
    t = m.r.uniform(0, 40)
    for i, p in enumerate(yol):
        d = (yol[min(i + 1, n - 1)] - yol[max(i - 1, 0)]).normalized()
        yan = V((0, 0, 1)).cross(d)
        yan = V((0, 1, 0)) if yan.length < 0.05 else yan.normalized()
        dik = d.cross(yan)
        akis += (p - yol[i - 1]).length if i else 0
        for j in range(bol + 1):
            u = j / bol - 0.5
            q = p + yan * u * dizi[0][i] + dik * dalga * noise.noise(V((u * 5 + t, akis * 1.1, 0)))
            ks.append(q)
            uv.append((u * dizi[0][i] / s, akis / s))
            kenar = 1 - yumusak(0.30, 0.5, abs(u)) if malzeme == "Kopuk" else 1
            m.renk.append((dizi[1][i] * kenar, dizi[2][i], 0))
    fs = [(i * (bol + 1) + j, (i + 1) * (bol + 1) + j, (i + 1) * (bol + 1) + j + 1, i * (bol + 1) + j + 1) for i in range(n - 1) for j in range(bol)]
    m.ekle(ks, fs, malzeme, [[uv[j] for j in f] for f in fs])


def halka(m, merkez, ic, dis, malzeme, opak=(1, 1), kopuk=0.0, n=36, kat=5):
    """Ortadan dışa akan su halkası: havuz yüzeyi, düşen suyun köpüğü. Köpüğün içte ve dışta kenarı silinir."""
    s, ks, uv = OLCEK[malzeme], [], []
    lif = malzeme == "Kopuk"
    for i in range(kat + 1):
        R = ic + (dis - ic) * i / kat
        for j in range(n + 1):
            a = TAU * j / n
            ks.append(V(merkez) + V((math.cos(a), math.sin(a), 0)) * R)
            # Köpük lifleri suyun aktığı yöne (X) uzanır; ortadan ışın gibi dağılsalardı desen yapay dururdu
            kx, ky = ks[-1].x, ks[-1].y
            kiv = noise.noise(V((kx * 1.7, ky * 1.7, 3.0))) * 0.35 + noise.noise(V((kx * 4.3, ky * 4.3, 7.0))) * 0.12
            uv.append((ky / s + kiv, kx * 0.6 / s + kiv) if lif else (kx / s, ky / s))
            siddet = opak[0] + (opak[1] - opak[0]) * i / kat
            m.renk.append((0.0 if lif and ic > 0 and i == 0 else siddet, kopuk, 0))
    fs = [(i * (n + 1) + j, (i + 1) * (n + 1) + j, (i + 1) * (n + 1) + j + 1, i * (n + 1) + j + 1) for i in range(kat) for j in range(n)]
    m.ekle(ks, fs, malzeme, [[uv[j] for j in f] for f in fs])


def dusus(bas, hiz, yer, adim=14):
    """Yatay hızla kenardan ayrılan suyun yolu (serbest düşüş)."""
    sure = math.sqrt(2 * (bas[2] - yer) / 9.81)
    return [(bas[0] + hiz * sure * i / adim, bas[1], bas[2] - 4.905 * (sure * i / adim) ** 2) for i in range(adim + 1)]


def fiskaya_suyu():
    """Fiskaya'dan değirmene inen suyun tamamı; konumu SM_Fiskaya, SM_SuKemeri ve SM_Degirmen ile aynı."""
    m = Model("SM_FiskayaSuyu", 61)
    ust = KAYA_UST - 0.42
    su(m, [(-28.2, 0, ust - 0.02), (-25.5, 0, ust), (-21, 0.05, ust), (-17, 0, ust), (-13, -0.05, ust), (-10.7, 0, ust)], [1.6, 1.7, 2.3, 2.2, 2.1, 1.9], "Su")
    su(m, [(-14, 0, ust + 0.02), (-12, 0, ust + 0.03), (-10.7, 0, ust + 0.03)], [1.2, 1.7, 1.9], "Kopuk", [0, 0.35, 0.8], 0.3)
    for y, en, hiz, geri, op in ((0, 1.95, 3.1, 0, 0.95), (0.15, 1.6, 3.5, 0.1, 0.75), (-0.25, 1.1, 2.7, 0.2, 0.7), (0.55, 0.6, 3.9, 0, 0.5)):
        yol = dusus((-10.75 - geri, y, ust + 0.02), hiz, HAVUZ_SU - 0.1, 18)
        su(m, yol, [en * (1 + 0.30 * (i / 18) ** 2) for i in range(19)], "Kopuk", op, [0.25 + 0.75 * i / 18 for i in range(19)], 0.16, 10)
    halka(m, (HAVUZ.x, 0, HAVUZ_SU), 0.0, 3.75, "Su")
    halka(m, (-6.9, 0, HAVUZ_SU + 0.03), 0.15, 2.6, "Kopuk", (1.0, 0.0), 0.9, 48, 9)
    x = [KANAL_BAS - 0.3] + list(np.arange(1.0, KANAL_SON, 3.0)) + [KANAL_SON + 0.25]
    su(m, [(a, 0, kanal_kot(a)) for a in x], 0.66, "Su", bol=3)
    # Oluktan çarka inen hızlı su
    a, b = V((46.2, 0, 2.28)), V((51.75, -0.86, 1.12))
    yol = [a.lerp(b, i / 10) + V((0, 0, 0.14 - 0.05 * i / 10)) for i in range(11)]
    su(m, yol, 0.44, "Su", bol=4, dalga=0.02)
    su(m, [p + V((0, 0, 0.025)) for p in yol], 0.44, "Kopuk", [0.1 + 0.05 * i for i in range(11)], 0.5, 0.03, 4)
    d = (b - a).normalized()
    su(m, [yol[-1] + V((d.x * t * 4, d.y * t * 4, d.z * t * 4 + 0.03 - 4.9 * t * t)) for t in np.linspace(0, 0.34, 8)], [0.42 + 0.03 * i for i in range(8)], "Kopuk", [0.7] * 6 + [0.5, 0.0], 0.8, 0.08, 5)
    su(m, [(46.7, 0, 0.13), (50, 0, 0.12), (53, 0, 0.11), (55.3, 0, 0.10), (56.0, 0, 0.09), (56.9, 0, 0.05)], [3.1, 3.1, 3.1, 3.1, 2.6, 2.0], "Su", bol=6)
    halka(m, (53.0, -0.95, 0.15), 0.08, 1.35, "Kopuk", (0.85, 0.0), 0.75, 40, 9)
    m.bitir(golge=False)


def pinar_suyu():
    m = Model("SM_PinarSuyu", 67)
    su(m, [(-0.75, 0, 0.915), (-0.2, 0, 0.912), (0.0, 0, 0.91)], 0.1, "Su", bol=2)
    su(m, dusus((0.0, 0, 0.915), 0.75, 0.40, 9), [0.10 - 0.004 * i for i in range(10)], "Kopuk", 1.0, 0.9, 0.02, 4)
    su(m, [(-0.4, 0, 0.42), (0.1, 0, 0.42), (0.62, 0, 0.42)], 1.6, "Su", bol=3)
    halka(m, (0.24, 0, 0.43), 0.02, 0.3, "Kopuk", (0.8, 0.0), 0.8, 20, 5)
    # Yalağın önünden taşan ince su
    su(m, [(0.60, 0.2, 0.505), (0.74, 0.2, 0.51), (0.80, 0.2, 0.46), (0.81, 0.2, 0.25), (0.84, 0.2, 0.05), (1.1, 0.2, 0.03)], 0.34, "Kopuk", [0.2, 0.5, 0.6, 0.6, 0.6, 0.0], 0.3, 0.01, 4)
    m.bitir(golge=False)


HEPSI = {"fiskaya": fiskaya, "su_kemeri": su_kemeri, "degirmen": degirmen, "degirmen_carki": degirmen_carki, "iskele": iskele,
         "sandal": sandal, "kelek": kelek, "pinar": pinar, "dere_taslari": dere_taslari,
         "fiskaya_suyu": fiskaya_suyu, "pinar_suyu": pinar_suyu}
istenen = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
bpy.ops.wm.read_factory_settings(use_empty=True)
for ad in istenen or HEPSI:
    HEPSI[ad]()
