"""Mezopotamya · gerçekçi oyuncu karakteri (Blender 5.x + MPFB 2.0.18, CC0 MakeHuman varlıkları).

Adımlar:
    import insan_kit as h
    h.human()      # anatomik gövde + yüz, cilt, göz, kaş, kirpik, oyun iskeleti (game_engine)
    h.clothes()    # puşi, aba, kuşak, şalvar, çizme, bıyık (bizim tasarım, gövdeye oturtulur)
    h.animate()    # Idle, Walk, Run, Jump (game_engine kemikleri)
    h.export(path)

Gövde, yüz ve dokular MakeHuman sistem varlıklarından (CC0) gelir; kıyafetler kodla üretilir ve
ağırlıklarını gövdeden Data Transfer ile alır.
"""
import bpy, bmesh, math, os
from mathutils import Vector, Matrix, Quaternion

MPFB = 'bl_ext.user_default.mpfb'
DATA = os.path.expanduser('~/Library/Application Support/Blender/5.2/extensions/.user/user_default/mpfb/data')
COL = 'Insan'


def _svc():
    import importlib
    hs = importlib.import_module(MPFB + '.services.humanservice').HumanService
    return hs


def collection():
    c = bpy.data.collections.get(COL)
    if not c:
        c = bpy.data.collections.new(COL)
        bpy.context.scene.collection.children.link(c)
    return c


def clear_scene():
    for o in list(bpy.data.objects):
        if o.type in ('MESH', 'ARMATURE', 'EMPTY', 'CURVE'):
            bpy.data.objects.remove(o, do_unlink=True)
    for d in (bpy.data.meshes, bpy.data.armatures, bpy.data.materials, bpy.data.images, bpy.data.node_groups):
        for x in list(d):
            if x.users == 0:
                d.remove(x)


def human():
    clear_scene()
    HS = _svc()
    macro = {
        'gender': 1.0, 'age': 0.62, 'muscle': 0.62, 'weight': 0.52, 'proportions': 0.7,
        'height': 0.58, 'cupsize': 0.5, 'firmness': 0.5,
        'race': {'caucasian': 0.72, 'asian': 0.08, 'african': 0.2},
    }
    body = HS.create_human(mask_helpers=True, detailed_helpers=True, extra_vertex_groups=True,
                           feet_on_ground=True, scale=0.1, macro_detail_dict=macro)
    body.name = 'Govde'
    HS.set_character_skin(os.path.join(DATA, 'skins/middleage_caucasian_male/middleage_caucasian_male.mhmat'),
                          body, skin_type='GAMEENGINE', material_instances=False)
    rig = HS.add_builtin_rig(body, 'game_engine', import_weights=True)
    rig.name = 'Iskelet'
    for kind, f in (('Eyes', 'eyes/high-poly/high-poly.mhclo'),
                    ('Eyebrows', 'eyebrows/eyebrow010/eyebrow010.mhclo'),
                    ('Eyelashes', 'eyelashes/eyelashes02/eyelashes02.mhclo')):
        p = os.path.join(DATA, f)
        if os.path.exists(p):
            HS.add_mhclo_asset(p, body, asset_type=kind, subdiv_levels=0, material_type='GAMEENGINE')
    objs = [o for o in bpy.data.objects if o.type in ('MESH', 'ARMATURE')]
    for o in objs:
        for c in list(o.users_collection):
            c.objects.unlink(o)
        collection().objects.link(o)
    return {o.name: (o.type, len(o.data.vertices) if o.type == 'MESH' else len(o.data.bones)) for o in objs}


# =================================================================== kıyafetler
import numpy as np
from mathutils import kdtree, Quaternion


def _img(name, size, rgb_fn):
    """rgb_fn(u, v) numpy dizileriyle çalışır; 0..1 doğrusal renk döndürür (h, w, 3)."""
    old = bpy.data.images.get(name)
    if old:
        bpy.data.images.remove(old)
    im = bpy.data.images.new(name, size, size, alpha=False)
    v, u = np.mgrid[0:size, 0:size] / size
    rgb = rgb_fn(u, v)
    px = np.ones((size, size, 4), dtype=np.float32)
    px[..., :3] = np.clip(rgb, 0, 1)
    im.pixels.foreach_set(px.ravel())
    im.pack()
    return im


def _noise(size, scale, seed=1):
    rng = np.random.default_rng(seed)
    g = rng.random((scale + 1, scale + 1))
    g[-1, :] = g[0, :]
    g[:, -1] = g[:, 0]
    x = np.linspace(0, scale, size, endpoint=False)
    i = x.astype(int)
    f = x - i
    f = f * f * (3 - 2 * f)
    a = g[np.ix_(i, i)] * (1 - f)[None, :] + g[np.ix_(i, i + 1)] * f[None, :]
    b = g[np.ix_(i + 1, i)] * (1 - f)[None, :] + g[np.ix_(i + 1, i + 1)] * f[None, :]
    return a * (1 - f)[:, None] + b * f[:, None]


def _fbm(size, seed=1):
    return (_noise(size, 8, seed) * 0.5 + _noise(size, 32, seed + 1) * 0.3 + _noise(size, 128, seed + 2) * 0.2)


def _mat(name, base=(0.5, 0.5, 0.5), rough=0.85, img=None, alpha=None, blend=False):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial')
    bs = nt.nodes.new('ShaderNodeBsdfPrincipled')
    bs.inputs['Base Color'].default_value = (*base, 1)
    bs.inputs['Roughness'].default_value = rough
    if img is not None:
        tx = nt.nodes.new('ShaderNodeTexImage')
        tx.image = img
        nt.links.new(tx.outputs['Color'], bs.inputs['Base Color'])
    if alpha is not None:
        bs.inputs['Alpha'].default_value = alpha
    if blend:
        m.surface_render_method = 'BLENDED'
    nt.links.new(bs.outputs['BSDF'], out.inputs['Surface'])
    return m


def cloth_materials():
    S = 512
    wool = _img('yun', S, lambda u, v: (np.array([0.2, 0.135, 0.085])[None, None, :]
                                        * (0.75 + 0.5 * _fbm(S, 3))[..., None]
                                        * (0.94 + 0.06 * np.sin((u + v) * S * 0.9))[..., None]))
    salvar = _img('salvar', S, lambda u, v: (np.array([0.045, 0.042, 0.048])[None, None, :]
                                             * (0.7 + 0.6 * _fbm(S, 7))[..., None]))

    def pusi_fn(u, v):
        k = 18.0
        a = np.abs(((u + v) * k) % 1 - 0.5)
        b = np.abs(((u - v) * k) % 1 - 0.5)
        net = np.clip((0.09 - np.minimum(a, b)) / 0.04, 0, 1)          # ince çapraz ağ
        cx = np.abs((u * k * 2) % 1 - 0.5); cy = np.abs((v * k * 2) % 1 - 0.5)
        dots = np.clip((0.16 - np.maximum(cx, cy)) / 0.05, 0, 1) * 0.8    # küçük kareler
        band = np.clip((0.04 - np.abs((v * 3) % 1 - 0.5 + 0.0) + 0.42) / 0.02, 0, 1) * 0.0
        d = np.clip(net + dots + band, 0, 1)
        white = np.array([0.74, 0.72, 0.68]); black = np.array([0.02, 0.02, 0.025])
        base = white[None, None, :] * (1 - d[..., None]) + black[None, None, :] * d[..., None]
        return base * (0.88 + 0.24 * _fbm(S, 11))[..., None]
    pusi = _img('pusi', S, pusi_fn)

    def kusak_fn(u, v):
        band = (v * 10).astype(int) % 2
        gold = (np.abs(((v * 10) % 1) - 0.5) < 0.06)
        base = np.where(band[..., None] == 0, np.array([0.18, 0.02, 0.02]), np.array([0.26, 0.04, 0.03]))
        base = np.where(gold[..., None], np.array([0.55, 0.36, 0.08]), base)
        return base * (0.85 + 0.3 * _fbm(S, 5))[..., None]
    kusak = _img('kusak', S, kusak_fn)
    deri = _img('deri', S, lambda u, v: (np.array([0.045, 0.026, 0.016])[None, None, :]
                                         * (0.6 + 0.8 * _fbm(S, 9))[..., None]))
    def mintan_fn(u, v):
        weave = 0.96 + 0.04 * np.sin(u * S * 2.2) * np.sin(v * S * 2.2)
        return np.array([0.58, 0.53, 0.43])[None, None, :] * ((0.9 + 0.2 * _fbm(S, 21)) * weave)[..., None]
    mintan = _img('mintan', S, mintan_fn)

    def yelek_fn(u, v):
        base = np.array([0.05, 0.03, 0.022])[None, None, :] * (0.75 + 0.5 * _fbm(S, 31))[..., None]
        return base
    yelek = _img('yelek', S, yelek_fn)
    return {
        'mintan': _mat('Mintan', rough=0.85, img=mintan),
        'yelek': _mat('Yelek', rough=0.8, img=yelek),
        'aba': _mat('Aba', rough=0.95, img=wool),
        'salvar': _mat('Salvar', rough=0.9, img=salvar),
        'pusi': _mat('Pusi', rough=0.9, img=pusi),
        'kusak': _mat('Kusak', rough=0.85, img=kusak),
        'cizme': _mat('Cizme', rough=0.5, img=deri),
        'biyik': _mat('Biyik', base=(0.018, 0.012, 0.009), rough=0.7),
        'sakal': _mat('Sakal', base=(0.022, 0.015, 0.011), rough=0.95, img=_img('sakal', 256, lambda u, v: (np.array([0.026, 0.018, 0.013])[None, None, :] * (0.6 + 0.8 * _fbm(256, 13))[..., None]))),
        'yaka': _mat('Yaka', base=(0.03, 0.02, 0.014), rough=0.9),
    }


def rest_pose():
    """İskeleti dinlenme pozuna alır: kıyafetler hep bu pozda ölçülüp kurulmalı."""
    rig = bpy.data.objects['Iskelet']
    if rig.animation_data:
        rig.animation_data.action = None
    for pbn in rig.pose.bones:
        pbn.rotation_quaternion = Quaternion(); pbn.location = Vector()
    bpy.context.view_layer.update()


def body_eval():
    rest_pose()
    body = bpy.data.objects['Govde']
    dg = bpy.context.evaluated_depsgraph_get()
    ev = body.evaluated_get(dg)
    me = bpy.data.meshes.new_from_object(ev, preserve_all_data_layers=True, depsgraph=dg)
    return body, me


def _link_obj(name, me, mat):
    old = bpy.data.objects.get(name)
    if old:
        bpy.data.objects.remove(old, do_unlink=True)
    ob = bpy.data.objects.new(name, me)
    collection().objects.link(ob)
    me.materials.clear()
    me.materials.append(mat)
    for p in me.polygons:
        p.use_smooth = True
    return ob


def shell(name, bme, groups_of, keep_face, offset, mat, uv_fn=None):
    """Gövde yüzeyinden kıyafet kabuğu: seçilen yüzleri kopyalar, normal boyunca dışarı iter.
    groups_of: grup indeksi -> ad. keep_face(merkez, baskın_grup) -> bool. offset(konum, normal) -> metre."""
    bm = bmesh.new()
    bm.from_mesh(bme)
    dl = bm.verts.layers.deform.active

    def dom(v):
        d = [(k, w) for k, w in v[dl].items() if k in groups_of]
        best = max(d, key=lambda kv: kv[1])[0] if d else None
        return groups_of.get(best, '')
    kill = []
    for f in bm.faces:
        doms = [dom(v) for v in f.verts]
        main = max(set(doms), key=doms.count)
        if not keep_face(f.calc_center_median(), main):
            kill.append(f)
    bmesh.ops.delete(bm, geom=kill, context='FACES')
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bm.normal_update()
    for v in bm.verts:
        v.co = v.co + v.normal * offset(v.co.copy(), v.normal.copy())
    bm.verts.layers.deform.remove(dl)   # gövdenin grup numaraları taşınmasın; ağırlıklar sonra aktarılır
    if uv_fn:
        uvl = bm.loops.layers.uv.active or bm.loops.layers.uv.new('UVMap')
        for f in bm.faces:
            for l in f.loops:
                l[uvl].uv = uv_fn(l.vert.co)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = _link_obj(name, me, mat)
    return ob


def ring_mesh(name, profile, mat, seg=48, uv_scale=(4, 1)):
    """profile: [(z, cx, cy, rx, ry)] yukarıdan aşağı; kapalı, düzgün halka yüzey (etek, kuşak)."""
    bm = bmesh.new()
    rings = []
    for (z, cx, cy, rx, ry) in profile:
        rings.append([bm.verts.new((cx + math.cos(2 * math.pi * i / seg) * rx, cy + math.sin(2 * math.pi * i / seg) * ry, z)) for i in range(seg)])
    uvl = bm.loops.layers.uv.new('UVMap')
    n = len(profile)
    for k in range(n - 1):
        for i in range(seg):
            i2 = (i + 1) % seg
            f = bm.faces.new((rings[k][i], rings[k + 1][i], rings[k + 1][i2], rings[k][i2]))
            for l, (a, b) in zip(f.loops, ((i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k))):
                l[uvl].uv = (a / seg * uv_scale[0], 1 - b / (n - 1) * uv_scale[1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = _link_obj(name, me, mat)
    so = ob.modifiers.new('k', 'SOLIDIFY')
    so.thickness = 0.008
    so.offset = -1
    dg = bpy.context.evaluated_depsgraph_get()
    new = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    ob.modifiers.clear()
    old = ob.data
    ob.data = new
    bpy.data.meshes.remove(old)
    return ob


def arc_mesh(name, profile, mat, a0, a1, seg=40, uv_scale=(4, 1)):
    """Açık halka yüzey: açı a0..a1 (radyan, 0 = +X, π/2 = +Y arka). Örtü ve pelerin için."""
    bm = bmesh.new()
    rings = []
    for (z, cx, cy, rx, ry) in profile:
        ring = []
        for i in range(seg + 1):
            a = a0 + (a1 - a0) * i / seg
            ring.append(bm.verts.new((cx + math.cos(a) * rx, cy + math.sin(a) * ry, z)))
        rings.append(ring)
    uvl = bm.loops.layers.uv.new('UVMap')
    n = len(profile)
    for k in range(n - 1):
        for i in range(seg):
            f = bm.faces.new((rings[k][i], rings[k + 1][i], rings[k + 1][i + 1], rings[k][i + 1]))
            for l, (a, b) in zip(f.loops, ((i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k))):
                l[uvl].uv = (a / seg * uv_scale[0], 1 - b / (n - 1) * uv_scale[1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = _link_obj(name, me, mat)
    sd = ob.modifiers.new('sub', 'SUBSURF'); sd.levels = 1
    so = ob.modifiers.new('k', 'SOLIDIFY'); so.thickness = 0.006; so.offset = -1
    dg = bpy.context.evaluated_depsgraph_get()
    new = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    ob.modifiers.clear(); old = ob.data; ob.data = new; bpy.data.meshes.remove(old)
    return ob


def boots(bme, groups_of, ankle_z, mat):
    """Her ayak için ayak + bilek köşelerinin dışbükey zarfı: parmaksız, düzgün çizme; sonra yumuşatılır."""
    bm = bmesh.new()
    for side in ('l', 'r'):
        names = {'foot_' + side, 'ball_' + side, 'calf_' + side}
        pts = []
        for v in bme.vertices:
            gs = [(groups_of.get(g.group), g.weight) for g in v.groups if g.group in groups_of]
            if not gs:
                continue
            n = max(gs, key=lambda x: x[1])[0]
            if n in names and v.co.z < ankle_z + 0.17:
                pts.append(v.co.copy())
        tmp = bmesh.new()
        vs = [tmp.verts.new(p) for p in pts]
        bmesh.ops.convex_hull(tmp, input=vs)
        bmesh.ops.delete(tmp, geom=[v for v in tmp.verts if not v.link_faces], context='VERTS')
        me_t = bpy.data.meshes.new('t'); tmp.to_mesh(me_t); tmp.free()
        bm.from_mesh(me_t); bpy.data.meshes.remove(me_t)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new('Cizme'); bm.to_mesh(me); bm.free()
    ob = _link_obj('Cizme', me, mat)
    rm = ob.modifiers.new('rm', 'REMESH'); rm.mode = 'SMOOTH'; rm.octree_depth = 6; rm.use_smooth_shade = True
    sm = ob.modifiers.new('sm', 'SMOOTH'); sm.factor = 0.8; sm.iterations = 6
    dp = ob.modifiers.new('dp', 'DISPLACE'); dp.strength = 0.006
    dg = bpy.context.evaluated_depsgraph_get()
    nm = bpy.data.meshes.new_from_object(ob.evaluated_get(dg)); ob.modifiers.clear(); om = ob.data; ob.data = nm; bpy.data.meshes.remove(om)
    for v in ob.data.vertices:
        if v.co.z < 0.004:
            v.co.z = 0.004
    ob.data.materials.clear(); ob.data.materials.append(mat)
    for p in ob.data.polygons:
        p.use_smooth = True
    return ob


def cross_section(bme, z0, z1, xlim=None):
    pts = [v.co for v in bme.vertices if z0 <= v.co.z <= z1 and (xlim is None or abs(v.co.x) < xlim)]
    xs = [p.x for p in pts]
    ys = [p.y for p in pts]
    return ((min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2, (max(xs) - min(xs)) / 2, (max(ys) - min(ys)) / 2)


def transfer_weights(ob, bme, groups_of, k=6):
    """Her köşe için gövdedeki en yakın k köşenin ağırlıklarını uzaklıkla karıştırır."""
    kd = kdtree.KDTree(len(bme.vertices))
    for v in bme.vertices:
        kd.insert(v.co, v.index)
    kd.balance()
    names = sorted(set(groups_of.values()))
    vg = {n: ob.vertex_groups.new(name=n) for n in names}
    bw = [{groups_of[g.group]: g.weight for g in v.groups if g.group in groups_of} for v in bme.vertices]
    for v in ob.data.vertices:
        acc = {}
        tot = 0
        for co, idx, d in kd.find_n(v.co, k):
            w = 1.0 / (d * d + 1e-6)
            tot += w
            for n, x in bw[idx].items():
                acc[n] = acc.get(n, 0) + x * w
        s = sum(acc.values()) or 1
        for n, x in acc.items():
            if x / s > 0.01:
                vg[n].add([v.index], x / s, 'REPLACE')
    rig = bpy.data.objects['Iskelet']
    ob.parent = rig
    md = ob.modifiers.new('Armature', 'ARMATURE')
    md.object = rig


def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


DEFORM = None


def hide_covered(body, B):
    """Kıyafetin altında kalan gövdeyi gizler (MASK, ters): gövde, kol, bacak, ayak. Baş, boyun, eller görünür."""
    neck_z = B['neck_01'][0].z
    wrist = B['hand_l'][0]
    covered = {'pelvis', 'spine_01', 'spine_02', 'spine_03', 'clavicle_l', 'clavicle_r', 'upperarm_l', 'upperarm_r',
               'lowerarm_l', 'lowerarm_r', 'thigh_l', 'thigh_r', 'calf_l', 'calf_r', 'foot_l', 'foot_r', 'ball_l', 'ball_r'}
    idx = {g.index: g.name for g in body.vertex_groups}
    vg = body.vertex_groups.get('gizli') or body.vertex_groups.new(name='gizli')
    hide = []
    for v in body.data.vertices:
        best, bw = None, 0
        for g in v.groups:
            n = idx.get(g.group)
            if n in covered or n in ('hand_l', 'hand_r', 'neck_01', 'head'):
                if g.weight > bw:
                    best, bw = n, g.weight
        if best in covered:
            co = v.co
            near_wrist = min((co - wrist).length, (co - Vector((-wrist.x, wrist.y, wrist.z))).length) < 0.07
            if not near_wrist and co.z < neck_z - 0.02:
                hide.append(v.index)
    vg.remove(list(range(len(body.data.vertices))))
    vg.add(hide, 1.0, 'REPLACE')
    md = body.modifiers.get('Gizle') or body.modifiers.new('Gizle', 'MASK')
    md.vertex_group = 'gizli'
    md.invert_vertex_group = True
    return len(hide)


def clothes():
    b0 = bpy.data.objects['Govde']
    if b0.modifiers.get('Gizle'):
        b0.modifiers.remove(b0.modifiers['Gizle'])
    body, bme = body_eval()
    rig = bpy.data.objects['Iskelet']
    deform = {b.name for b in rig.data.bones if b.use_deform}
    groups_of = {g.index: g.name for g in body.vertex_groups if g.name in deform}
    allg = {g.index: g.name for g in body.vertex_groups}
    M = cloth_materials()
    for o in [o for o in bpy.data.objects if o.get('kiyafet')]:
        bpy.data.objects.remove(o, do_unlink=True)

    B = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in rig.data.bones}
    hip_z = B['pelvis'][0].z
    knee_z = B['calf_l'][0].z
    ankle_z = B['foot_l'][0].z
    neck_z = B['neck_01'][0].z
    head_z = B['head'][0].z
    wrist_l = B['hand_l'][0]

    torso = {'pelvis', 'spine_01', 'spine_02', 'spine_03', 'clavicle_l', 'clavicle_r', 'upperarm_l', 'upperarm_r', 'lowerarm_l', 'lowerarm_r', 'neck_01'}
    made = []

    # --- aba üst gövde ve kollar (bilekte genişleyen yen)
    def keep_ust(c, g):
        if g not in torso:
            return False
        if g == 'neck_01' and c.z > neck_z + 0.03:
            return False
        if g == 'pelvis' and c.z < hip_z - 0.06:
            return False
        return True

    def off_ust(co, n):
        arm = abs(co.x) > 0.2 and co.z < 1.48
        cuff = 0.0
        if arm:
            d = (co - wrist_l).length if co.x > 0 else (co - Vector((-wrist_l.x, wrist_l.y, wrist_l.z))).length
            cuff = 0.02 * (1 - smooth(d / 0.25))
        return 0.013 + (0.01 if arm else 0.0) + cuff
    made.append(shell('Mintan', bme, groups_of, keep_ust, off_ust, M['mintan']))

    # --- yelek: gövdeyi saran, kolsuz
    vest = {'spine_01', 'spine_02', 'spine_03', 'pelvis'}

    def keep_yelek(c, g):
        if g in ('clavicle_l', 'clavicle_r'):
            return abs(c.x) < 0.15
        return g in vest and c.z > hip_z - 0.02 and abs(c.x) < 0.2

    def uv_cyl(co):
        return (math.atan2(co.x, co.y) / (2 * math.pi) * 2 + 0.5, co.z * 2)
    made.append(shell('Yelek', bme, groups_of, keep_yelek, lambda co, n: 0.026, M['yelek'], uv_cyl))

    # --- şalvar: dizde bol, bilekte büzgülü
    legs = {'pelvis', 'thigh_l', 'thigh_r', 'calf_l', 'calf_r'}

    def keep_sal(c, g):
        return (g in legs or g == 'spine_01') and ankle_z + 0.1 < c.z < hip_z + 0.1

    def off_sal(co, n):
        t = (co.z - (ankle_z + 0.1)) / (hip_z + 0.1 - ankle_z - 0.1)
        bag = smooth(t / 0.3) * (1 - 0.75 * smooth((t - 0.55) / 0.4))    # bilekte büzgü, diz çevresi bol, kalçada dar
        side = 0.5 + 0.5 * abs(n.x)
        return 0.012 + 0.05 * bag * side
    made.append(shell('Salvar', bme, groups_of, keep_sal, off_sal, M['salvar']))

    # --- çizmeler
    def keep_cz(c, g):
        return g in ('foot_l', 'foot_r', 'ball_l', 'ball_r') or (g in ('calf_l', 'calf_r') and c.z < ankle_z + 0.17)
    made.append(boots(bme, groups_of, ankle_z, M['cizme']))

    # --- puşi: başın üstü ve arkası
    hc = (B['head'][0] + B['head'][1]) / 2
    brow_z = head_z + 0.075

    def keep_pusi(c, g):
        if g not in ('head', 'neck_01'):
            return False
        return c.z > brow_z - 0.005

    def uv_sph(co):
        d = co - hc
        return (math.atan2(d.x, d.y) / (2 * math.pi) * 3 + 0.5, d.z * 3)
    made.append(shell('Pusi', bme, groups_of, keep_pusi, lambda co, n: 0.018 + 0.016 * smooth((co.z - brow_z) / 0.08), M['pusi'], uv_sph))
    bx, by, brx, bry = cross_section(bme, brow_z + 0.005, brow_z + 0.02, xlim=0.12)
    made.append(ring_mesh('PusiSarim', [(brow_z + 0.045, bx, by + 0.004, brx + 0.03, bry + 0.03), (brow_z + 0.025, bx, by + 0.002, brx + 0.04, bry + 0.04),
                                         (brow_z + 0.002, bx, by, brx + 0.034, bry + 0.034)], M['pusi'], seg=48, uv_scale=(6, 0.4)))
    # örtü: alındaki sarımın altından yanaklara ve enseye inen kumaş (önü açık)
    nx0, ny0, nrx0, nry0 = cross_section(bme, neck_z + 0.0, neck_z + 0.02, xlim=0.12)
    made.append(arc_mesh('PusiOrtu', [(brow_z + 0.01, bx, by + 0.004, brx + 0.03, bry + 0.032),
                                      (head_z + 0.03, bx, by + 0.012, brx + 0.03, bry + 0.03),
                                      (neck_z + 0.03, nx0, ny0 + 0.02, nrx0 + 0.055, nry0 + 0.05),
                                      (neck_z - 0.06, nx0, ny0 + 0.03, nrx0 + 0.11, nry0 + 0.08)],
                         M['pusi'], a0=-math.pi / 2 + 0.85, a1=1.5 * math.pi - 0.85, seg=40, uv_scale=(5, 1)))

    # --- yüz bölgeleri: dudaklardan bıyık ve sakal gölgesi
    lips_idx = next(g.index for g in body.vertex_groups if g.name == 'lips')
    lp = [v.co for v in bme.vertices if any(g.group == lips_idx and g.weight > 0.5 for g in v.groups)]
    lz0, lz1 = min(p.z for p in lp), max(p.z for p in lp)
    ly = min(p.y for p in lp)
    lx = max(abs(p.x) for p in lp)

    def keep_biyik(c, g):
        if g != 'head' or c.y > ly + 0.03:
            return False
        upper = lz1 - 0.002 < c.z < lz1 + 0.017 and abs(c.x) < lx + 0.006
        sides = lz0 - 0.012 < c.z <= lz1 and lx - 0.004 < abs(c.x) < lx + 0.008
        return upper or sides

    def off_biyik(co, n):
        mid = 1 - smooth(abs(co.x) / (lx + 0.008))
        return 0.0035 + 0.003 * mid

    def keep_sakal(c, g):
        if g not in ('head', 'neck_01'):
            return False
        if c.y > hc.y - 0.005 or c.z > lz1 + 0.03:
            return False
        if c.z > lz1 + 0.012 and abs(c.x) < lx + 0.02:  # burun altı ve yanak üstü açık
            return False
        if lz0 - 0.004 < c.z < lz1 + 0.004 and abs(c.x) < lx + 0.003:  # dudaklar açık
            return False
        if g == 'neck_01' and c.z < neck_z + 0.02:
            return False
        return True

    # --- aba eteği: belden dize, önü kapalı, hafif kloş
    cx, cy, rx, ry = cross_section(bme, hip_z - 0.04, hip_z + 0.02, xlim=0.3)
    kx, ky, krx, kry = cross_section(bme, knee_z + 0.05, knee_z + 0.15)
    prof = []
    top, bot = hip_z + 0.03, knee_z - 0.04
    for i in range(9):
        t = i / 8
        e = t ** 0.75
        prof.append((top + (bot - top) * t, cx, cy + 0.005 * t,
                     rx + 0.03 + (max(krx, rx) + 0.06 - rx) * e, ry + 0.03 + (max(kry, ry) + 0.07 - ry) * e))

    # --- kuşak ve yaka
    wx, wy, wrx, wry = cross_section(bme, hip_z + 0.06, hip_z + 0.12, xlim=0.3)
    kp = [(hip_z + 0.15, wx, wy, wrx + 0.022, wry + 0.022), (hip_z + 0.11, wx, wy, wrx + 0.032, wry + 0.03),
          (hip_z + 0.05, wx, wy, wrx + 0.034, wry + 0.032), (hip_z + 0.01, wx, wy, wrx + 0.026, wry + 0.024)]
    made.append(ring_mesh('Kusak', kp, M['kusak'], seg=48, uv_scale=(1, 1)))
    nx, ny, nrx, nry = cross_section(bme, neck_z - 0.02, neck_z + 0.01, xlim=0.12)

    for ob in made:
        ob['kiyafet'] = True
        transfer_weights(ob, bme, groups_of)
    hide_covered(body, B)
    bpy.data.meshes.remove(bme)
    return {o.name: len(o.data.vertices) for o in made}


# =================================================================== yaşlılar için uzun sakal (oyunda isteğe bağlı)
def elder_beard(tex=512):
    """Çene, yanak altı, üst dudak ve boyun önünü örten dolgun sakal ('SakalUzun').
    Şekli dokunun saydamlığında: kenarlar kıl kıl yumuşak biter (oyunda alphaTest). Rengi açık gri;
    oyun NPC'ye göre boyar ve yalnız sakallı NPC'lerde gösterir."""
    old = bpy.data.objects.get('SakalUzun')
    if old:
        bpy.data.objects.remove(old, do_unlink=True)
    rig0 = bpy.data.objects['Iskelet']           # dinlenme pozunda ölç (animasyon açıkken gövde kayar)
    if rig0.animation_data:
        rig0.animation_data.action = None
    for pbn in rig0.pose.bones:
        pbn.rotation_quaternion = Quaternion(); pbn.location = Vector()
    bpy.context.view_layer.update()
    b0 = bpy.data.objects['Govde']
    gz = b0.modifiers.get('Gizle')
    if gz:
        gz.show_viewport = False
    body, bme = body_eval()
    if gz:
        gz.show_viewport = True
    deform = {b.name for b in rig0.data.bones if b.use_deform}
    groups_of = {g.index: g.name for g in body.vertex_groups if g.name in deform}
    B = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in rig0.data.bones}
    neck_z = B['neck_01'][0].z
    hc = (B['head'][0] + B['head'][1]) / 2
    lips_idx = next(g.index for g in body.vertex_groups if g.name == 'lips')
    lp = [v.co for v in bme.vertices if any(g.group == lips_idx and g.weight > 0.5 for g in v.groups)]
    lz0, lz1 = min(p.z for p in lp), max(p.z for p in lp)
    RAD = 0.085

    def ang(co):
        return math.atan2(co.x, hc.y - co.y)          # 0 = yüzün önü (−Y), ± yanlar
    a_m = max(abs(ang(p)) for p in lp)                 # ağız köşesi açısı
    Z0, Z1 = neck_z - 0.08, lz1 + 0.10                 # doku düşey aralığı
    A1 = 1.6

    def field(a, z):
        """İşaretli uzaklık (m), içeride pozitif. a ve z numpy dizisi ya da sayı olabilir."""
        aa = np.abs(a)
        # üst sınır: favoriden (kulak önü) ağız köşesine inen yanak çizgisi, ortada bıyık
        t = np.clip((aa - (a_m + 0.12)) / (1.3 - a_m - 0.12), 0, 1)
        top_cheek = (lz1 + 0.014) + t * 0.07
        top = np.where(aa < a_m + 0.12, lz1 + 0.016 + 0.004 * np.clip(aa / a_m, 0, 1), top_cheek)
        d_top = top - z
        d_bot = z - (neck_z - 0.045 + 0.075 * np.clip((aa - 0.6) / 0.7, 0, 1))   # önde boğaza iner, yanda çene hattı
        d_side = (1.38 - aa) * RAD
        # dudaklar açık (alt dudağın altı kısa bırakılır)
        lip_in = np.minimum(np.minimum(z - (lz0 + 0.002), (lz1 - 0.002) - z), (a_m - 0.03 - aa) * RAD)
        d = np.minimum(np.minimum(d_top, d_bot), d_side)
        return np.minimum(d, -lip_in)

    def uv(co):
        return ((ang(co) / A1) * 0.5 + 0.5, (co.z - Z0) / (Z1 - Z0))

    def keep(c, g):
        if g not in ('head', 'neck_01') or c.y > hc.y + 0.02:
            return False
        return float(field(ang(c), c.z)) > -0.012

    def off(co, n):
        d = float(field(ang(co), co.z))
        full = smooth((lz0 - 0.01 - co.z) / 0.05)
        down = max(0.0, -n.z)                          # çene altı: aşağı bakan yüzler daha çok şişer
        return 0.0012 + 0.004 * smooth(d / 0.008) + (0.016 + 0.03 * down) * full * smooth(d / 0.02)

    # doku: açık gri kıllar, saydamlık = sakalın şekli (kenarda kıl uçları)
    S = tex
    vv, uu = np.mgrid[0:S, 0:S] / S
    a = (uu - 0.5) * 2 * A1
    z = Z0 + vv * (Z1 - Z0)
    strands = _noise(S, 96, 51)[:, :]                  # yatayda hızlı değişen
    rng = np.random.default_rng(7)
    col_noise = rng.random(S)[None, :]                 # her sütun bir kıl demeti
    hair = 0.55 + 0.45 * (0.6 * col_noise + 0.4 * strands)
    d = field(a, z)
    edge = d + 0.006 * (col_noise - 0.5) + 0.004 * (strands - 0.5)
    alpha = np.clip(edge / 0.004 + 0.5, 0, 1)
    old = bpy.data.images.get('sakal_uzun')
    if old:
        bpy.data.images.remove(old)
    im = bpy.data.images.new('sakal_uzun', S, S, alpha=True)
    px = np.ones((S, S, 4), dtype=np.float32)
    base = np.array([0.66, 0.64, 0.6])
    px[..., :3] = np.clip(base[None, None, :] * hair[..., None], 0, 1)
    px[..., 3] = alpha
    im.pixels.foreach_set(px.ravel())
    im.pack()
    mat = bpy.data.materials.get('SakalUzun') or bpy.data.materials.new('SakalUzun')
    mat.use_nodes = True
    nt = mat.node_tree; nt.nodes.clear()
    out = nt.nodes.new('ShaderNodeOutputMaterial'); bs = nt.nodes.new('ShaderNodeBsdfPrincipled')
    tx = nt.nodes.new('ShaderNodeTexImage'); tx.image = im
    nt.links.new(tx.outputs['Color'], bs.inputs['Base Color'])
    nt.links.new(tx.outputs['Alpha'], bs.inputs['Alpha'])
    bs.inputs['Roughness'].default_value = 0.95
    nt.links.new(bs.outputs['BSDF'], out.inputs['Surface'])

    ob = shell('SakalUzun', bme, groups_of, keep, off, mat, uv)
    for v in ob.data.vertices:                          # çene altında sakal aşağı sarksın
        dd = float(field(ang(v.co), v.co.z))
        f = smooth((lz0 - 0.02 - v.co.z) / 0.06) * smooth(dd / 0.02) * (1 - smooth((abs(v.co.x) - 0.03) / 0.05))
        v.co.z -= 0.045 * f
        v.co.y -= 0.02 * f
    for p in ob.data.polygons:
        p.use_smooth = True
    ob['kiyafet'] = True
    transfer_weights(ob, bme, groups_of)
    bpy.data.meshes.remove(bme)
    return len(ob.data.vertices)


# =================================================================== sakal ve bıyık: cilt dokusuna pişirme
def beard_bake(res=2048, with_beard=True, tint_rgb=(0.9, 0.74, 0.62)):
    """Gövdenin değerlendirilmiş kopyasına yumuşak bir sakal/bıyık maskesi (köşe rengi) yazar,
    cilt dokusunu bu maskeyle koyulaştırıp yeni bir dokuya pişirir ve gövdeye takar."""
    body = bpy.data.objects['Govde']
    rig = bpy.data.objects['Iskelet']
    B = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in rig.data.bones}
    neck_z = B['neck_01'][0].z
    hc = (B['head'][0] + B['head'][1]) / 2
    _, bme = body_eval()
    lips_idx = next(g.index for g in body.vertex_groups if g.name == 'lips')
    lp = [v.co for v in bme.vertices if any(g.group == lips_idx and g.weight > 0.5 for g in v.groups)]
    lz0, lz1 = min(p.z for p in lp), max(p.z for p in lp)
    ly = min(p.y for p in lp)
    lx = max(abs(p.x) for p in lp)

    def ss(e0, e1, x):
        t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
        return t * t * (3 - 2 * t)

    def mask(c):
        if not with_beard:
            return 0.0, 0.0
        front = 1 - ss(hc.y + 0.0, hc.y + 0.035, c.y)
        if front <= 0:
            return 0.0, 0.0
        ax = abs(c.x)
        # bıyık: üst dudağın hemen üstü, yanlarda aşağı sarkar
        topm = lz1 + 0.017 - 0.006 * ss(0.0, lx + 0.02, ax)          # ortada kalın, uçlara doğru incelir
        m = ss(lz1 - 0.005, lz1 + 0.0, c.z) * (1 - ss(topm - 0.003, topm + 0.003, c.z)) * (1 - ss(lx + 0.014, lx + 0.02, ax))
        droop = ss(lx - 0.002, lx + 0.003, ax) * (1 - ss(lx + 0.014, lx + 0.02, ax)) * ss(lz0 - 0.015, lz0 - 0.008, c.z) * (1 - ss(lz1 - 0.001, lz1 + 0.004, c.z))
        must = max(m, droop) * (1 - ss(ly + 0.03, ly + 0.05, c.y))
        # kısa sakal: çene, çene altı, yanaklar (elmacık altına kadar)
        top = lz1 + 0.012 + 0.03 * ss(lx, lx + 0.05, ax)
        beard = (1 - ss(top - 0.008, top + 0.006, c.z)) * ss(neck_z - 0.03, neck_z + 0.0, c.z)
        lips = ss(lz0 - 0.006, lz0 - 0.002, c.z) * (1 - ss(lz1 - 0.002, lz1 + 0.002, c.z)) * (1 - ss(lx - 0.004, lx + 0.003, ax))
        beard *= (1 - lips) * front
        return min(1.0, must * front), beard

    tmp = _link_obj('BakeGovde', bme, body.data.materials[0])
    ca = bme.color_attributes.new('maske', 'FLOAT_COLOR', 'POINT')
    for v in bme.vertices:
        a, b = mask(v.co)
        ca.data[v.index].color = (a, b, 0, 1)
    # kaynak cilt dokusu
    skin_mat = body.data.materials[0]
    src = next(n.image for n in skin_mat.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image and 'diffuse' in n.image.name.lower()) \
        if any(n.type == 'TEX_IMAGE' and n.image and 'diffuse' in n.image.name.lower() for n in skin_mat.node_tree.nodes) \
        else next(n.image for n in skin_mat.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image)
    out_img = bpy.data.images.get('ten_sakal') or bpy.data.images.new('ten_sakal', res, res)
    bm_mat = bpy.data.materials.new('SakalBake')
    bm_mat.use_nodes = True
    nt = bm_mat.node_tree
    nt.nodes.clear()
    o = nt.nodes.new('ShaderNodeOutputMaterial')
    em = nt.nodes.new('ShaderNodeEmission')
    tx = nt.nodes.new('ShaderNodeTexImage'); tx.image = src
    at = nt.nodes.new('ShaderNodeAttribute'); at.attribute_name = 'maske'
    sep = nt.nodes.new('ShaderNodeSeparateColor')
    nz = nt.nodes.new('ShaderNodeTexNoise'); nz.inputs['Scale'].default_value = 900.0; nz.inputs['Detail'].default_value = 2.0
    # stubble = maske * (0.55 + 0.45 * gürültü)
    mul1 = nt.nodes.new('ShaderNodeMath'); mul1.operation = 'MULTIPLY_ADD'; mul1.inputs[1].default_value = 0.6; mul1.inputs[2].default_value = 0.45
    mulb = nt.nodes.new('ShaderNodeMath'); mulb.operation = 'MULTIPLY'
    mulb2 = nt.nodes.new('ShaderNodeMath'); mulb2.operation = 'MULTIPLY'; mulb2.inputs[1].default_value = 1.0
    mx1 = nt.nodes.new('ShaderNodeMix'); mx1.data_type = 'RGBA'; mx1.blend_type = 'MULTIPLY'
    mx1.inputs['B'].default_value = (0.11, 0.085, 0.075, 1)
    mx2 = nt.nodes.new('ShaderNodeMix'); mx2.data_type = 'RGBA'; mx2.blend_type = 'MIX'
    mx2.inputs['B'].default_value = (0.018, 0.012, 0.009, 1)
    target = nt.nodes.new('ShaderNodeTexImage'); target.image = out_img
    L = nt.links.new
    RC = lambda node: next(o for o in node.outputs if o.identifier == 'Result_Color')
    L(at.outputs['Color'], sep.inputs['Color'])
    L(nz.outputs['Fac'], mul1.inputs[0])
    L(sep.outputs['Green'], mulb.inputs[0]); L(mul1.outputs[0], mulb.inputs[1])
    L(mulb.outputs[0], mulb2.inputs[0])
    tint = nt.nodes.new('ShaderNodeMix'); tint.data_type = 'RGBA'; tint.blend_type = 'MULTIPLY'
    tint.inputs['Factor'].default_value = 1.0; tint.inputs['B'].default_value = (*tint_rgb, 1)   # esmer ten
    L(tx.outputs['Color'], tint.inputs['A'])
    L(mulb2.outputs[0], mx1.inputs['Factor']); L(RC(tint), mx1.inputs['A'])
    L(sep.outputs['Red'], mx2.inputs['Factor']); L(RC(mx1), mx2.inputs['A'])
    L(RC(mx2), em.inputs['Color'])
    L(em.outputs['Emission'], o.inputs['Surface'])
    nt.nodes.active = target
    tmp.data.materials.clear(); tmp.data.materials.append(bm_mat)
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 4
    sc.render.bake.target = 'IMAGE_TEXTURES'; sc.render.bake.margin = 8
    for ob in bpy.context.view_layer.objects:
        ob.select_set(False)
    tmp.select_set(True)
    bpy.context.view_layer.objects.active = tmp
    bpy.ops.object.bake(type='EMIT')
    out_img.pack()
    # gövdenin cilt dokusunu değiştir
    for n in skin_mat.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image == src:
            n.image = out_img
    bpy.data.objects.remove(tmp, do_unlink=True)
    bpy.data.materials.remove(bm_mat)
    return {'src': src.name, 'size': list(src.size), 'lips_z': (round(lz0, 3), round(lz1, 3)), 'lx': round(lx, 3)}


# =================================================================== animasyon (game_engine iskeleti)
# Oturma pozu ayarları (sayısal ölçümle bulundu; bkz. sit_check)
ARM_OUT = 0.0     # kolları gövdeden biraz açar (geniş etekli kadın modelinde eller eteğe girmesin)
SIT = dict(back=0.08, drop=-0.44, lean=0.18, lean2=0.1, thigh=1.45, spread=0.22, knee=1.5, foot=0.05,
           aside=0.0, aswing=0.25, abend=1.2, sip_side=0.2, sip_swing=1.3, sip_bend=1.9, sip_in=0.5)


def animate(fps=30, only=None, sit_frames=240):
    """Dönüşler dünya eksenleriyle tanımlanır ve kemiğin kendi dinlenme eksenine çevrilir; böylece
    kemiklerin 'roll' açısından bağımsız, doğru yönde hareket eder. Karakter -Y'ye bakar."""
    rig = bpy.data.objects['Iskelet']
    sc = bpy.context.scene
    sc.render.fps = fps
    pb = rig.pose.bones
    for p in pb:
        p.rotation_mode = 'QUATERNION'
    if not rig.animation_data:
        rig.animation_data_create()
    for a in list(bpy.data.actions):
        if a.name in ('Idle', 'Walk', 'Run', 'Jump', 'Sit') and (only is None or a.name in only):
            bpy.data.actions.remove(a)
    R = {b.name: b.matrix_local.to_3x3() for b in rig.data.bones}
    bones_rest = {b.name: b.head_local.copy() for b in rig.data.bones}
    down = {b.name: (b.tail_local - b.head_local).z < 0 for b in rig.data.bones}
    X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
    rot = {}
    loc = {}

    def q(name, axis, ang):
        ax = (R[name].transposed() @ axis).normalized()
        rot[name] = rot.get(name, Quaternion()) @ Quaternion(ax, ang)

    def F(name, ang):          # öne (−Y) salınım: kemiğin ucu öne gider
        q(name, X, ang if not down[name] else -ang)

    def SIDE(name, ang):       # sol taraf için gövdeye yaklaştırma (+), sağ için ayna
        q(name, Y, ang if name.endswith('_l') else -ang)

    def TW(name, ang):         # dikey eksende burulma
        q(name, Z, ang)

    def bob(dz):
        ax = R['pelvis'].transposed() @ Z
        loc['pelvis'] = ax * dz

    # Kolun doğal duruşu: sayısal aramayla bulundu (el uyluğun yanında, parmaklar aşağı, başparmak önde).
    ARM_A, ARM_B, ARM_C, ARM_D, ARM_E, ARM_F = 0.588, 0.002, -0.971, -0.934, 0.292, 0.548
    KN = {sd: (bones_rest['index_01_' + sd] - bones_rest['pinky_01_' + sd]).normalized() for sd in ('l', 'r')}
    CURL_SIGN = {'l': -1.0, 'r': 1.0}

    def curl(sd, k=1.0):
        for f in ('index', 'middle', 'ring', 'pinky'):
            extra = {'index': 0.0, 'middle': 0.05, 'ring': 0.1, 'pinky': 0.15}[f]
            for jn, ang in (('01', 0.28), ('02', 0.42), ('03', 0.3)):
                q(f'{f}_{jn}_{sd}', KN[sd], CURL_SIGN[sd] * (ang + extra) * k)
        q('thumb_02_' + sd, KN[sd], CURL_SIGN[sd] * 0.15 * k)

    # Doğal duruştaki kol kemiklerinin dünya yönelimi (ileri kinematik) → salınım eksenleri bu çerçevede.
    REST4 = {b.name: b.matrix_local.copy() for b in rig.data.bones}
    BONES = rig.data.bones

    def fk(local):
        M = {}

        def get(n):
            if n in M:
                return M[n]
            b = BONES[n]
            L = (local.get(n) or Quaternion()).to_matrix().to_4x4()
            M[n] = (get(b.parent.name) @ (REST4[b.parent.name].inverted() @ REST4[n]) @ L) if b.parent else REST4[n] @ L
            return M[n]
        return get

    def qx(name, ang):
        return Quaternion((R[name].transposed() @ X).normalized(), -ang if down[name] else ang)

    NEUTRAL, HINGE = {}, {}
    for sd in ('l', 'r'):
        sg = 1 if sd == 'l' else -1
        ua, la, ha = 'upperarm_' + sd, 'lowerarm_' + sd, 'hand_' + sd
        nq = {ua: Quaternion((R[ua].transposed() @ Y).normalized(), ARM_A * sg) @ qx(ua, ARM_B),
              la: qx(la, ARM_C) @ Quaternion((0, 1, 0), ARM_D * sg),
              ha: qx(ha, ARM_E) @ Quaternion((0, 1, 0), ARM_F * sg)}
        NEUTRAL.update(nq)
        g = fk(nq)
        for n in (ua, la):
            ax = (g(n).to_3x3().normalized().inverted() @ X).normalized()   # dünya X'i (yanal) kemiğin yerel çerçevesinde
            t0 = g(n) @ Vector((0, BONES[n].length, 0))
            g2 = fk({**nq, n: nq[n] @ Quaternion(ax, 0.1)})
            t1 = g2(n) @ Vector((0, BONES[n].length, 0))
            HINGE[n] = (ax, 1.0 if t1.y < t0.y else -1.0)   # pozitif açı = öne

    def arm(sd, side=0.0, swing=0.0, bend=0.0, k_curl=1.0):
        ua, la, ha = 'upperarm_' + sd, 'lowerarm_' + sd, 'hand_' + sd
        sg = 1 if sd == 'l' else -1
        a_ax, a_sg = HINGE[ua]
        b_ax, b_sg = HINGE[la]
        rot[ua] = NEUTRAL[ua] @ Quaternion(a_ax, a_sg * swing)
        if side:
            rot[ua] = Quaternion((R[ua].transposed() @ Y).normalized(), -side * sg) @ rot[ua]
        rot[la] = NEUTRAL[la] @ Quaternion(b_ax, b_sg * bend)
        rot[ha] = NEUTRAL[ha].copy()
        curl(sd, k_curl)

    def key(frame):
        for p in pb:
            p.rotation_quaternion = rot.get(p.name, Quaternion())
            p.location = loc.get(p.name, Vector())
            p.keyframe_insert('rotation_quaternion', frame=frame)
            p.keyframe_insert('location', frame=frame)

    def make(name, frames, pose):
        act = bpy.data.actions.new(name)
        act.use_fake_user = True
        rig.animation_data.action = act
        for f in range(frames + 1):
            rot.clear(); loc.clear()
            pose(f / frames)
            key(f + 1)
        return act

    T = 2 * math.pi

    def legs_cycle(t, amp_thigh, knee_amp, knee_base, foot_amp, lean=0.0):
        for s, o in (('l', 0.0), ('r', math.pi)):
            tt = t + o
            F('thigh_' + s, amp_thigh * math.sin(tt) + lean)
            k = knee_base + knee_amp * max(0.0, math.cos(tt)) ** 1.3
            F('calf_' + s, -k)
            F('foot_' + s, 0.6 * k * 0.5 - 0.18 * math.sin(tt) - lean * 0.5)

    def walk(p):
        t = T * p
        legs_cycle(t, 0.42, 0.95, 0.06, 0.2)
        for s, o in (('l', math.pi), ('r', 0.0)):
            sw = math.sin(t + o)
            arm(s, side=0.02 + ARM_OUT, swing=0.28 * sw, bend=0.12 + 0.18 * max(0.0, sw))
        bob(0.022 * math.cos(2 * t) - 0.008)
        TW('pelvis', 0.08 * math.sin(t))
        TW('spine_02', -0.05 * math.sin(t))
        TW('spine_03', -0.06 * math.sin(t))
        F('spine_01', 0.03)
        F('head', -0.03)

    def run(p):
        t = T * p
        legs_cycle(t, 0.78, 1.55, 0.2, 0.3, lean=0.12)
        for s, o in (('l', math.pi), ('r', 0.0)):
            sw = math.sin(t + o)
            arm(s, side=0.08 + ARM_OUT, swing=0.7 * sw + 0.12, bend=1.25 + 0.2 * sw, k_curl=1.6)
        bob(0.05 * math.cos(2 * t) - 0.05)
        TW('pelvis', 0.14 * math.sin(t))
        TW('spine_03', -0.14 * math.sin(t))
        F('spine_01', 0.12)
        F('spine_02', 0.06)
        F('head', -0.14)

    def idle(p):
        t = T * p
        b = math.sin(t)
        F('spine_02', 0.012 * b)
        F('spine_03', 0.015 * b)
        F('head', -0.015 * b)
        TW('head', 0.08 * math.sin(t + 1.3))
        for s in ('l', 'r'):
            arm(s, side=ARM_OUT, swing=0.03 + 0.012 * b, bend=0.12 + 0.02 * b)
            F('thigh_' + s, 0.02)
            F('calf_' + s, -0.04)
            F('foot_' + s, 0.02)
        bob(-0.004 * (1 - b))

    def jump(p):
        b = 0.04 * math.sin(T * p)
        arm('l', side=0.45, swing=0.7 + b, bend=0.6, k_curl=1.3)
        arm('r', side=0.35, swing=0.45 - b, bend=0.8, k_curl=1.3)
        F('thigh_l', 1.0 + b)
        F('calf_l', -1.35)
        F('foot_l', 0.4)
        F('thigh_r', 0.2 - b)
        F('calf_r', -0.75)
        F('foot_r', 0.3)
        F('spine_01', 0.14)
        F('head', -0.12)

    def sit(p):
        # Alçak tabureye oturma (oturak ~0.42 m): kalça geri ve aşağı, uyluk öne, baldır dik, eller dizde.
        # Döngünün ortasında sağ el çay bardağını ağza götürür; sürekli hafif nefes.
        S = SIT
        t = T * p
        b = math.sin(t * 2)
        ax = R['pelvis'].transposed()
        loc['pelvis'] = ax @ Vector((0, S['back'], S['drop'] + 0.004 * b))
        F('spine_01', S['lean'] + 0.01 * b)
        F('spine_02', S['lean2'] + 0.012 * b)
        F('spine_03', 0.03 + 0.01 * b)
        F('neck_01', -0.12)
        F('head', -S['lean'] - 0.02 * b)
        TW('head', 0.18 * math.sin(t + 0.8))
        for s in ('l', 'r'):
            F('thigh_' + s, S['thigh'])
            SIDE('thigh_' + s, -S['spread'])
            F('calf_' + s, -S['knee'])
            F('foot_' + s, S['foot'])
        sip = smooth((p - 0.5) / 0.08) * (1 - smooth((p - 0.72) / 0.08))
        arm('l', side=S['aside'], swing=S['aswing'] + 0.01 * b, bend=S['abend'], k_curl=1.2)
        arm('r', side=S['aside'] + S['sip_side'] * sip, swing=S['aswing'] + (S['sip_swing'] - S['aswing']) * sip,
            bend=S['abend'] + (S['sip_bend'] - S['abend']) * sip, k_curl=1.5)
        if sip > 0:
            q('upperarm_r', Z, S['sip_in'] * sip)
            F('head', -0.12 * sip)

    plan = [('Idle', 90, idle), ('Walk', 30, walk), ('Run', 20, run), ('Jump', 15, jump), ('Sit', sit_frames, sit)]
    acts = [make(n, fr, fn) for n, fr, fn in plan if only is None or n in only]
    rot.clear(); loc.clear()
    rig.animation_data.action = acts[0]
    return [(a.name, tuple(a.frame_range)) for a in acts]


def sit_check(frame=1):
    """Sit klibinde kemik uçlarının dünya konumları (ayarlamak için)."""
    pose_preview('Sit', frame)
    bpy.context.view_layer.update()
    rig = bpy.data.objects['Iskelet']
    out = {}
    for n in ('pelvis', 'thigh_l', 'calf_l', 'foot_l', 'ball_l', 'hand_l', 'hand_r', 'head'):
        pb = rig.pose.bones[n]
        out[n] = [round(x, 3) for x in (rig.matrix_world @ pb.head)]
    out['knee_l'] = out.pop('calf_l')
    return out


def pose_preview(action, frame):
    rig = bpy.data.objects['Iskelet']
    rig.animation_data.action = bpy.data.actions[action]
    bpy.context.scene.frame_set(frame)


def export(path, tex_size=1024):
    rig = bpy.data.objects['Iskelet']
    rig.animation_data.action = None
    for p in rig.pose.bones:
        p.rotation_quaternion = Quaternion()
        p.location = Vector()
    # büyük dokuları küçült (GLB boyutu)
    for im in bpy.data.images:
        if im.size[0] > tex_size and im.users:
            im.scale(tex_size, tex_size)
    objs = [o for o in collection().all_objects if o.type in ('MESH', 'ARMATURE')]
    for o in bpy.context.view_layer.objects:
        o.select_set(o in objs)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.gltf(filepath=path, export_format='GLB', use_selection=True,
                              export_animation_mode='ACTIONS', export_anim_single_armature=True,
                              export_skins=True, export_morph=False, export_apply=True,
                              export_image_format='JPEG', export_jpeg_quality=85,
                              export_cameras=False, export_lights=False,
                              export_draco_mesh_compression_enable=True, export_yup=True)
    return os.path.getsize(path)
