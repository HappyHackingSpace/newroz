"""Kara Amid · Diyarbakır surları modelleme kiti (Blender 5.x, bpy).

Blender MCP içinden çalıştırılır:
    import sys, importlib; sys.path.insert(0, '<bu klasör>'); import sur_kit; importlib.reload(sur_kit)
    sur_kit.build_all(); sur_kit.bake_ao(); sur_kit.export('<çıktı.glb>')

Bütün taşlar tek tek, pahlı ve hafif yamuk kutulardır. Renk köşe rengine (COLOR_0)
yazılır, ortam gölgesi (AO) Cycles ile köşe rengine pişirilir. Blender Z yukarı;
glTF çıktısında Y yukarı olur. Duvar yüzü +X'e bakar, duvar gövdesi -X yönündedir.
"""
import bpy, bmesh, math, random
from mathutils import Vector, Matrix

BASALT = [(0.045, 0.046, 0.052), (0.060, 0.060, 0.066), (0.038, 0.038, 0.043), (0.075, 0.074, 0.078),
          (0.054, 0.052, 0.054), (0.066, 0.064, 0.064), (0.030, 0.031, 0.036)]
LIME = (0.50, 0.44, 0.34)
MORTAR = (0.15, 0.145, 0.135)
DARK = (0.012, 0.011, 0.012)


def jit(c, a=0.2):
    f = 1 + random.uniform(-a, a)
    return tuple(min(1, x * f) for x in c)


def stone_material():
    m = bpy.data.materials.get("Stone")
    if m:
        return m
    m = bpy.data.materials.new("Stone")
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bs = nt.nodes.new("ShaderNodeBsdfPrincipled")
    ca = nt.nodes.new("ShaderNodeVertexColor")
    ca.layer_name = "Col"
    bs.inputs["Roughness"].default_value = 0.9
    nt.links.new(ca.outputs["Color"], bs.inputs["Base Color"])
    nt.links.new(bs.outputs["BSDF"], out.inputs["Surface"])
    return m


class B:
    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.col = self.bm.loops.layers.float_color.new("base")  # doğrusal (linear) renk

    def box(self, center, size, rot=None, color=None, rough=0.0):
        sx, sy, sz = size
        m = Matrix.Translation(Vector(center))
        if rot is not None:
            m = m @ rot
        m = m @ Matrix.Diagonal((sx, sy, sz, 1.0))
        r = bmesh.ops.create_cube(self.bm, size=1.0, matrix=m)
        if rough:
            for v in r['verts']:
                v.co += Vector((random.uniform(-rough, rough), random.uniform(-rough, rough), random.uniform(-rough, rough)))
        c = color if color is not None else jit(random.choice(BASALT))
        for f in {f for v in r['verts'] for f in v.link_faces}:
            for l in f.loops:
                l[self.col] = (*c, 1.0)
        return r

    def stone(self, center, size, rot=None, lime_p=0.012, color=None, rough=0.03):
        if color is None:
            color = jit(LIME, 0.1) if random.random() < lime_p else None
        tilt = Matrix.Rotation(random.uniform(-0.02, 0.02), 4, 'X') @ Matrix.Rotation(random.uniform(-0.02, 0.02), 4, 'Z')
        rot = (rot @ tilt) if rot is not None else tilt
        return self.box(center, size, rot, color, rough)

    def cylinder(self, r, h, z0, seg, color):
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, segments=seg, radius1=r, radius2=r, depth=h,
                                    matrix=Matrix.Translation((0, 0, z0 + h / 2)))
        for f in {f for v in res['verts'] for f in v.link_faces}:
            for l in f.loops:
                l[self.col] = (*color, 1.0)

    def finish(self, bevel=0.05, extra=None):
        me = bpy.data.meshes.new(self.name + "_raw")
        self.bm.to_mesh(me)
        self.bm.free()
        old = bpy.data.objects.get(self.name)
        if old:
            bpy.data.objects.remove(old, do_unlink=True)
        ob = bpy.data.objects.new(self.name, me)
        bpy.context.scene.collection.objects.link(ob)
        if extra:
            extra(ob)
        if bevel:
            md = ob.modifiers.new("bev", 'BEVEL')
            md.width = bevel
            md.segments = 2
            md.limit_method = 'ANGLE'
        if ob.modifiers:
            dg = bpy.context.evaluated_depsgraph_get()
            new = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
            ob.modifiers.clear()
            ob.data = new
            bpy.data.meshes.remove(me)
        me = ob.data
        for p in me.polygons:
            p.use_smooth = True
        me.set_sharp_from_angle(angle=math.radians(45))
        me.materials.clear()
        me.materials.append(stone_material())
        src = me.color_attributes["base"]
        dst = me.color_attributes.get("Col") or me.color_attributes.new("Col", src.data_type, src.domain)
        for i, d in enumerate(src.data):
            dst.data[i].color = d.color
        return ob


def fill_rows(H, place, z0=0.0, hmin=0.45, hmax=0.8):
    z, row = z0, 0
    while z < H - 0.05:
        h = min(random.uniform(hmin, hmax), H - z)
        if H - z - h < 0.3:
            h = H - z
        place(z, h, row)
        z += h
        row += 1


def merlon(b, x, y, rot=None):
    b.stone((x, y, 0), (0.8, 1.0, 0.62))


# ---------------------------------------------------------------- duvar
def wall_module(name, seed, L=10.0, H=11.0, T=3.2):
    random.seed(seed)
    b = B(name)
    b.box((-T / 2 - 0.15, 0, H / 2), (T - 0.3, L, H), color=MORTAR)

    def place(z, h, row):
        y = -L / 2
        while y < L / 2 - 0.05:
            w = random.uniform(0.8, 1.8)
            if L / 2 - y - w < 0.5:
                w = L / 2 - y
            d = 0.5 + random.uniform(-0.04, 0.04)
            b.stone((-d / 2 + random.uniform(-0.01, 0.045), y + w / 2, z + h / 2), (d, w - 0.06, h - 0.06))
            y += w
    fill_rows(H, place)
    b.box((-T / 2, 0, H + 0.1), (T, L, 0.2), color=BASALT[2])
    y = -L / 2 + 0.5
    while y < L / 2 - 0.4:
        b.stone((-0.4, y, H + 0.2 + 0.32), (0.8, 1.0, 0.62))
        b.stone((-0.4, y, H + 0.2 + 0.95), (0.8, 1.0, 0.6))
        y += 1.95
    return b.finish()


# ---------------------------------------------------------------- burç
def tower(name, seed, R=4.4, H=14.0, band=True, slits=True):
    """Yuvarlak burç; merkez (0,0), taban yarıçapı R. Hafif şev (batter) var."""
    random.seed(seed)
    b = B(name)
    rad = lambda z: R * (1.05 - 0.05 * z / H)
    top_wall = H - 1.4
    b.cylinder(R - 0.45, H - 0.55, 0, 40, MORTAR)
    slit_angles = [-1.0, -0.35, 0.35, 1.0, math.pi - 0.5, math.pi + 0.5]
    slit_rows = [(4.0, 5.4), (8.4, 9.8)] if slits else []
    band_z = (7.2, 8.0) if band else None

    def place(z, h, row):
        r = rad(z + h / 2)
        lime_row = band_z and z >= band_z[0] - 0.01 and z < band_z[1]
        n = max(12, round(2 * math.pi * r / (0.75 if lime_row else 1.05)))
        off = random.uniform(0, 1)
        da = 2 * math.pi / n
        col = jit(LIME, 0.08) if lime_row else None

        def put(a0, a1):
            a = (a0 + a1) / 2
            w = (a1 - a0) * r
            if w < 0.12:
                return
            d = 0.5 + random.uniform(-0.03, 0.03)
            rr = r - d / 2 + random.uniform(-0.01, 0.04)
            b.stone((math.cos(a) * rr, math.sin(a) * rr, z + h / 2), (d, w - 0.06, h - 0.06),
                    rot=Matrix.Rotation(a, 4, 'Z'), color=col, lime_p=0.01)

        in_rows = any(z0 - 0.05 < z + h / 2 < z1 + 0.05 for (z0, z1) in slit_rows)
        for i in range(n):
            a0 = (i + off) * da
            a1 = a0 + da
            hit = None
            if in_rows:
                for sa in slit_angles:
                    s = a0 + ((sa - a0) % (2 * math.pi))
                    if s < a1:
                        hit = s
                        break
            if hit is None:
                put(a0, a1)
            else:  # mazgalın iki yanına taş, ortada 22 cm yarık
                g = 0.17 / r
                put(a0, hit - g)
                put(hit + g, a1)

    # bant sırası tam istenen yükseklikte olsun diye iki parçada doldur
    if band:
        fill_rows(band_z[0], place)
        place(band_z[0], band_z[1] - band_z[0], 0)
        fill_rows(top_wall - band_z[1], lambda z, h, r: place(z + band_z[1], h, r))
    else:
        fill_rows(top_wall, place)
    # mazgal delikleri (karanlık iç)
    for (z0, z1) in slit_rows:
        for sa in slit_angles:
            r = rad((z0 + z1) / 2) - 0.42
            b.box((math.cos(sa) * r, math.sin(sa) * r, (z0 + z1) / 2), (0.3, 0.22, z1 - z0),
                  rot=Matrix.Rotation(sa, 4, 'Z'), color=DARK)
    # konsol (taşma) sırası
    r = rad(top_wall)
    n = round(2 * math.pi * r / 0.7)
    for i in range(n):
        a = i / n * 2 * math.pi
        b.stone((math.cos(a) * (r + 0.05), math.sin(a) * (r + 0.05), top_wall + 0.22), (0.75, 2 * math.pi * r / n - 0.05, 0.4),
                rot=Matrix.Rotation(a, 4, 'Z'), lime_p=0)
    # parapet ve dişler
    r2 = r + 0.18
    n = round(2 * math.pi * r2 / 1.0)
    for i in range(n):
        a = i / n * 2 * math.pi
        rot = Matrix.Rotation(a, 4, 'Z')
        b.stone((math.cos(a) * (r2 - 0.3), math.sin(a) * (r2 - 0.3), top_wall + 0.42 + 0.5), (0.6, 2 * math.pi * r2 / n - 0.05, 0.95),
                rot=rot, lime_p=0)
        if i % 2 == 0:
            b.stone((math.cos(a) * (r2 - 0.3), math.sin(a) * (r2 - 0.3), top_wall + 1.4 + 0.45), (0.6, 2 * math.pi * r2 / n - 0.05, 0.85),
                    rot=rot, lime_p=0)
    b.cylinder(r2 - 0.55, 0.25, top_wall + 0.42, 40, BASALT[2])
    return b.finish()


# ---------------------------------------------------------------- kapı
def gate(name, seed, L=17.0, H=12.6, T=3.2, GW=2.3, GH=5.2):
    """Kemerli kapı bölümü. Açıklık y=0 merkezli, genişlik 2*GW, kemer üzengisi GH."""
    random.seed(seed)
    b = B(name)
    RING = 0.75  # kemer taşı derinliği (radyal)
    RO = GW + RING

    def half_width(z0, z1):
        # bu sıra yüksekliğinde açıklık + kemer halkasının yarı genişliği
        if z0 < GH:
            return RO
        dz = z0 - GH
        return math.sqrt(RO * RO - dz * dz) if dz < RO else 0.0

    def place(z, h, row):
        hw = half_width(z, z + h)
        y = -L / 2
        while y < L / 2 - 0.05:
            w = random.uniform(0.8, 1.6)
            if L / 2 - y - w < 0.5:
                w = L / 2 - y
            a, c = y, y + w
            y += w
            parts = [(a, c)]
            if hw > 0:
                parts = [(a, min(c, -hw)), (max(a, hw), c)]
            for (p0, p1) in parts:
                if p1 - p0 < 0.15:
                    continue
                d = 0.5 + random.uniform(-0.04, 0.04)
                b.stone((-d / 2 + random.uniform(-0.01, 0.045), (p0 + p1) / 2, z + h / 2), (d, p1 - p0 - 0.06, h - 0.06))
    fill_rows(H, place)

    # çekirdek: açıklığın iki yanı ve üstü (iç içe geçmeyen kutular)
    side = L / 2 - GW
    for s in (-1, 1):
        b.box((-T / 2 - 0.15, s * (GW + side / 2 + 0.12), H / 2), (T - 0.3, side - 0.24, H), color=MORTAR)
    top0 = GH + GW + 0.05
    b.box((-T / 2 - 0.15, 0, (top0 + H) / 2), (T - 0.3, 2 * GW + 0.25, H - top0), color=MORTAR)
    # tünel yan duvarları (taş sıraları)
    z = 0.0
    while z < GH - 0.05:
        h = min(random.uniform(0.45, 0.65), GH - z)
        for s in (-1, 1):
            x = -0.62
            while x > -T + 0.05:
                w = min(random.uniform(0.7, 1.3), x + T)
                b.stone((x - w / 2, s * (GW + 0.2), z + h / 2), (w - 0.05, 0.4, h - 0.05), rough=0.02)
                x -= w
        z += h
    # tonoz taşları
    n = 13
    for i in range(n):
        a = math.pi * (i + 0.5) / n
        rr = GW + 0.2
        rot = Matrix.Rotation(-(math.pi / 2 - a), 4, 'X')
        x = -0.62
        while x > -T + 0.05:
            w = min(random.uniform(0.7, 1.3), x + T)
            b.stone((x - w / 2, math.cos(a) * rr, GH + math.sin(a) * rr), (w - 0.05, rr * math.pi / n - 0.05, 0.4), rot=rot, rough=0.015)
            x -= w
    # sövel taşları (siyah-beyaz dizili)
    j, z = 0, 0.0
    while z < GH - 0.05:
        h = min(0.62, GH - z)
        for s in (-1, 1):
            col = jit(LIME, 0.06) if j % 2 else jit(BASALT[1], 0.1)
            b.stone((-0.31, s * (GW + RING / 2), z + h / 2), (0.62, RING - 0.06, h - 0.06), color=col, rough=0.015)
        z += h
        j += 1
    # kemer taşları (ablak)
    n = 15
    for i in range(n):
        a = math.pi * (i + 0.5) / n
        rr = GW + RING / 2
        col = jit(LIME, 0.06) if i % 2 else jit(BASALT[1], 0.1)
        rot = Matrix.Rotation(-(math.pi / 2 - a), 4, 'X')
        b.stone((-0.31, math.cos(a) * rr, GH + math.sin(a) * rr), (0.62, rr * math.pi / n - 0.06, RING - 0.06),
                rot=rot, color=col, rough=0.01)
    # kitabe taşı
    b.box((0.05, 0, 9.2), (0.2, 4.2, 1.35), color=jit(LIME, 0.02))
    # üst: yürüyüş yolu ve dişler
    b.box((-T / 2, 0, H + 0.1), (T, L, 0.2), color=BASALT[2])
    y = -L / 2 + 0.5
    while y < L / 2 - 0.4:
        b.stone((-0.4, y, H + 0.2 + 0.32), (0.8, 1.0, 0.62))
        b.stone((-0.4, y, H + 0.2 + 0.95), (0.8, 1.0, 0.6))
        y += 1.95
    return b.finish()


# ---------------------------------------------------------------- hepsi
def build_all():
    for o in list(bpy.data.objects):
        if o.type == 'MESH':
            bpy.data.objects.remove(o, do_unlink=True)
    for m in list(bpy.data.meshes):
        if m.users == 0:
            bpy.data.meshes.remove(m)
    objs = [
        wall_module("Wall_A", 11),
        wall_module("Wall_B", 23),
        tower("Tower_Band", 5, band=True),
        tower("Tower_Plain", 9, band=False),
        gate("Gate", 3),
    ]
    # yan yana diz (önizleme için); dışa aktarırken hepsi orijine alınır
    for i, o in enumerate(objs):
        o.location = (0, i * 20 - 40, 0)
    return {o.name: len(o.data.polygons) for o in objs}


def bake_ao(samples=48, distance=2.5):
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    sc.cycles.device = 'CPU'
    sc.cycles.samples = samples
    sc.render.bake.target = 'VERTEX_COLORS'
    sc.world.light_settings.distance = distance
    out = {}
    for ob in [o for o in bpy.data.objects if o.type == 'MESH']:
        me = ob.data
        ao = me.color_attributes.get("ao") or me.color_attributes.new("ao", 'BYTE_COLOR', 'CORNER')
        me.color_attributes.active_color = ao
        for o in bpy.context.view_layer.objects:
            o.select_set(False)
        ob.select_set(True)
        bpy.context.view_layer.objects.active = ob
        bpy.ops.object.bake(type='AO', target='VERTEX_COLORS')
        base = me.color_attributes["base"].data
        col = me.color_attributes["Col"].data
        aod = ao.data
        for i in range(len(col)):
            a = aod[i].color[0]
            k = 0.25 + 0.75 * a
            bc = base[i].color
            col[i].color = (bc[0] * k, bc[1] * k, bc[2] * k, 1.0)
        out[ob.name] = len(col)
    for ob in [o for o in bpy.data.objects if o.type == 'MESH']:
        me = ob.data
        for n in ("ao", "base"):
            if n in me.color_attributes:
                me.color_attributes.remove(me.color_attributes[n])
        me.color_attributes.active_color = me.color_attributes["Col"]
        me.color_attributes.render_color_index = 0
    return out


def export(path):
    keep = {}
    for ob in [o for o in bpy.data.objects if o.type == 'MESH']:
        keep[ob.name] = tuple(ob.location)
        ob.location = (0, 0, 0)
    for o in bpy.context.view_layer.objects:
        o.select_set(o.type == 'MESH')
    bpy.ops.export_scene.gltf(filepath=path, export_format='GLB', use_selection=True,
                              export_vertex_color='ACTIVE', export_normals=True, export_texcoords=False,
                              export_materials='EXPORT', export_draco_mesh_compression_enable=True,
                              export_draco_mesh_compression_level=6, export_apply=True,
                              export_cameras=False, export_lights=False)
    for n, loc in keep.items():
        bpy.data.objects[n].location = loc
    import os
    return os.path.getsize(path)
