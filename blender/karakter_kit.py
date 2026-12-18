"""Mezopotamya · oyuncu karakteri (Blender 5.x, bpy).

Blender MCP içinden:
    import sys, importlib; sys.path.insert(0, '<bu klasör>'); import karakter_kit as k; importlib.reload(k)
    k.build(); k.rig(); k.animate(); k.export('<çıktı.glb>')

Z yukarı, karakter -Y yönüne bakar (glTF'te +Z olur). Boy ~1.78 m.
Gövde parçaları Skin + Subdivision ile yumuşak, organik şekilde üretilir.
Ağırlıklar kemik doğrularına uzaklıkla hesaplanır (operatör gerektirmez).
Animasyonlar: Idle, Walk, Run, Jump (glTF'te ayrı klipler).
"""
import bpy, bmesh, math
from mathutils import Vector, Matrix

COL = 'Karakter'

# ------------------------------------------------------------------ malzemeler
def mat(name, rgb, rough=0.8, img=None, metal=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bs = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bs.inputs['Base Color'].default_value = (*rgb, 1)
    bs.inputs['Roughness'].default_value = rough
    bs.inputs['Metallic'].default_value = metal
    if img is not None:
        tx = nt.nodes.new('ShaderNodeTexImage')
        tx.image = img
        nt.links.new(tx.outputs['Color'], bs.inputs['Base Color'])
    nt.links.new(bs.outputs['BSDF'], out.inputs['Surface'])
    return m


def image(name, w, h, fn):
    im = bpy.data.images.get(name)
    if im:
        bpy.data.images.remove(im)
    im = bpy.data.images.new(name, w, h)
    px = [0.0] * (w * h * 4)
    for y in range(h):
        for x in range(w):
            r, g, b = fn(x, y)
            i = (y * w + x) * 4
            px[i:i + 4] = [r, g, b, 1.0]
    im.pixels = px
    im.pack()
    return im


def materials():
    pusi = image('pusi', 128, 128, lambda x, y: (0.02, 0.02, 0.022) if (((x // 6 + y // 6) % 2 == 0 and (x // 24 + y // 24) % 2 == 0) or (x % 48 < 2) or (y % 48 < 2)) else (0.8, 0.78, 0.74))
    kusak = image('kusak', 64, 64, lambda x, y: (0.55, 0.38, 0.08) if (y % 16 < 2) else ((0.16, 0.02, 0.02) if (y // 4) % 2 else (0.24, 0.035, 0.03)))
    return {
        'skin': mat('Ten', (0.42, 0.24, 0.16), 0.55),
        'coat': mat('Aba', (0.085, 0.055, 0.035), 0.95),
        'coat_dark': mat('AbaKenar', (0.03, 0.02, 0.014), 0.9),
        'shirt': mat('Gomlek', (0.32, 0.28, 0.22), 0.85),
        'salvar': mat('Salvar', (0.018, 0.017, 0.02), 0.9),
        'boot': mat('Cizme', (0.035, 0.022, 0.015), 0.45),
        'sash': mat('Kusak', (1, 1, 1), 0.8, kusak),
        'pusi': mat('Pusi', (1, 1, 1), 0.85, pusi),
        'hair': mat('Sac', (0.012, 0.009, 0.008), 0.6),
        'stubble': mat('Sakal', (0.07, 0.045, 0.035), 0.8),
        'eye': mat('GozAk', (0.8, 0.78, 0.74), 0.2),
        'iris': mat('Iris', (0.02, 0.012, 0.008), 0.1),
        'belt': mat('Kemer', (0.06, 0.035, 0.02), 0.5),
        'brass': mat('Pirinc', (0.55, 0.38, 0.12), 0.35, None, 1.0),
    }


# ------------------------------------------------------------------ yardımcılar
def collection():
    c = bpy.data.collections.get(COL)
    if not c:
        c = bpy.data.collections.new(COL)
        bpy.context.scene.collection.children.link(c)
    return c


def link(ob):
    collection().objects.link(ob)
    return ob


def bake_modifiers(ob):
    dg = bpy.context.evaluated_depsgraph_get()
    new = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    old = ob.data
    ob.modifiers.clear()
    ob.data = new
    bpy.data.meshes.remove(old)


def skin_part(name, pts, edges, radii, material, subsurf=2, root=0):
    me = bpy.data.meshes.new(name)
    me.from_pydata([Vector(p) for p in pts], edges, [])
    ob = link(bpy.data.objects.new(name, me))
    ob.modifiers.new('skin', 'SKIN')
    sv = me.skin_vertices[0].data
    for i, r in enumerate(radii):
        sv[i].radius = r if isinstance(r, (tuple, list)) else (r, r)
        sv[i].use_root = (i == root)
    if subsurf:
        md = ob.modifiers.new('sub', 'SUBSURF')
        md.levels = subsurf
        md.render_levels = subsurf
    bake_modifiers(ob)
    finish(ob, material)
    return ob


def finish(ob, material):
    me = ob.data
    for p in me.polygons:
        p.use_smooth = True
    me.materials.clear()
    me.materials.append(material)
    return ob


def ellipsoid(name, center, scale, material, seg=24, rings=14, rot=None, cut_below=None):
    bm = bmesh.new()
    m = Matrix.Translation(Vector(center))
    if rot is not None:
        m = m @ rot
    m = m @ Matrix.Diagonal((*scale, 1))
    bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=rings, radius=1.0, matrix=m, calc_uvs=True)
    if cut_below is not None:
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.z < cut_below], context='VERTS')
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    return finish(ob, material)


def lathe(name, profile, material, seg=32, thick=0.012, squash=(1.0, 1.0), open_front=0.0):
    """profile: [(z, rx, ry)] yukarıdan aşağı; elips halkalarından yüzey (aba eteği gibi)."""
    bm = bmesh.new()
    rings = []
    for (z, rx, ry) in profile:
        ring = []
        for i in range(seg + (1 if open_front else 0)):
            if open_front:
                a = -math.pi / 2 + open_front / 2 + (2 * math.pi - open_front) * i / seg
            else:
                a = 2 * math.pi * i / seg
            ring.append(bm.verts.new((math.cos(a) * rx * squash[0], math.sin(a) * ry * squash[1], z)))
        rings.append(ring)
    n = len(rings[0])
    for r in range(len(rings) - 1):
        for i in range(n if not open_front else n - 1):
            j = (i + 1) % n
            bm.faces.new((rings[r][i], rings[r][j], rings[r + 1][j], rings[r + 1][i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    sd = ob.modifiers.new('sub', 'SUBSURF')
    sd.levels = 1
    so = ob.modifiers.new('solid', 'SOLIDIFY')
    so.thickness = thick
    so.offset = 1.0
    bake_modifiers(ob)
    return finish(ob, material)


def skirt(name, z_top, z_bot, r_top, r_bot, material, seg=32, rings=6, thick=0.012):
    """Kapalı, düzgün etek: halkalar elle, yüzler tutarlı sırada; ince kalınlık verilir."""
    bm = bmesh.new()
    rs = []
    for k in range(rings + 1):
        t = k / rings
        e = t ** 0.8
        z = z_top + (z_bot - z_top) * t
        rx = r_top[0] + (r_bot[0] - r_top[0]) * e
        ry = r_top[1] + (r_bot[1] - r_top[1]) * e
        rs.append([bm.verts.new((math.cos(2 * math.pi * i / seg) * rx, math.sin(2 * math.pi * i / seg) * ry, z)) for i in range(seg)])
    for k in range(rings):
        for i in range(seg):
            i2 = (i + 1) % seg
            bm.faces.new((rs[k][i], rs[k + 1][i], rs[k + 1][i2], rs[k][i2]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    so = ob.modifiers.new('solid', 'SOLIDIFY')
    so.thickness = thick
    so.offset = -1.0
    bake_modifiers(ob)
    return finish(ob, material)


def box(name, center, size, material, rot=None, bevel=0.004):
    bm = bmesh.new()
    m = Matrix.Translation(Vector(center))
    if rot is not None:
        m = m @ rot
    m = m @ Matrix.Diagonal((*size, 1))
    bmesh.ops.create_cube(bm, size=1.0, matrix=m)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    if bevel:
        b = ob.modifiers.new('bev', 'BEVEL')
        b.width = bevel
        b.segments = 2
        bake_modifiers(ob)
    return finish(ob, material)


def torus(name, center, R, r, material, scale=(1, 1, 1), seg=40):
    bm = bmesh.new()
    rings = []
    minor = 10
    for i in range(seg):
        a = 2 * math.pi * i / seg
        ring = []
        for j in range(minor):
            b = 2 * math.pi * j / minor
            x = (R + r * math.cos(b)) * math.cos(a)
            y = (R + r * math.cos(b)) * math.sin(a)
            z = r * math.sin(b)
            ring.append(bm.verts.new((center[0] + x * scale[0], center[1] + y * scale[1], center[2] + z * scale[2])))
        rings.append(ring)
    uv_pts = []
    for i in range(seg):
        for j in range(minor):
            f = bm.faces.new((rings[i][j], rings[(i + 1) % seg][j], rings[(i + 1) % seg][(j + 1) % minor], rings[i][(j + 1) % minor]))
            uv_pts.append((f, i, j))
    uvl = bm.loops.layers.uv.new('UVMap')
    for f, i, j in uv_pts:
        coords = [(i / seg, j / minor), ((i + 1) / seg, j / minor), ((i + 1) / seg, (j + 1) / minor), (i / seg, (j + 1) / minor)]
        for l, c in zip(f.loops, coords):
            l[uvl].uv = (c[0] * 4, c[1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = link(bpy.data.objects.new(name, me))
    return finish(ob, material)


# ------------------------------------------------------------------ iskelet noktaları
J = {
    'hips': (0, 0.0, 0.98), 'spine': (0, 0.0, 1.16), 'chest': (0, 0.0, 1.34), 'neck': (0, 0.01, 1.52),
    'head': (0, 0.0, 1.61), 'head_top': (0, 0.0, 1.84),
}
for s, sx in (('L', 1), ('R', -1)):
    J[f'hip.{s}'] = (0.095 * sx, 0.0, 0.94)
    J[f'knee.{s}'] = (0.11 * sx, -0.015, 0.52)
    J[f'ankle.{s}'] = (0.115 * sx, 0.02, 0.09)
    J[f'toe.{s}'] = (0.12 * sx, -0.12, 0.03)
    J[f'shoulder.{s}'] = (0.185 * sx, 0.01, 1.455)
    J[f'elbow.{s}'] = (0.265 * sx, 0.03, 1.19)
    J[f'wrist.{s}'] = (0.305 * sx, 0.0, 0.955)
    J[f'hand_end.{s}'] = (0.315 * sx, -0.015, 0.84)
    J[f'clav.{s}'] = (0.03 * sx, 0.0, 1.44)

BONES = [  # isim, baş, uç, ebeveyn
    ('hips', 'hips', 'spine', None),
    ('spine', 'spine', 'chest', 'hips'),
    ('chest', 'chest', 'neck', 'spine'),
    ('neck', 'neck', 'head', 'chest'),
    ('head', 'head', 'head_top', 'neck'),
]
for s in ('L', 'R'):
    BONES += [
        (f'thigh.{s}', f'hip.{s}', f'knee.{s}', 'hips'),
        (f'shin.{s}', f'knee.{s}', f'ankle.{s}', f'thigh.{s}'),
        (f'foot.{s}', f'ankle.{s}', f'toe.{s}', f'shin.{s}'),
        (f'upper_arm.{s}', f'shoulder.{s}', f'elbow.{s}', 'chest'),
        (f'forearm.{s}', f'elbow.{s}', f'wrist.{s}', f'upper_arm.{s}'),
        (f'hand.{s}', f'wrist.{s}', f'hand_end.{s}', f'forearm.{s}'),
    ]

PARTS = {}  # obje adı -> aday kemikler (ağırlık için) ya da tek kemik


def j(n, dx=0, dy=0, dz=0):
    p = J[n]
    return (p[0] + dx, p[1] + dy, p[2] + dz)


# ------------------------------------------------------------------ model
def build():
    for o in list(bpy.data.objects):
        if o.users_collection and any(c.name == COL for c in o.users_collection):
            bpy.data.objects.remove(o, do_unlink=True)
    M = materials()
    legs = ['hips', 'thigh.L', 'thigh.R', 'shin.L', 'shin.R']

    # şalvar: belde geniş, dizde bol, bilekte büzgülü
    pts = [j('hips', dz=0.03), j('hip.L'), j('knee.L', dy=0.01), j('ankle.L', dz=0.16), j('ankle.L', dz=0.07),
           j('hip.R'), j('knee.R', dy=0.01), j('ankle.R', dz=0.16), j('ankle.R', dz=0.07)]
    edges = [(0, 1), (1, 2), (2, 3), (3, 4), (0, 5), (5, 6), (6, 7), (7, 8)]
    radii = [(0.165, 0.12), (0.12, 0.125), (0.105, 0.105), (0.085, 0.085), (0.055, 0.055),
             (0.12, 0.125), (0.105, 0.105), (0.085, 0.085), (0.055, 0.055)]
    PARTS[skin_part('Salvar', pts, edges, radii, M['salvar']).name] = legs

    # çizmeler
    for s in ('L', 'R'):
        a, t = J[f'ankle.{s}'], J[f'toe.{s}']
        pts = [(a[0], a[1], a[2] + 0.15), (a[0], a[1] + 0.025, a[2] - 0.035), (t[0], t[1] + 0.07, t[2] + 0.005), (t[0], t[1], t[2] + 0.0)]
        ob = skin_part(f'Cizme.{s}', pts, [(0, 1), (1, 2), (2, 3)], [(0.047, 0.05), (0.048, 0.06), (0.047, 0.04), (0.036, 0.03)], M['boot'])
        PARTS[ob.name] = [f'shin.{s}', f'foot.{s}']

    # gömlek/aba üst gövde + kollar
    pts = [j('hips', dz=0.05), j('spine'), j('chest', dz=0.02), j('neck', dz=-0.02),
           j('shoulder.L'), j('elbow.L'), j('wrist.L', dz=-0.005),
           j('shoulder.R'), j('elbow.R'), j('wrist.R', dz=-0.005)]
    edges = [(0, 1), (1, 2), (2, 3), (2, 4), (4, 5), (5, 6), (2, 7), (7, 8), (8, 9)]
    radii = [(0.15, 0.11), (0.145, 0.105), (0.16, 0.112), (0.062, 0.06),
             (0.062, 0.06), (0.05, 0.05), (0.048, 0.048), (0.062, 0.06), (0.05, 0.05), (0.048, 0.048)]
    PARTS[skin_part('AbaUst', pts, edges, radii, M['coat'], root=1).name] = [
        'hips', 'spine', 'chest', 'neck', 'upper_arm.L', 'forearm.L', 'upper_arm.R', 'forearm.R']

    # aba eteği (önü açık), dize kadar
    PARTS[skirt('AbaEtek', 1.04, 0.5, (0.148, 0.108), (0.25, 0.2), M['coat']).name] = ['spine', 'hips', 'thigh.L', 'thigh.R', 'shin.L', 'shin.R']
    # yaka ve ön kenar şeritleri
    ob = torus('Yaka', (0, 0.0, 1.5), 0.062, 0.016, M['coat_dark'], scale=(1.0, 1.0, 1.0))
    PARTS[ob.name] = ['chest', 'neck']
    # göğüste gömlek görünümü
    ob = ellipsoid('GomlekOn', (0, -0.094, 1.4), (0.038, 0.022, 0.085), M['shirt'])
    PARTS[ob.name] = 'chest'

    # kuşak ve kemer
    ob = torus('Kusak', (0, 0, 1.02), 0.145, 0.045, M['sash'], scale=(1.0, 0.77, 1.4))
    PARTS[ob.name] = ['hips', 'spine']
    ob = torus('Kemer', (0, 0, 1.072), 0.153, 0.011, M['belt'], scale=(1.0, 0.79, 1.0))
    PARTS[ob.name] = 'spine'
    ob = box('Toka', (0, -0.128, 1.072), (0.045, 0.012, 0.035), M['brass'])
    PARTS[ob.name] = 'spine'

    # eller
    for s in ('L', 'R'):
        w, e = J[f'wrist.{s}'], J[f'hand_end.{s}']
        sx = 1 if s == 'L' else -1
        pts = [(w[0], w[1], w[2] + 0.025), ((w[0] + e[0]) / 2, (w[1] + e[1]) / 2 - 0.005, (w[2] + e[2]) / 2 + 0.01), e, (w[0] - 0.012 * sx, w[1] - 0.04, w[2] - 0.05)]
        ob = skin_part(f'El.{s}', pts, [(0, 1), (1, 2), (0, 3)], [(0.03, 0.026), (0.04, 0.02), (0.028, 0.016), (0.014, 0.014)], M['skin'])
        PARTS[ob.name] = f'hand.{s}'

    # boyun ve baş
    ob = skin_part('Boyun', [j('neck', dz=-0.03), j('head', dz=0.04)], [(0, 1)], [(0.055, 0.058), (0.053, 0.055)], M['skin'])
    PARTS[ob.name] = ['neck', 'head']
    h = J['head']
    PARTS[ellipsoid('Kafa', (0, 0.005, h[2] + 0.105), (0.094, 0.108, 0.122), M['skin']).name] = 'head'
    PARTS[ellipsoid('Cene', (0, -0.032, h[2] + 0.05), (0.074, 0.076, 0.066), M['skin']).name] = 'head'
    PARTS[ellipsoid('Burun', (0, -0.106, h[2] + 0.1), (0.017, 0.03, 0.034), M['skin'], rot=Matrix.Rotation(0.25, 4, 'X')).name] = 'head'
    for s in (1, -1):
        sfx = 'L' if s > 0 else 'R'
        PARTS[ellipsoid(f'Kulak.{sfx}', (0.094 * s, 0.01, h[2] + 0.1), (0.012, 0.024, 0.034), M['skin']).name] = 'head'
        PARTS[ellipsoid(f'Goz.{sfx}', (0.034 * s, -0.088, h[2] + 0.127), (0.014, 0.012, 0.011), M['eye'], seg=12, rings=8).name] = 'head'
        PARTS[ellipsoid(f'Iris.{sfx}', (0.034 * s, -0.0995, h[2] + 0.127), (0.0075, 0.004, 0.0075), M['iris'], seg=10, rings=6).name] = 'head'
        PARTS[box(f'Kas.{sfx}', (0.036 * s, -0.098, h[2] + 0.15), (0.034, 0.008, 0.009), M['hair'], rot=Matrix.Rotation(-0.18 * s, 4, 'Y'), bevel=0.003).name] = 'head'
        PARTS[ellipsoid(f'Biyik.{sfx}', (0.022 * s, -0.104, h[2] + 0.068), (0.025, 0.009, 0.008), M['hair'], rot=Matrix.Rotation(0.35 * s, 4, 'Y')).name] = 'head'
    PARTS[ellipsoid('Sakal', (0, -0.04, h[2] + 0.04), (0.071, 0.07, 0.058), M['stubble'], cut_below=None).name] = 'head'
    # puşi: başı saran kumaş, alında sarım, arkada sarkan uç
    PARTS[ellipsoid('Pusi', (0, 0.01, h[2] + 0.13), (0.104, 0.117, 0.108), M['pusi'], cut_below=h[2] + 0.12).name] = 'head'
    PARTS[torus('PusiSarim', (0, 0.008, h[2] + 0.158), 0.1, 0.024, M['pusi'], scale=(1.0, 1.12, 0.9)).name] = 'head'
    ob = box('PusiUc', (0, 0.112, h[2] + 0.03), (0.075, 0.012, 0.21), M['pusi'], rot=Matrix.Rotation(-0.15, 4, 'X'), bevel=0.004)
    PARTS[ob.name] = ['head', 'neck']
    return {k: len(bpy.data.objects[k].data.vertices) for k in PARTS}


# ------------------------------------------------------------------ iskelet ve ağırlıklar
def seg_dist(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / ab.length_squared))
    return (p - (a + ab * t)).length


def rig():
    old = bpy.data.objects.get('Iskelet')
    if old:
        bpy.data.objects.remove(old, do_unlink=True)
    arm = bpy.data.armatures.new('Iskelet')
    ao = link(bpy.data.objects.new('Iskelet', arm))
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    bpy.context.view_layer.objects.active = ao
    ao.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    eb = arm.edit_bones
    for name, h, t, parent in BONES:
        b = eb.new(name)
        b.head = J[h]
        b.tail = J[t]
        b.roll = 0
        if parent:
            b.parent = eb[parent]
            b.use_connect = False
    bpy.ops.object.mode_set(mode='OBJECT')

    segs = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in arm.bones}
    for name, cand in PARTS.items():
        ob = bpy.data.objects[name]
        ob.vertex_groups.clear()
        groups = {}
        cands = [cand] if isinstance(cand, str) else cand
        for c in cands:
            groups[c] = ob.vertex_groups.new(name=c)
        for v in ob.data.vertices:
            if len(cands) == 1:
                groups[cands[0]].add([v.index], 1.0, 'REPLACE')
                continue
            ds = sorted(((seg_dist(v.co, *segs[c]), c) for c in cands))[:2]
            w = [1.0 / (d ** 4 + 1e-7) for d, _ in ds]
            s = sum(w)
            for (d, c), wi in zip(ds, w):
                if wi / s > 0.02:
                    groups[c].add([v.index], wi / s, 'REPLACE')
        ob.parent = ao
        md = ob.modifiers.new('Armature', 'ARMATURE')
        md.object = ao
    return [b.name for b in arm.bones]


# ------------------------------------------------------------------ animasyon
def fwd_sign(arm_ob):
    """Her kemik için: yerel X dönüşünün pozitif yönü kemiği öne (-Y) mi götürüyor?"""
    sg = {}
    for b in arm_ob.data.bones:
        z = b.matrix_local.to_3x3().col[2]
        sg[b.name] = 1.0 if z.y < 0 else -1.0
    return sg


def animate(fps=24):
    ao = bpy.data.objects['Iskelet']
    sc = bpy.context.scene
    sc.render.fps = fps
    sg = fwd_sign(ao)
    pb = ao.pose.bones
    for p in pb:
        p.rotation_mode = 'XYZ'
    if not ao.animation_data:
        ao.animation_data_create()
    for a in list(bpy.data.actions):
        if a.name in ('Idle', 'Walk', 'Run', 'Jump'):
            bpy.data.actions.remove(a)

    def F(name, ang):  # öne doğru dönüş (radyan)
        pb[name].rotation_euler.x = sg[name] * ang

    def T(name, ang):  # kemik ekseni etrafında burulma
        pb[name].rotation_euler.y = ang

    def S(name, ang):  # yana açılma
        pb[name].rotation_euler.z = ang

    def clear():
        for p in pb:
            p.rotation_euler = (0, 0, 0)
            p.location = (0, 0, 0)

    def key(frame):
        for p in pb:
            p.keyframe_insert('rotation_euler', frame=frame)
            p.keyframe_insert('location', frame=frame)

    def make(name, frames, pose):
        act = bpy.data.actions.new(name)
        act.use_fake_user = True
        ao.animation_data.action = act
        for f in range(frames + 1):
            clear()
            pose(f / frames)
            key(f + 1)
        for fc in getattr(act, 'fcurves', []):
            for kp in fc.keyframe_points:
                kp.interpolation = 'LINEAR'
        return act

    TAU = 2 * math.pi

    def arms_rest(side_open=0.08):
        S('upper_arm.L', side_open)
        S('upper_arm.R', -side_open)

    def walk(p):
        t = TAU * p
        arms_rest(0.1)
        for s, o in (('L', 0.0), ('R', math.pi)):
            tt = t + o
            F(f'thigh.{s}', 0.42 * math.sin(tt))
            F(f'shin.{s}', -(0.06 + 0.85 * max(0.0, math.cos(tt))))
            F(f'foot.{s}', 0.25 * max(0.0, math.cos(tt)) - 0.12 * math.sin(tt))
            F(f'upper_arm.{s}', -0.34 * math.sin(tt))
            F(f'forearm.{s}', 0.22 + 0.18 * max(0.0, -math.sin(tt)))
        pb['hips'].location.y = 0.022 * math.cos(2 * t)
        T('hips', 0.07 * math.sin(t))
        T('chest', -0.1 * math.sin(t))
        F('spine', 0.04)
        F('head', -0.03)

    def run(p):
        t = TAU * p
        arms_rest(0.14)
        for s, o in (('L', 0.0), ('R', math.pi)):
            tt = t + o
            F(f'thigh.{s}', 0.15 + 0.75 * math.sin(tt))
            F(f'shin.{s}', -(0.25 + 1.45 * max(0.0, math.cos(tt))))
            F(f'foot.{s}', 0.35 * max(0.0, math.cos(tt)) - 0.2 * math.sin(tt))
            F(f'upper_arm.{s}', -0.75 * math.sin(tt))
            F(f'forearm.{s}', 1.15 + 0.25 * math.sin(tt))
        pb['hips'].location.y = 0.045 * math.cos(2 * t) - 0.03
        T('hips', 0.12 * math.sin(t))
        T('chest', -0.16 * math.sin(t))
        F('spine', 0.18)
        F('chest', 0.06)
        F('head', -0.15)

    def idle(p):
        t = TAU * p
        arms_rest(0.12)
        b = math.sin(t)
        F('chest', 0.015 * b)
        F('spine', 0.01 * b)
        F('head', -0.02 * b + 0.01)
        T('head', 0.06 * math.sin(t * 1.0 + 1))
        for s in ('L', 'R'):
            F(f'upper_arm.{s}', 0.03 + 0.02 * b)
            F(f'forearm.{s}', 0.12 + 0.02 * b)
            F(f'thigh.{s}', 0.02)
            F(f'shin.{s}', -0.04)
        pb['hips'].location.y = -0.004 * (1 - b)

    def jump(p):
        b = 0.04 * math.sin(TAU * p)
        S('upper_arm.L', 0.45)
        S('upper_arm.R', -0.45)
        F('upper_arm.L', 0.6 + b)
        F('upper_arm.R', 0.35 - b)
        F('forearm.L', 0.7)
        F('forearm.R', 0.9)
        F('thigh.L', 0.95 + b)
        F('shin.L', -1.3)
        F('thigh.R', 0.25 - b)
        F('shin.R', -0.7)
        F('foot.L', 0.3)
        F('spine', 0.12)
        F('head', -0.1)

    acts = [make('Idle', 72, idle), make('Walk', 24, walk), make('Run', 16, run), make('Jump', 12, jump)]
    clear()
    ao.animation_data.action = acts[0]
    return [(a.name, tuple(a.frame_range)) for a in acts]


def pose_preview(action, frame):
    ao = bpy.data.objects['Iskelet']
    ao.animation_data.action = bpy.data.actions[action]
    bpy.context.scene.frame_set(frame)


def export(path):
    ao = bpy.data.objects['Iskelet']
    ao.animation_data.action = None
    for p in ao.pose.bones:
        p.rotation_euler = (0, 0, 0)
        p.location = (0, 0, 0)
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    ao.select_set(True)
    for name in PARTS:
        bpy.data.objects[name].select_set(True)
    bpy.context.view_layer.objects.active = ao
    bpy.ops.export_scene.gltf(filepath=path, export_format='GLB', use_selection=True,
                              export_animation_mode='ACTIONS', export_anim_single_armature=True,
                              export_skins=True, export_all_influences=False, export_def_bones=False,
                              export_apply=False, export_cameras=False, export_lights=False,
                              export_draco_mesh_compression_enable=True, export_yup=True)
    import os
    return os.path.getsize(path)
