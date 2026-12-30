"""
Günlük hayat sahnelerinin eşyalarını Blender'da kurar: örs, çekiç, tandır, kilim tezgâhı, tavla, ibrik...
Hepsi bu dosyadaki ölçülerden üretilir, dışarıdan model alınmaz.

  blender -b -P Araclar/hayat_esyalari.py

Çıktı Kaynaklar/Modeller/hayat_esyalari.glb; Unreal'a Araclar/hayat_aktar.py alır.

Eksenler Araclar/hayat_canlandirma.py ile aynı (metre; x kişinin solu, y yukarı, z önü): sahnede duran eşya
kişinin ayaklarının ortasına göre, elde tutulan alet avucun ortasına göre kurulur (z sap boyunca başa, y vuruş yönü).
"""
import math
import os
import random

import bpy
import numpy as np
from mathutils import Matrix, Vector, noise

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Ad: (doğrusal renk, pürüz, metal, ışıma)
MALZEME = {
    "Ahsap": ((0.16, 0.085, 0.042), 0.72, 0, 0),
    "AcikAhsap": ((0.40, 0.25, 0.13), 0.68, 0, 0),
    "Bakir": ((0.80, 0.36, 0.20), 0.34, 1, 0),
    "Kalay": ((0.55, 0.53, 0.50), 0.38, 1, 0),
    "Demir": ((0.13, 0.125, 0.12), 0.48, 1, 0),
    "Kor": ((1.0, 0.20, 0.03), 0.6, 0, 6),
    "Kil": ((0.42, 0.24, 0.14), 0.92, 0, 0),
    "Is": ((0.035, 0.028, 0.024), 0.95, 0, 0),
    "Hamur": ((0.80, 0.70, 0.52), 0.65, 0, 0),
    "Ekmek": ((0.62, 0.38, 0.17), 0.85, 0, 0),
    "Un": ((0.85, 0.80, 0.70), 0.95, 0, 0),
    "Kilim": ((1, 1, 1), 0.95, 0, 0),
    "Yun": ((0.55, 0.05, 0.035), 0.95, 0, 0),
    "Cozgu": ((0.78, 0.72, 0.58), 0.9, 0, 0),
    "Hasir": ((0.50, 0.36, 0.17), 0.85, 0, 0),
    "Porselen": ((0.82, 0.80, 0.74), 0.22, 0, 0),
    "Kahve": ((0.035, 0.014, 0.006), 0.12, 0, 0),
    "Tas": ((0.075, 0.072, 0.07), 0.85, 0, 0),
    "Kemik": ((0.72, 0.63, 0.46), 0.5, 0, 0),
    "PulAcik": ((0.70, 0.52, 0.28), 0.35, 0, 0),
    "PulKoyu": ((0.06, 0.025, 0.012), 0.35, 0, 0),
    "Fener": ((1.0, 0.55, 0.20), 0.5, 0, 9),
    "Bez": ((0.72, 0.68, 0.58), 0.95, 0, 0),
}

malzemeler = {}


def malzeme(ad):
    m = malzemeler.get(ad)
    if m is None or m.name not in bpy.data.materials:
        m = bpy.data.materials.new(ad)
        renk, puruz, metal, isima = MALZEME[ad]
        m.use_nodes = True
        b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = (*renk, 1)
        b.inputs["Roughness"].default_value = puruz
        b.inputs["Metallic"].default_value = metal
        if isima:
            b.inputs["Emission Color"].default_value = (*renk, 1)
            b.inputs["Emission Strength"].default_value = isima
        # Köşe rengi: benek, is ve aşınma parçadan parçaya değişir
        k = m.node_tree.nodes.new("ShaderNodeVertexColor")
        k.layer_name = "Renk"
        c = m.node_tree.nodes.new("ShaderNodeMix")
        c.data_type, c.blend_type = "RGBA", "MULTIPLY"
        c.inputs[0].default_value = 1
        c.inputs[6].default_value = (*renk, 1)
        m.node_tree.links.new(k.outputs[0], c.inputs[7])
        m.node_tree.links.new(c.outputs[2], b.inputs["Base Color"])
        malzemeler[ad] = m
    return m


class Parca:
    """Köşe ve yüz biriktirir. Noktalar yukarıdaki eksenlerde."""

    def __init__(self):
        self.k, self.y, self.m, self.uv, self.yum = [], [], [], [], []

    def yuz(self, noktalar, mal, uv=None, yumusak=False):
        n = len(self.k)
        self.k += [Vector(p) for p in noktalar]
        self.y.append(tuple(range(n, n + len(noktalar))))
        self.m.append(mal)
        self.uv.append(uv or [(0, 0)] * len(noktalar))
        self.yum.append(yumusak)

    def izgara(self, f, nu, nv, mal, yumusak=True, uvo=(1, 1)):
        """f(u, v) yüzeyi; u ve v 0–1."""
        n = len(self.k)
        for i in range(nu + 1):
            for j in range(nv + 1):
                self.k.append(Vector(f(i / nu, j / nv)))
        for i in range(nu):
            for j in range(nv):
                a = n + i * (nv + 1) + j
                self.y.append((a, a + nv + 1, a + nv + 2, a + 1))
                self.m.append(mal)
                self.uv.append([(x / nu * uvo[0], z / nv * uvo[1]) for x, z in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))])
                self.yum.append(yumusak)

    def kutu(self, orta, boy, mal, don=None, pah=None):
        """Kenarları pahlı kutu."""
        o = Vector(orta)
        h = [b / 2 for b in boy]
        p = min(min(h) * 0.35, 0.006) if pah is None else pah
        D = don or Matrix.Identity(3)
        def n(x, y, z):
            return o + D @ Vector((x, y, z))
        eks = [(0, 1, 2), (1, 2, 0), (2, 0, 1)]
        for e, a, b in eks:
            for s in (-1, 1):
                ks = []
                for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                    q = [0, 0, 0]
                    q[e], q[a], q[b] = s * h[e], sa * (h[a] - p), sb * (h[b] - p)
                    ks.append(n(*q))
                uv = [((sa * h[a] + o[a]) * 2, (sb * h[b] + o[b]) * 2) for sa, sb in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                if s < 0:
                    ks, uv = ks[::-1], uv[::-1]
                self.yuz(ks, mal, uv)
        # Pahlar
        for e, a, b in eks:
            for sa in (-1, 1):
                for sb in (-1, 1):
                    ks = []
                    for se, ic in ((-1, 0), (1, 0), (1, 1), (-1, 1)):
                        q = [0, 0, 0]
                        q[e] = se * (h[e] - p)
                        q[a] = sa * (h[a] - (p if ic else 0))
                        q[b] = sb * (h[b] - (0 if ic else p))
                        ks.append(n(*q))
                    if sa * sb < 0:
                        ks = ks[::-1]
                    self.yuz(ks, mal, [(0, 0), (h[e] * 4, 0), (h[e] * 4, 0.02), (0, 0.02)])
        for sx in (-1, 1):
            for sy in (-1, 1):
                for sz in (-1, 1):
                    ks = [n(sx * h[0], sy * (h[1] - p), sz * (h[2] - p)), n(sx * (h[0] - p), sy * h[1], sz * (h[2] - p)), n(sx * (h[0] - p), sy * (h[1] - p), sz * h[2])]
                    self.yuz(ks if sx * sy * sz > 0 else ks[::-1], mal, [(0, 0)] * 3)

    def torna(self, profil, mal, orta=(0, 0, 0), n=36, oynat=0.0, kat=2):
        """Dik eksende döndürülmüş biçim. profil: (yarıçap, yükseklik[, malzeme]); keskin köşe için nokta iki kez yazılır."""
        o = Vector(orta)
        nokta = [profil[0]]
        for a, b in zip(profil, profil[1:]):
            for i in range(1, kat + 1):
                u = i / kat
                nokta.append((a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u, *( [b[2]] if len(b) > 2 else [])))
        for a, b in zip(nokta, nokta[1:]):
            if a[:2] == b[:2]:
                continue
            m = b[2] if len(b) > 2 else mal
            def f(u, w, a=a, b=b):
                r, y = a[0] + (b[0] - a[0]) * w, a[1] + (b[1] - a[1]) * w
                t = u * 2 * math.pi
                q = Vector((r * math.sin(t), y, r * math.cos(t)))
                if oynat:
                    q += q.normalized() * noise.noise(q * 14) * oynat
                return o + q
            self.izgara(f, n, 1, m, True, (3, 0.5))

    def boru(self, yol, r, mal, n=10, kapak=True):
        """Yol boyunca boru; r tek sayı ya da nokta başına yarıçap."""
        yol = [Vector(p) for p in yol]
        rs = r if isinstance(r, (list, tuple)) else [r] * len(yol)
        yon = [(yol[min(i + 1, len(yol) - 1)] - yol[max(i - 1, 0)]).normalized() for i in range(len(yol))]
        dik = yon[0].orthogonal().normalized()
        halkalar, uz = [], 0
        for i, p in enumerate(yol):
            dik = (dik - yon[i] * dik.dot(yon[i])).normalized()
            yan = yon[i].cross(dik)
            uz += (p - yol[i - 1]).length if i else 0
            halkalar.append((uz, [p + (dik * math.cos(a) + yan * math.sin(a)) * rs[i] for a in [2 * math.pi * k / n for k in range(n + 1)]]))
        ilk = len(self.k)
        for _, h in halkalar:
            self.k += h
        for i in range(len(yol) - 1):
            for k in range(n):
                a = ilk + i * (n + 1) + k
                self.y.append((a, a + 1, a + n + 2, a + n + 1))
                self.m.append(mal)
                u0, u1 = halkalar[i][0] * 2, halkalar[i + 1][0] * 2
                self.uv.append([(u0, k / n * 0.2), (u0, (k + 1) / n * 0.2), (u1, (k + 1) / n * 0.2), (u1, k / n * 0.2)])
                self.yum.append(True)
        if kapak:
            self.yuz(halkalar[0][1][:-1][::-1], mal)
            self.yuz(halkalar[-1][1][:-1], mal)

    def nesne(self, ad, benek=0.16, kopya_birles=True):
        me = bpy.data.meshes.new(ad)
        # Blender'da yukarı Z, ön -Y
        me.from_pydata([(p.x, -p.z, p.y) for p in self.k], [], self.y)
        adlar = sorted(set(self.m))
        for a in adlar:
            me.materials.append(malzeme(a))
        uv = me.uv_layers.new(name="UV")
        i = 0
        for f, (m, u, s) in enumerate(zip(self.m, self.uv, self.yum)):
            me.polygons[f].material_index = adlar.index(m)
            me.polygons[f].use_smooth = s
            for q in u:
                uv.data[i].uv = q
                i += 1
        o = bpy.data.objects.new(ad, me)
        bpy.context.scene.collection.objects.link(o)
        bpy.context.view_layer.objects.active = o
        for x in bpy.context.selected_objects:
            x.select_set(False)
        o.select_set(True)
        if kopya_birles:
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_all(action="SELECT")
            bpy.ops.mesh.remove_doubles(threshold=0.00012)
            bpy.ops.object.mode_set(mode="OBJECT")
        r = me.color_attributes.new("Renk", "BYTE_COLOR", "CORNER")
        me.color_attributes.active_color = r
        for d, l in zip(r.data, me.loops):
            p = me.vertices[l.vertex_index].co
            b = 1 + benek * (noise.noise(p * 9) + 0.6 * noise.noise(p * 38 + Vector((3, 1, 7))))
            b = max(0.0, min(1.0, b * 0.86))
            d.color_srgb = (b, b, b, 1)
        return o


def eks(yon, r=0.0):
    """Y'si verilen yöne bakan 3x3 dönüş."""
    y = Vector(yon).normalized()
    x = (Vector((0, 0, 1)) if abs(y.z) < 0.9 else Vector((1, 0, 0))).cross(y).normalized()
    m = Matrix((x, y, x.cross(y))).transposed()
    return m @ Matrix.Rotation(r, 3, "Y")


# --- Elde tutulanlar: başlangıç avuç, z sapın başına, y vuruş yönüne ---

def _cekic(sap, boy, yuz, kalin, ad):
    p = Parca()
    p.boru([(0, 0, -sap), (0, 0, -sap * 0.5), (0, 0, 0.0), (0, 0, boy * 0.6), (0, 0, boy + kalin * 0.7)], [0.0145, 0.0165, 0.0155, 0.0125, 0.0115], "AcikAhsap", 12)
    k = kalin
    p.kutu((0, 0.0, boy), (k * 1.15, yuz * 0.9, k * 1.15), "Demir", pah=0.004)
    p.boru([(0, yuz * 0.35, boy), (0, yuz * 0.62, boy), (0, yuz * 0.70, boy), (0, yuz * 0.96, boy), (0, yuz, boy)], [k * 0.55, k * 0.5, k * 0.62, k * 0.64, k * 0.56], "Demir", 16)
    # Arka uç yassılır
    p.kutu((0, -yuz * 0.72, boy), (k * 1.05, yuz * 0.62, k * 0.55), "Demir", pah=0.003)
    p.kutu((0, -yuz * 1.12, boy), (k * 1.0, yuz * 0.35, k * 0.28), "Demir", pah=0.002)
    return p.nesne(ad)


def cekic():
    return _cekic(0.10, 0.20, 0.045, 0.030, "cekic")


def cekic_buyuk():
    return _cekic(0.13, 0.27, 0.065, 0.048, "cekic_buyuk")


def kiskac():
    """Demirci kıskacı; ağzı z = 0,40'ta kor demiri tutar."""
    p = Parca()
    for s in (-1, 1):
        p.boru([(0, s * 0.020, -0.16), (0, s * 0.018, -0.05), (0, s * 0.017, 0.05), (0, s * 0.010, 0.20), (0, s * 0.004, 0.265), (0, -s * 0.004, 0.285),
                (0, -s * 0.022, 0.325), (0, -s * 0.020, 0.365), (0, -s * 0.0165, 0.385), (0, -s * 0.0165, 0.435)], [0.0075, 0.0075, 0.0075, 0.007, 0.009, 0.009, 0.007, 0.007, 0.006, 0.005], "Demir", 10)
    p.boru([(-0.013, 0, 0.275), (0.013, 0, 0.275)], 0.009, "Demir", 10)
    # Kor: tuttuğu uç koyu, dövülen uç parlak
    p.kutu((0, 0, 0.40), (0.030, 0.022, 0.09), "Demir", pah=0.003)
    p.kutu((0, 0, 0.545), (0.030, 0.024, 0.20), "Kor", pah=0.004)
    return p.nesne("kiskac")


def capa():
    """Sağ elden öne: sap 1,04 m, ucunda 17 cm'lik çapa."""
    p = Parca()
    p.boru([(0, 0, z) for z in (-0.16, 0, 0.3, 0.6, 0.9, 1.07)], [0.015, 0.0165, 0.017, 0.017, 0.0175, 0.019], "AcikAhsap", 12)
    p.boru([(0, 0, 1.005), (0, 0, 1.075)], 0.027, "Demir", 14)
    def yaprak(kalin):
        def f(u, w):
            en = 0.042 + 0.035 * w
            return ((u - 0.5) * 2 * en, 0.015 + 0.155 * w, 1.04 - 0.035 * w * w + kalin * (1 - 0.7 * w))
        return f
    p.izgara(yaprak(0.006), 6, 6, "Demir")
    p.izgara(lambda u, w: yaprak(-0.006)(1 - u, w), 6, 6, "Demir")
    for s in (0, 1):
        for i in range(6):
            a, b = i / 6, (i + 1) / 6
            q = [yaprak(0.006)(s, a), yaprak(0.006)(s, b), yaprak(-0.006)(s, b), yaprak(-0.006)(s, a)]
            p.yuz(q if s else q[::-1], "Demir")
    return p.nesne("capa")


def oklava():
    p = Parca()
    z = [-0.33, -0.325, -0.25, 0, 0.25, 0.325, 0.33]
    p.boru([(0, 0, a) for a in z], [0.008, 0.012, 0.0145, 0.016, 0.0145, 0.012, 0.008], "AcikAhsap", 14)
    return p.nesne("oklava")


def _yufka(r, mal, ad, kalin=0.006, dalga=0.010, benekli=False):
    """Avuçta duran hamur ya da ekmek: ortası avuca değer, kenarları sarkar. Avucun normali x."""
    p = Parca()
    rnd = random.Random(5)
    evre = rnd.random() * 6
    def f(yan):
        def g(u, w):
            t = u * 2 * math.pi
            R = r * w * (1 + 0.05 * math.sin(3 * t + evre) + 0.03 * math.sin(5 * t))
            sark = dalga * w * w * (1 + 0.7 * math.sin(2 * t + 1)) + 0.0025 * noise.noise(Vector((R * math.sin(t) * 30, R * math.cos(t) * 30, 1)))
            return (sark + yan * kalin / 2 * (1 - w ** 6), R * math.cos(t), R * math.sin(t))
        return g
    p.izgara(f(1), 32, 9, mal)
    p.izgara(lambda u, w: f(-1)(1 - u, w), 32, 9, mal)
    o = p.nesne(ad, 0.5 if benekli else 0.12)
    return o


def hamur():
    return _yufka(0.135, "Hamur", "hamur")


def ekmek():
    return _yufka(0.150, "Ekmek", "ekmek", 0.010, 0.018, True)


def kirkit():
    """Dokumacının demir tarağı: sapı çekiç gibi tutulur, dişlerinin ucu z = 0,165 ve y = 0,055'te."""
    p = Parca()
    p.boru([(0, 0, -0.085), (0, 0, -0.03), (0, 0, 0.03), (0, 0, 0.10), (0, 0, 0.150)], [0.013, 0.0165, 0.0150, 0.0115, 0.0105], "AcikAhsap", 12)
    p.kutu((0, 0.004, 0.165), (0.104, 0.030, 0.034), "Demir", pah=0.004)
    for i in range(12):
        p.kutu((-0.0473 + i * 0.0086, 0.036, 0.165), (0.0036, 0.038, 0.013), "Demir", pah=0.0009)
    return p.nesne("kirkit")


def ibrik():
    """Bakır mırra ibriği: başlangıç kulpun kavrandığı yer, emziğin ucu z = 0,255 ve 5,5 cm yukarıda (y aşağı bakar)."""
    p = Parca()
    M = Vector((0, 0, 0.105))
    def yer(r, y, t):
        return (r * math.sin(t), -(y), M.z + r * math.cos(t))
    prof = [(0.0, -0.085), (0.052, -0.085), (0.060, -0.078), (0.068, -0.050), (0.066, -0.020), (0.052, 0.018), (0.036, 0.045), (0.031, 0.062), (0.036, 0.080), (0.040, 0.084)]
    for a, b in zip(prof, prof[1:]):
        p.izgara(lambda u, w, a=a, b=b: yer(a[0] + (b[0] - a[0]) * w, a[1] + (b[1] - a[1]) * w, -u * 2 * math.pi), 32, 2, "Bakir")
    kap = [(0.041, 0.084), (0.038, 0.092), (0.022, 0.108), (0.008, 0.118), (0.007, 0.126), (0.011, 0.132), (0.0, 0.140)]
    for a, b in zip(kap, kap[1:]):
        p.izgara(lambda u, w, a=a, b=b: yer(a[0] + (b[0] - a[0]) * w, a[1] + (b[1] - a[1]) * w, -u * 2 * math.pi), 28, 1, "Bakir")
    # Uzun kuş gagası emzik
    p.boru([(0, 0.030, 0.155), (0, 0.022, 0.182), (0, -0.004, 0.203), (0, -0.034, 0.222), (0, -0.050, 0.240), (0, -0.055, 0.255)], [0.020, 0.016, 0.012, 0.009, 0.0075, 0.0065], "Bakir", 14)
    p.boru([(0, -0.066, 0.075), (0, -0.074, 0.045), (0, -0.062, 0.012), (0, -0.030, 0.0), (0, 0.012, 0.0), (0, 0.044, 0.012), (0, 0.050, 0.042)], [0.007, 0.0075, 0.0085, 0.0095, 0.0095, 0.008, 0.007], "Bakir", 12)
    return p.nesne("ibrik", 0.22)


def yumak():
    """Sol elin geçirdiği yün: küçük sarma ve ucu."""
    p = Parca()
    for i in range(7):
        a = i * 0.45
        p.boru([(0.013 * math.cos(t) * math.cos(a) , 0.013 * math.sin(t), 0.024 * math.cos(t) * math.sin(a + 0.6)) for t in [2 * math.pi * k / 14 for k in range(15)]], 0.0032, "Yun", 6, False)
    return p.nesne("yumak")


# --- Sahnede duranlar: başlangıç kişinin ayaklarının ortası ---

def _kursu(h, ad, x=0.0, z=-0.03):
    """Alçak kürsü: dört ayak, oturağı hasır örgü."""
    p = Parca()
    a = 0.155
    for sx in (-1, 1):
        for sz in (-1, 1):
            p.kutu((x + sx * a, h / 2 - 0.004, z + sz * a), (0.034, h - 0.008, 0.034), "Ahsap", pah=0.004)
    for s in (-1, 1):
        for y in (h * 0.38, h - 0.030):
            p.kutu((x, y, z + s * a), (2 * a, 0.022, 0.020), "Ahsap")
            p.kutu((x + s * a, y - 0.012, z), (0.020, 0.022, 2 * a), "Ahsap")
    # Örgü: kenardan ortaya dört üçgen
    N = 13
    for i in range(N):
        r0, r1 = a * (1 - i / N), a * (1 - (i + 0.86) / N)
        for q in range(4):
            c, s = [(1, 0), (0, 1), (-1, 0), (0, -1)][q]
            def d(u, w):
                return (x + u * c - w * s, 0, z + u * s + w * c)
            yk = h - 0.004 - 0.012 * (i / N)
            rm = (r0 + r1) / 2
            ks = [Vector(d(-r0, r0)), Vector(d(r0, r0)), Vector(d(rm, rm)), Vector(d(-rm, rm)), Vector(d(r1, r1)), Vector(d(-r1, r1))]
            for k, yy in zip(ks, (yk - 0.006, yk - 0.006, yk, yk, yk - 0.006, yk - 0.006)):
                k.y = yy
            p.yuz([ks[0], ks[1], ks[2], ks[3]], "Hasir")
            p.yuz([ks[3], ks[2], ks[4], ks[5]], "Hasir")
    return p.nesne(ad, 0.35)


def kursu30():
    return _kursu(0.30, "kursu30")


def kursu36():
    return _kursu(0.36, "kursu36")


def kursu20():
    return _kursu(0.20, "kursu20")


def kazik():
    """Bakırcının kütüğe çakılı kazığı, üstünde ters dönmüş tas (dövülen nokta y = 0,603, ağzı 0,475)."""
    p = Parca()
    o = (0, 0, 0.47)
    p.torna([(0.0, 0.0), (0.125, 0.0), (0.128, 0.02), (0.122, 0.20), (0.116, 0.215), (0.0, 0.217)], "Ahsap", o, 26, 0.006, 3)
    p.torna([(0.024, 0.215), (0.020, 0.40), (0.018, 0.52), (0.030, 0.545), (0.055, 0.570), (0.045, 0.586), (0.0, 0.592)], "Demir", o, 20)
    prof = [(0.0, 0.603), (0.035, 0.601), (0.075, 0.592), (0.110, 0.572), (0.136, 0.540), (0.150, 0.505), (0.1555, 0.480), (0.1615, 0.476), (0.1605, 0.472)]
    p.torna(prof[::-1], "Bakir", o, 48, 0.0022, 3)
    p.torna([(max(0, r - 0.004), y - 0.004) for r, y in prof], "Kalay", o, 48, 0, 2)
    return p.nesne("kazik", 0.30)


def ors():
    """Kütük üstünde örs, yüzü y = 0,842; yanında su teknesi."""
    p = Parca()
    o = Vector((0, 0, 0.50))
    p.torna([(0.0, 0.0), (0.235, 0.0), (0.240, 0.03), (0.215, 0.50), (0.205, 0.525), (0.0, 0.53)], "Ahsap", o, 28, 0.012, 4)
    for y in (0.10, 0.42):
        r = 0.238 - 0.045 * y
        p.torna([(r + 0.004, y - 0.018), (r + 0.010, y - 0.018), (r + 0.010, y + 0.018), (r + 0.004, y + 0.018)], "Demir", o, 28, 0.004)
    # Gövde: taban, bel, tabla
    kes = [(0.150, 0.095, 0.528), (0.150, 0.095, 0.560), (0.120, 0.075, 0.575), (0.075, 0.050, 0.625), (0.070, 0.046, 0.690), (0.110, 0.058, 0.735), (0.175, 0.066, 0.765), (0.180, 0.068, 0.838), (0.176, 0.064, 0.842)]
    for (a, b, y), (c, d, z) in zip(kes, kes[1:]):
        k0 = [o + Vector((sx * a, y, sz * b)) for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        k1 = [o + Vector((sx * c, z, sz * d)) for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for i in range(4):
            j = (i + 1) % 4
            p.yuz([k0[j], k0[i], k1[i], k1[j]], "Demir")
    a, b, y = kes[-1]
    p.yuz([o + Vector(q) for q in ((-a, y, b), (a, y, b), (a, y, -b), (-a, y, -b))], "Demir")
    # Boynuz
    bz = [(0.176, 0.800, 0.046), (0.235, 0.806, 0.040), (0.290, 0.816, 0.029), (0.335, 0.828, 0.016), (0.358, 0.835, 0.005)]
    p.boru([o + Vector((x, yy, 0)) for x, yy, r in bz], [r for _, _, r in bz], "Demir", 16)
    p.kutu(o + Vector((-0.215, 0.812, 0)), (0.085, 0.045, 0.090), "Demir", pah=0.005)
    return p.nesne("ors", 0.35)


def _tas_duvar(p, x0, x1, z, kalin, kat, tas, rnd, orta=(0, 0, 0), donuk=False):
    """Örme taş: sıralar yarım taş kayar, uçlardaki taşlar kesilir, araları harçla doludur."""
    def koy(a, b, y, mal, pah):
        c, boy = Vector(((a + b) / 2, y, z)), [b - a - 0.007, tas[1] - 0.007, kalin * rnd.uniform(0.965, 1.0)]
        if mal == "Is":
            boy = [b - a - 0.02, kat * tas[1] - 0.012, kalin - 0.022]
        if donuk:
            c, boy = Vector((c.z, c.y, c.x)), boy[::-1]
        p.kutu(Vector(orta) + c, boy, mal, pah=pah)
    for k in range(kat):
        a = x0
        b = x0 + tas[0] * (0.5 if k % 2 else 1.0) * rnd.uniform(0.9, 1.1)
        while a < x1 - 1e-6:
            if x1 - b < tas[0] * 0.3:
                b = x1
            koy(a, b, (k + 0.5) * tas[1], "Tas", 0.010)
            a, b = b, b + tas[0] * rnd.uniform(0.88, 1.12)
    koy(x0, x1, kat * tas[1] / 2, "Is", 0.001)


def ocak():
    """Demirci ocağı: taş tekne, içinde kor; örsün solunda durur."""
    p = Parca()
    o = Vector((1.15, 0, 0.45))
    rnd = random.Random(2)
    for s in (-1, 1):
        _tas_duvar(p, -0.48, 0.48, s * 0.36, 0.16, 5, (0.27, 0.15), rnd, o)
        _tas_duvar(p, -0.28, 0.28, s * 0.40, 0.16, 5, (0.27, 0.15), rnd, o, True)
    p.kutu(o + Vector((0, 0.35, 0)), (0.72, 0.62, 0.62), "Is")
    for i in range(70):
        a, r = rnd.uniform(0, 6.28), 0.27 * math.sqrt(rnd.random())
        b = rnd.uniform(0.035, 0.065)
        kor = r < 0.17 and rnd.random() < 0.75
        p.kutu(o + Vector((r * math.cos(a), 0.68 + 0.05 * (1 - r / 0.27) + rnd.uniform(0, 0.02), r * math.sin(a))), (b, b * 0.8, b * 1.1), "Kor" if kor else "Is",
               Matrix.Rotation(rnd.uniform(0, 3), 3, "Y") @ Matrix.Rotation(rnd.uniform(0, 3), 3, "X"), 0.008)
    return p.nesne("ocak", 0.4)


def tandir():
    """Yer tandırı: ağzı y = 0,50, ortası z = 0,80. İçinde kor, duvarında pişen ekmek; sağda hamur ve ekmek yığını."""
    p = Parca()
    o = Vector((0, 0, 0.80))
    p.torna([(0.40, 0.0), (0.405, 0.04), (0.395, 0.20), (0.365, 0.36), (0.315, 0.465), (0.290, 0.497), (0.265, 0.505), (0.243, 0.495, "Is"), (0.245, 0.45, "Is"), (0.285, 0.38, "Is"), (0.320, 0.26, "Is"), (0.325, 0.12, "Is"), (0.30, 0.03, "Is"), (0.0, 0.03, "Is")], "Kil", o, 44, 0.010, 3)
    rnd = random.Random(4)
    for i in range(80):
        a, r = rnd.uniform(0, 6.28), 0.26 * math.sqrt(rnd.random())
        b = rnd.uniform(0.03, 0.055)
        p.kutu(o + Vector((r * math.cos(a), 0.045 + rnd.uniform(0, 0.03), r * math.sin(a))), (b, b * 0.8, b * 1.1), "Kor" if rnd.random() < 0.65 else "Is",
               Matrix.Rotation(rnd.uniform(0, 3), 3, "Y") @ Matrix.Rotation(rnd.uniform(0, 3), 3, "X"), 0.006)
    # Duvara yapışık ekmekler
    for aci, y in ((35, 0.29), (100, 0.25), (165, 0.30)):
        t = math.radians(aci)
        def f(u, w, t=t, y=y):
            q = u * 2 * math.pi
            yy = y + 0.10 * w * math.cos(q)
            tt = t + 0.115 * w * math.sin(q) / 0.31
            r = 0.318 - 0.014 * (1 - w ** 4)
            return o + Vector((r * math.sin(tt), yy, r * math.cos(tt)))
        p.izgara(lambda u, w: f(1 - u, w), 20, 5, "Ekmek")
        p.izgara(f, 20, 5, "Ekmek")
    # Sağda alçak tahta: üstünde bez, hamur bezeleri ve pişmiş ekmek
    t = Vector((-0.49, 0, 0.36))
    p.kutu(t + Vector((0, 0.085, 0)), (0.42, 0.026, 0.62), "AcikAhsap", pah=0.004)
    for sz in (-1, 1):
        p.kutu(t + Vector((0, 0.036, sz * 0.24)), (0.38, 0.072, 0.03), "Ahsap")
    p.kutu(t + Vector((0, 0.1005, 0)), (0.37, 0.005, 0.57), "Bez", pah=0.001)
    for i in range(7):
        r = 0.150 + rnd.uniform(-0.01, 0.01)
        c = t + Vector((0.03 + rnd.uniform(-0.012, 0.012), 0.108 + i * 0.0125, -0.02 + rnd.uniform(-0.012, 0.012)))
        ev = rnd.uniform(0, 6)
        for yan in (1, -1):
            def g(u, w, c=c, r=r, ev=ev, yan=yan):
                q = (u if yan > 0 else 1 - u) * 2 * math.pi
                R = r * w * (1 + 0.04 * math.sin(3 * q + ev))
                return c + Vector((R * math.sin(q), 0.006 * yan * (1 - w ** 6) + 0.004 * math.sin(2 * q + ev) * w, R * math.cos(q)))
            p.izgara(g, 26, 5, "Ekmek")
    for i in range(5):
        c = t + Vector((-0.09 + 0.085 * (i % 3), 0.126, 0.20 + 0.075 * (i // 3) - 0.03 * (i % 2)))
        p.torna([(0.0, -0.022), (0.026, -0.022), (0.037, -0.004), (0.031, 0.014), (0.014, 0.024), (0.0, 0.025)], "Hamur", c, 30)
    return p.nesne("tandir", 0.28)


def sofra():
    """Yer sofrası: üstü y = 0,225, ortası z = 0,46. Üstünde un, açılan yufka ve bezeler."""
    p = Parca()
    o = Vector((0, 0, 0.46))
    p.torna([(0.0, 0.195), (0.333, 0.195), (0.340, 0.200), (0.340, 0.220), (0.334, 0.225), (0.0, 0.225)], "AcikAhsap", o, 48)
    for a in range(3):
        t = a * 2.094 + 0.5
        p.kutu(o + Vector((0.23 * math.sin(t), 0.098, 0.23 * math.cos(t))), (0.05, 0.196, 0.05), "Ahsap")
    rnd = random.Random(9)
    def un(u, w):
        t = u * 2 * math.pi
        r = 0.27 * w * (1 + 0.10 * math.sin(4 * t) + 0.07 * math.sin(7 * t + 1))
        return o + Vector((r * math.sin(t), 0.2262, r * math.cos(t)))
    p.izgara(un, 40, 4, "Un")
    def yufka(u, w):
        t = u * 2 * math.pi
        r = 0.175 * w * (1 + 0.03 * math.sin(3 * t))
        return o + Vector((r * math.sin(t), 0.2275 + 0.009 * (1 - w ** 8), r * math.cos(t)))
    p.izgara(yufka, 40, 7, "Hamur")
    for i in range(4):
        c = o + Vector((0.262 * math.sin(0.5 + i * 0.30), 0.250, 0.262 * math.cos(0.5 + i * 0.30)))
        p.torna([(0.0, -0.024), (0.026, -0.024), (0.036, -0.004), (0.030, 0.014), (0.014, 0.022), (0.0, 0.023)], "Hamur", c, 30)
    return p.nesne("sofra", 0.3)


def tezgah():
    """Dik kilim tezgâhı: çözgüler z = 0,475'te, dokumanın son sırası y = 0,655."""
    p = Parca()
    for s in (-1, 1):
        p.kutu((s * 0.76, 0.93, 0.50), (0.085, 1.86, 0.075), "Ahsap", pah=0.008)
        p.kutu((s * 0.76, 0.03, 0.50), (0.10, 0.06, 0.62), "Ahsap", pah=0.008)
        p.kutu((s * 0.76, 0.24, 0.66), (0.05, 0.05, 0.42), "Ahsap", Matrix.Rotation(math.radians(48), 3, "X"))
    p.boru([(-0.84, 0.24, 0.52), (0.84, 0.24, 0.52)], 0.045, "Ahsap", 18)
    p.boru([(-0.84, 1.72, 0.52), (0.84, 1.72, 0.52)], 0.045, "Ahsap", 18)
    # Gücü ağacı ve varangelen
    p.boru([(-0.70, 1.02, 0.440), (0.70, 1.02, 0.440)], 0.014, "AcikAhsap", 10)
    p.boru([(-0.70, 1.16, 0.497), (0.70, 1.16, 0.497)], 0.018, "AcikAhsap", 10)
    for s in (-1, 1):
        p.boru([(s * 0.73, 1.02, 0.44), (s * 0.755, 1.02, 0.49)], 0.012, "AcikAhsap", 8)
    n = 118
    for i in range(n):
        x = -0.575 + 1.15 * i / (n - 1)
        o = 0.006 * (1 if i % 2 else -1)
        p.boru([(x, 0.60, 0.475), (x, 0.80, 0.475 + o * 0.3), (x, 1.02, 0.475 - 0.012 + o), (x, 1.16, 0.478 + o * 2.2), (x, 1.715, 0.475)], 0.0016, "Cozgu", 4, False)
    # Dokunmuş bölüm, alt merdaneye sarılır; yüzü desenli
    def yuz(z):
        def f(u, w):
            x = -0.58 + 1.16 * u
            ust = 0.655 + 0.0022 * math.sin(u * 40) + 0.003 * math.sin(u * 9)
            return (x, 0.24 + (ust - 0.24) * w, z)
        return f
    p.izgara(lambda u, w: yuz(0.4705)(1 - u, w), 60, 14, "Kilim", True, (1, 0.36))
    p.izgara(yuz(0.4795), 60, 14, "Kilim", True, (1, 0.36))
    p.izgara(lambda u, w: (-0.58 + 1.16 * u, 0.24 + 0.050 * math.cos(-w * math.pi * 1.2), 0.52 - 0.050 * math.sin(math.pi * (1 - w * 1.4) * 0.5 + 0.0)), 8, 12, "Kilim", True, (1, 0.12))
    # Asılı yün çileleri
    rnd = random.Random(1)
    return p.nesne("tezgah", 0.25)


def yunler():
    """Tezgâhın yanında boyalı yün çileleriyle dolu sepet."""
    p = Parca()
    o = Vector((-0.62, 0, 0.12))
    p.torna([(0.0, 0.004), (0.135, 0.004), (0.150, 0.03), (0.172, 0.17), (0.180, 0.19), (0.172, 0.194), (0.160, 0.17), (0.138, 0.03), (0.0, 0.02)], "Hasir", o, 30, 0.004)
    for i in range(9):
        y = 0.02 + i * 0.019
        r = 0.150 + 0.0025 * i * 1.1
        p.boru([o + Vector(((r + 0.004 * math.sin(k * 6)) * math.sin(k * 2 * math.pi / 30), y, (r + 0.004 * math.sin(k * 6)) * math.cos(k * 2 * math.pi / 30))) for k in range(31)], 0.0075, "Hasir", 6, False)
    rnd = random.Random(3)
    for i, (mal) in enumerate(["Yun", "Cozgu", "Yun", "Is", "Cozgu", "Yun"]):
        a = i * 1.05
        c = o + Vector((0.085 * math.sin(a), 0.185 + 0.02 * (i % 2), 0.085 * math.cos(a)))
        for k in range(9):
            q = Matrix.Rotation(rnd.uniform(0, 3.1), 3, "Y") @ Matrix.Rotation(rnd.uniform(-0.9, 0.9), 3, "X")
            p.boru([c + q @ Vector((0.043 * math.cos(t), 0.043 * math.sin(t), rnd.uniform(-0.002, 0.002))) for t in [2 * math.pi * j / 14 for j in range(15)]], 0.0085, mal, 6, False)
    return p.nesne("yunler", 0.3)


def tavla():
    """Alçak masa ve açık tavla: oyun yüzü y = 0,565, ortası z = 0,64. Karşı oyuncu z = 1,28'de oturur."""
    p = Parca()
    o = Vector((0, 0, 0.64))
    p.kutu(o + Vector((0, 0.533, 0)), (0.50, 0.026, 0.58), "Ahsap", pah=0.005)
    for sx in (-1, 1):
        for sz in (-1, 1):
            p.kutu(o + Vector((sx * 0.215, 0.26, sz * 0.255)), (0.036, 0.52, 0.036), "Ahsap")
        p.kutu(o + Vector((sx * 0.215, 0.49, 0)), (0.022, 0.05, 0.48), "Ahsap")
    for sz in (-1, 1):
        p.kutu(o + Vector((0, 0.49, sz * 0.255)), (0.40, 0.05, 0.022), "Ahsap")
    # Tahta: oyuncular z yönünde karşılıklı; hanelerin üçgenleri z yönünde uzanır
    en, boy = 0.225, 0.265
    p.kutu(o + Vector((0, 0.5550, 0)), (2 * en, 0.018, 2 * boy), "AcikAhsap", pah=0.002)
    for s in (-1, 1):
        p.kutu(o + Vector((s * (en + 0.006), 0.566, 0)), (0.014, 0.040, 2 * boy + 0.026), "Ahsap", pah=0.002)
        p.kutu(o + Vector((0, 0.566, s * (boy + 0.006))), (2 * en, 0.040, 0.014), "Ahsap", pah=0.002)
    p.kutu(o + Vector((0, 0.566, 0)), (0.016, 0.040, 2 * boy), "Ahsap", pah=0.002)
    hane = (en - 0.010) / 6
    def xy(i):
        return (-1 if i < 6 else 1) * 0 + (-(en - 0.002) + hane * (i + 0.5) + (0.016 if i >= 6 else 0))
    for i in range(12):
        for s in (-1, 1):
            x = xy(i)
            m = "PulKoyu" if (i + (s > 0)) % 2 else "Kemik"
            q = [o + Vector((x - hane * 0.42, 0.5645, s * (boy - 0.002))), o + Vector((x + hane * 0.42, 0.5645, s * (boy - 0.002))), o + Vector((x, 0.5645, s * 0.065))]
            p.yuz(q if s > 0 else q[::-1], m)
    # Oyunun ortası: pullar hanelerde
    diz = [(0, 1, 2, "PulAcik"), (4, 1, 3, "PulKoyu"), (6, 1, 5, "PulAcik"), (7, 1, 2, "PulKoyu"), (11, 1, 4, "PulKoyu"),
           (0, -1, 2, "PulKoyu"), (3, -1, 3, "PulAcik"), (5, -1, 2, "PulKoyu"), (8, -1, 2, "PulAcik"), (11, -1, 3, "PulAcik"), (10, -1, 2, "PulKoyu")]
    r = hane * 0.46
    for i, s, n, m in diz:
        for k in range(n):
            c = o + Vector((xy(i), 0.5645, s * (boy - 0.004 - r - k * 2.04 * r)))
            p.torna([(0.0, 0.0), (r, 0.0), (r, 0.008), (r * 0.9, 0.0098), (r * 0.62, 0.0098), (r * 0.58, 0.0085), (0.0, 0.0085)], m, c, 20, 0, 1)
    for x, z, a in ((0.055, 0.018, 0.4), (0.088, -0.022, 1.1)):
        p.kutu(o + Vector((x, 0.5695, z)), (0.0105, 0.0105, 0.0105), "Kemik", Matrix.Rotation(a, 3, "Y"), 0.0015)
        for dx, dz in ((0.0026, 0.0026), (-0.0026, -0.0026)):
            q = Matrix.Rotation(a, 3, "Y") @ Vector((dx, 0, dz))
            p.torna([(0.0011, 0.0), (0.0, 0.0001)], "PulKoyu", o + Vector((x, 0.57485, z)) + q, 8, 0, 1)
    return p.nesne("tavla", 0.2)


def _fincan(p, c, dolu=True):
    p.torna([(0.0, 0.0), (0.013, 0.0), (0.014, 0.004), (0.020, 0.014), (0.0255, 0.034), (0.0275, 0.046), (0.0262, 0.0465), (0.024, 0.034), (0.018, 0.014), (0.0, 0.009)], "Porselen", c, 24, 0, 2)
    if dolu:
        p.torna([(0.0205, 0.020), (0.0, 0.0201)], "Kahve", c, 20, 0, 1)


def kahve_ocagi():
    """Kahveci ocağı: taş tezgâh, üstünde bakır tepsi ve üç mırra fincanı (z = 0,47), közde ikinci ibrik."""
    p = Parca()
    rnd = random.Random(8)
    _tas_duvar(p, -0.68, 0.72, 0.52, 0.50, 5, (0.29, 0.1686), rnd)
    p.kutu((0.02, 0.868, 0.52), (1.50, 0.05, 0.58), "AcikAhsap", pah=0.008)
    # Tepsi: üstü y = 0,905
    o = (0, 0, 0.47)
    p.torna([(0.0, 0.894), (0.235, 0.894), (0.255, 0.905), (0.266, 0.922), (0.270, 0.921), (0.258, 0.902), (0.238, 0.8985), (0.0, 0.8985)], "Bakir", o, 56, 0.0008, 2)
    for x in (-0.14, 0.0, 0.14):
        _fincan(p, (x, 0.899, 0.47))
    # Mangal ve közdeki ibrik
    m = Vector((-0.50, 0.893, 0.52))
    p.torna([(0.0, 0.0), (0.09, 0.0), (0.10, 0.02), (0.15, 0.07), (0.17, 0.09), (0.16, 0.092), (0.13, 0.062), (0.0, 0.055)], "Bakir", m, 32, 0.0012, 2)
    for i in range(34):
        a, r = rnd.uniform(0, 6.28), 0.125 * math.sqrt(rnd.random())
        b = rnd.uniform(0.02, 0.034)
        p.kutu(m + Vector((r * math.cos(a), 0.070 + rnd.uniform(0, 0.012), r * math.sin(a))), (b, b * 0.8, b * 1.1), "Kor" if rnd.random() < 0.6 else "Is", Matrix.Rotation(rnd.uniform(0, 3), 3, "Y"), 0.004)
    prof = [(0.0, 0.0), (0.060, 0.0), (0.070, 0.010), (0.082, 0.050), (0.078, 0.090), (0.056, 0.135), (0.040, 0.165), (0.036, 0.185), (0.044, 0.210), (0.042, 0.216), (0.020, 0.236), (0.006, 0.245), (0.010, 0.256), (0.0, 0.262)]
    p.torna(prof, "Bakir", m + Vector((0, 0.085, 0)), 34, 0.001, 2)
    p.boru([m + Vector((0.074, 0.13, 0)), m + Vector((0.10, 0.14, 0)), m + Vector((0.125, 0.19, 0)), m + Vector((0.15, 0.25, 0)), m + Vector((0.175, 0.26, 0))], [0.02, 0.017, 0.012, 0.009, 0.007], "Bakir", 12)
    p.boru([m + Vector((-0.04, 0.28, 0)), m + Vector((-0.09, 0.285, 0)), m + Vector((-0.125, 0.24, 0)), m + Vector((-0.12, 0.18, 0)), m + Vector((-0.08, 0.15, 0))], 0.008, "Bakir", 10)
    # Yedek fincanlar
    for i in range(6):
        _fincan(p, (0.42 + 0.07 * (i % 3), 0.893, 0.44 + 0.075 * (i // 3)), False)
    return p.nesne("kahve_ocagi", 0.3)


def kahve_akisi():
    """Emzikten fincana inen ince kahve; dökülürken görünür. Emziğin ucundan (0) aşağı."""
    p = Parca()
    p.boru([(0, 0, 0), (0, -0.03, 0), (0, -0.075, 0), (0, -0.125, 0)], [0.0034, 0.0026, 0.0022, 0.0026], "Kahve", 8)
    return p.nesne("kahve_akisi", 0)


def sehpa():
    """Tavlacıların yanında alçak sehpa: iki fincan ve su testisi."""
    p = Parca()
    p.torna([(0.0, 0.31), (0.165, 0.31), (0.170, 0.316), (0.170, 0.330), (0.165, 0.335), (0.0, 0.335)], "Ahsap", (0, 0, 0), 32)
    for a in range(3):
        t = a * 2.094
        p.boru([(0.09 * math.sin(t), 0.315, 0.09 * math.cos(t)), (0.145 * math.sin(t), 0.0, 0.145 * math.cos(t))], 0.014, "Ahsap", 10)
    _fincan(p, (0.075, 0.335, 0.05))
    _fincan(p, (-0.02, 0.335, 0.095))
    p.torna([(0.0, 0.0), (0.040, 0.0), (0.058, 0.025), (0.062, 0.055), (0.045, 0.095), (0.022, 0.120), (0.020, 0.140), (0.028, 0.156), (0.024, 0.156), (0.017, 0.14), (0.0, 0.13)], "Kil", (-0.055, 0.335, -0.045), 26, 0.001)
    return p.nesne("sehpa", 0.3)


def kilim():
    """Yere serili kilim, 2,2 x 1,5 m; kenarları hafif dalgalı, uçları saçaklı."""
    p = Parca()
    def f(u, w):
        x, z = (u - 0.5) * 2.2, (w - 0.5) * 1.5
        k = max(0, abs(u - 0.5) * 2 - 0.9) * 0.05 + max(0, abs(w - 0.5) * 2 - 0.92) * 0.05
        return (x, 0.010 + 0.0025 * noise.noise(Vector((x * 5, z * 5, 0))) + k * (0.5 + 0.5 * noise.noise(Vector((x * 4, z * 4, 3)))), z)
    p.izgara(lambda u, w: f(1 - u, w), 66, 45, "Kilim", True, (1, 1))
    for s in (-1, 1):
        for i in range(90):
            z = -0.745 + 1.49 * i / 89
            x = s * 1.1
            p.boru([(x - s * 0.01, 0.010, z), (x + s * 0.03, 0.006, z + 0.004 * math.sin(i * 2.3)), (x + s * 0.062, 0.003, z + 0.009 * math.sin(i * 1.7))], [0.0028, 0.0024, 0.0016], "Cozgu", 4, False)
    return p.nesne("kilim", 0.15)


def fener():
    """Yerde duran bakır gövdeli fener."""
    p = Parca()
    p.torna([(0.0, 0.0), (0.070, 0.0), (0.075, 0.012), (0.066, 0.026), (0.058, 0.032), (0.0, 0.032)], "Bakir", n=8)
    p.torna([(0.040, 0.034), (0.046, 0.08), (0.042, 0.15), (0.036, 0.172)], "Fener", n=16)
    for i in range(6):
        a = i * math.pi / 3
        p.boru([(0.060 * math.sin(a), 0.028, 0.060 * math.cos(a)), (0.058 * math.sin(a), 0.180, 0.058 * math.cos(a))], 0.0035, "Bakir", 6)
    p.torna([(0.070, 0.176), (0.072, 0.184), (0.050, 0.212), (0.022, 0.232), (0.012, 0.238), (0.012, 0.250), (0.0, 0.252)], "Bakir", n=8)
    p.boru([(0.045 * math.cos(t), 0.235 + 0.062 * math.sin(t), 0) for t in [math.pi * i / 12 for i in range(13)]], 0.003, "Bakir", 6)
    return p.nesne("fener", 0.2)


def asik_yuzu(c, D, boy=1.0):
    """Aşık kemiği: beli ince, iki ucu çift başlı."""
    def f(u, w):
        t, q = u * 2 * math.pi, (w - 0.5) * math.pi
        k = abs(math.sin(q))
        en = 0.0105 * (0.80 + 0.42 * k) * math.cos(q) ** 0.45 if abs(w - 0.5) < 0.499 else 0
        yk = 0.0085 * (0.82 + 0.35 * k) * (abs(math.cos(q)) ** 0.45)
        return c + D @ Vector((0.0155 * math.sin(q), yk * math.sin(t) * (1 - 0.22 * math.cos(t) ** 2 * (1 - k)), en * math.cos(t))) * boy
    return f


def asiklar():
    """Yere atılmış aşık kemikleri: koyunun topuk kemiği, dört yüzü oyuk."""
    p = Parca()
    rnd = random.Random(12)
    for i in range(7):
        a, r = rnd.uniform(0, 6.28), rnd.uniform(0.02, 0.15)
        c = Vector((r * math.cos(a), 0.0085, 0.62 + r * math.sin(a)))
        D = Matrix.Rotation(rnd.uniform(0, 6.28), 3, "Y") @ Matrix.Rotation(rnd.choice([0, math.pi / 2, math.pi]), 3, "X")
        p.izgara(asik_yuzu(c, D), 14, 10, "Kemik")
    return p.nesne("asiklar", 0.3)


def asik_el():
    """Atılacak aşık, avuçta."""
    p = Parca()
    p.izgara(asik_yuzu(Vector((-0.006, 0.010, 0)), Matrix.Rotation(0.5, 3, "Z"), 1.25), 18, 14, "Kemik")
    return p.nesne("asik_el", 0.3)


def sergi():
    """Bakırcının sergisi: iki raflı tezgâhta ibrik, sini, kazan, tas ve sahanlar."""
    p = Parca()
    p.kutu((0, 0.42, 0), (1.9, 0.035, 0.46), "Ahsap", pah=0.005)
    p.kutu((0, 0.86, -0.12), (1.9, 0.030, 0.28), "Ahsap", pah=0.005)
    for s in (-1, 1):
        p.kutu((s * 0.90, 0.43, -0.20), (0.05, 0.86, 0.05), "Ahsap")
        p.kutu((s * 0.90, 0.21, 0.19), (0.05, 0.42, 0.05), "Ahsap")
    def kap(prof, x, y, z, n=34, o=0.0014):
        p.torna(prof, "Bakir", (x, y, z), n, o, 2)
    gugum = [(0.0, 0.0), (0.075, 0.0), (0.088, 0.02), (0.108, 0.10), (0.100, 0.17), (0.060, 0.24), (0.042, 0.28), (0.044, 0.33), (0.056, 0.36), (0.050, 0.36), (0.038, 0.33), (0.0, 0.30)]
    tas = [(0.0, 0.0), (0.050, 0.0), (0.085, 0.022), (0.110, 0.060), (0.120, 0.090), (0.115, 0.090), (0.105, 0.060), (0.080, 0.028), (0.0, 0.010)]
    kazan = [(0.0, 0.0), (0.110, 0.0), (0.150, 0.03), (0.168, 0.11), (0.160, 0.19), (0.182, 0.205), (0.178, 0.209), (0.155, 0.196), (0.160, 0.11), (0.142, 0.036), (0.0, 0.012)]
    kap(kazan, -0.62, 0.438, 0.02)
    kap(gugum, -0.27, 0.438, 0.0)
    kap(tas, 0.0, 0.438, 0.06)
    kap(tas, 0.0, 0.470, 0.06)
    kap(tas, 0.0, 0.502, 0.06)
    kap(gugum, 0.28, 0.438, -0.02)
    kap(kazan, 0.64, 0.438, 0.02)
    for x in (-0.27, 0.28):
        p.boru([(x + 0.045, 0.438 + 0.33, 0), (x + 0.10, 0.438 + 0.34, 0), (x + 0.145, 0.438 + 0.26, 0), (x + 0.105, 0.438 + 0.13, 0)], 0.0075, "Bakir", 10)
    # Üst rafta ayakta duran siniler ve küçük taslar
    for x, r in ((-0.55, 0.20), (0.50, 0.22)):
        o = Vector((x, 0.875 + r * 0.985, -0.16))
        D = Matrix.Rotation(math.radians(78), 3, "X")
        prof = [(0.0, 0.0), (r * 0.30, 0.0), (r * 0.31, 0.003), (r * 0.60, 0.003), (r * 0.61, 0.0), (r * 0.88, 0.0), (r * 0.97, 0.012), (r, 0.014), (r * 0.99, 0.017), (r * 0.86, 0.005), (0.0, 0.005)]
        once = len(p.k)
        p.torna(prof, "Bakir", (0, 0, 0), 48, 0.0008, 2)
        for i in range(once, len(p.k)):
            p.k[i] = o + D @ p.k[i]
    for x in (-0.16, 0.02, 0.18):
        kap([(r * 0.7, y * 0.8) for r, y in tas], x, 0.875, -0.12)
    return p.nesne("sergi", 0.35)


def kilim_dokusu(yol):
    """Kilim yüzü: iplik iplik dokunmuş, basamak kenarlı göbekler. Desen bu oyun için çizildi, belirli bir yörenin kilimi değildir."""
    en, boy = 1024, 704
    kirmizi, lacivert, krem, siyah, sari = [np.array(c) for c in ((0.42, 0.055, 0.045), (0.035, 0.05, 0.13), (0.62, 0.53, 0.37), (0.03, 0.022, 0.02), (0.55, 0.30, 0.06))]
    # Desen dokuma karesiyle kurulur: kenarlar gerçek kilimdeki gibi basamak basamak
    x, y = np.meshgrid((np.arange(en) // 6).astype(float), (np.arange(boy) // 5).astype(float))
    X, Y = en // 6, boy // 5
    r = np.empty((boy, en, 3))
    r[:] = kirmizi
    def boya(maske, renk):
        r[maske] = renk
    for i in range(3):
        c = 15 + (X - 30) * (i + 0.5) / 3
        d = np.abs(x - c) / 21 + np.abs(y - Y / 2) / 46
        boya(d < 1.0, krem)
        boya(d < 0.90, lacivert)
        boya(d < 0.66, kirmizi)
        boya(d < 0.60, sari)
        boya(d < 0.50, siyah)
        boya(d < 0.42, krem)
        boya(d < 0.24, kirmizi)
        # Göbeğin iki yanından çıkan kancalar
        for s in (-1, 1):
            for k in (-1, 1):
                ux, uy = (x - c) * s, (y - Y / 2) * k
                boya((np.abs(uy - 30) < 2) & (ux > 9) & (ux < 18), krem)
                boya((np.abs(ux - 17) < 1.2) & (uy > 22) & (uy < 31), krem)
    ic = np.minimum(np.minimum(x, X - 1 - x), np.minimum(y, Y - 1 - y))
    boya(ic < 15, siyah)
    dis = ic < 13
    dilim = (np.floor(np.where((y < 13) | (y > Y - 14), x, y) / 8)).astype(int)
    ucgen = np.abs((np.where((y < 13) | (y > Y - 14), x, y) % 8) - 4) * 2.2 < (ic - 2)
    boya(dis, krem)
    boya(dis & ucgen, lacivert)
    boya(dis & ucgen & (dilim % 2 == 0), kirmizi)
    boya(ic < 2, siyah)
    # Atkı iplikleri ve yün tonunun değişmesi
    rnd = np.random.default_rng(5)
    yy, xx = np.mgrid[0:boy, 0:en]
    iplik = 0.86 + 0.14 * np.sin(yy * math.pi / 2.5) ** 2 * (0.7 + 0.3 * np.sin(xx * math.pi / 3 + (yy // 5) * math.pi) ** 2)
    abras = np.repeat(rnd.normal(1.0, 0.055, boy // 5 + 1), 5)[:boy, None]
    r = np.clip(r * (iplik * abras * rnd.normal(1.0, 0.05, (boy, en)))[..., None], 0, 1)
    g = bpy.data.images.new("hayat_kilim", en, boy)
    srgb = np.where(r <= 0.0031308, r * 12.92, 1.055 * r ** (1 / 2.4) - 0.055)
    g.pixels = np.concatenate([srgb[::-1], np.ones((boy, en, 1))], 2).astype(np.float32).ravel()
    g.filepath_raw, g.file_format = yol, "PNG"
    g.save()


HEPSI = [cekic, cekic_buyuk, kiskac, capa, oklava, hamur, ekmek, kirkit, ibrik, yumak, kursu30, kursu36, kursu20, kazik, ors, ocak, tandir, sofra,
         tezgah, yunler, tavla, kahve_ocagi, kahve_akisi, sehpa, kilim, fener, asiklar, asik_el, sergi]


def yap(ad):
    return next(f for f in HEPSI if f.__name__ == ad)()


if __name__ == "__main__":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for f in HEPSI:
        o = f()
        o.data.calc_loop_triangles()
        print("Newroz:", o.name, len(o.data.loop_triangles), "ucgen")
    kilim_dokusu(os.path.join(KOK, "Kaynaklar", "Modeller", "hayat_kilim.png"))
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.export_scene.gltf(filepath=os.path.join(KOK, "Kaynaklar", "Modeller", "hayat_esyalari.glb"), export_format="GLB", use_selection=True,
                              export_vertex_color="ACTIVE", export_yup=True, export_animations=False)
