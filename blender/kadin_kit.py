"""Mezopotamya · kadın karakter (Blender 5.x + MPFB 2.0.18, CC0 MakeHuman varlıkları).

Adımlar (boş bir sahnede; insan_kit ile aynı ad düzeni: Govde, Iskelet, koleksiyon Insan):
    import kadin_kit as k
    k.human()        # kadın gövdesi + yüz, cilt, göz, kaş, kirpik, oyun iskeleti (game_engine)
    k.clothes()      # uzun entari (üst + etek), kuşak, yazma (başörtüsü + örtü), pabuç
    k.skin()         # cildi hafif esmerleştirir (sakalsız)
    k.animate()      # Idle, Walk, Run, Jump, Sit (insan_kit ile aynı klipler)
    k.export(path)

Oyunda renklendirilen malzemeler: Entari (elbise), Yazma (başörtüsü). Kemik ve klip adları erkekle aynı.
"""
import bpy, bmesh, math, os
import numpy as np
from mathutils import Vector
import insan_kit as h
from insan_kit import (_svc, _img, _fbm, _noise, _mat, collection, clear_scene, body_eval, shell, ring_mesh,
                       boots, cross_section, transfer_weights, smooth, hide_covered, DATA)


def human():
    clear_scene()
    HS = _svc()
    macro = {
        'gender': 0.0, 'age': 0.5, 'muscle': 0.45, 'weight': 0.55, 'proportions': 0.7,
        'height': 0.42, 'cupsize': 0.5, 'firmness': 0.5,
        'race': {'caucasian': 0.72, 'asian': 0.08, 'african': 0.2},
    }
    body = HS.create_human(mask_helpers=True, detailed_helpers=True, extra_vertex_groups=True,
                           feet_on_ground=True, scale=0.1, macro_detail_dict=macro)
    body.name = 'Govde'
    HS.set_character_skin(os.path.join(DATA, 'skins/middleage_caucasian_female/middleage_caucasian_female.mhmat'),
                          body, skin_type='GAMEENGINE', material_instances=False)
    rig = HS.add_builtin_rig(body, 'game_engine', import_weights=True)
    rig.name = 'Iskelet'
    for kind, f in (('Eyes', 'eyes/high-poly/high-poly.mhclo'),
                    ('Eyebrows', 'eyebrows/eyebrow001/eyebrow001.mhclo'),
                    ('Eyelashes', 'eyelashes/eyelashes01/eyelashes01.mhclo')):
        p = os.path.join(DATA, f)
        if os.path.exists(p):
            HS.add_mhclo_asset(p, body, asset_type=kind, subdiv_levels=0, material_type='GAMEENGINE')
    objs = [o for o in bpy.data.objects if o.type in ('MESH', 'ARMATURE')]
    for o in objs:
        for c in list(o.users_collection):
            c.objects.unlink(o)
        collection().objects.link(o)
    return {o.name: (o.type, len(o.data.vertices) if o.type == 'MESH' else len(o.data.bones)) for o in objs}


def materials():
    S = 512

    def entari_fn(u, v):
        # açık zemin üstünde küçük çiçek deseni: oyunda NPC rengiyle boyanır
        k = 14.0
        cu = ((u * k) % 1) - 0.5
        cv = ((v * k + 0.5 * (np.floor(u * k) % 2)) % 1) - 0.5
        r = np.sqrt(cu * cu + cv * cv)
        petal = np.clip((0.22 + 0.06 * np.cos(np.arctan2(cv, cu) * 5) - r) / 0.03, 0, 1)
        eye = np.clip((0.06 - r) / 0.02, 0, 1)
        weave = 0.95 + 0.05 * np.sin(u * S * 2.1) * np.sin(v * S * 2.1)
        base = np.array([0.78, 0.76, 0.72])[None, None, :] * (0.9 + 0.2 * _fbm(S, 61))[..., None] * weave[..., None]
        flower = base * (1 - 0.45 * petal[..., None]) + np.array([0.9, 0.75, 0.35])[None, None, :] * eye[..., None] * 0.6
        return flower

    def yazma_fn(u, v):
        # yazma: beyaz zemin, ince çiçek dalları ve kenarda oya sırası
        k = 10.0
        cu = ((u * k) % 1) - 0.5
        cv = ((v * k) % 1) - 0.5
        r = np.sqrt(cu * cu + cv * cv)
        bud = np.clip((0.16 + 0.05 * np.cos(np.arctan2(cv, cu) * 6) - r) / 0.03, 0, 1)
        vine = np.clip((0.025 - np.abs(np.sin((u + 0.3 * np.sin(v * 25)) * 40) * 0.05)) / 0.01, 0, 1) * 0.4
        d = np.clip(bud + vine, 0, 1)
        base = np.array([0.86, 0.84, 0.8])[None, None, :] * (0.92 + 0.16 * _fbm(S, 71))[..., None]
        return base * (1 - 0.55 * d[..., None])

    def kusak_fn(u, v):
        band = (v * 8).astype(int) % 2
        base = np.where(band[..., None] == 0, np.array([0.45, 0.3, 0.06]), np.array([0.2, 0.03, 0.03]))
        return base * (0.85 + 0.3 * _fbm(S, 5))[..., None]
    deri = _img('pabuc', S, lambda u, v: (np.array([0.07, 0.03, 0.02])[None, None, :]
                                          * (0.6 + 0.8 * _fbm(S, 9))[..., None]))
    return {
        'entari': _mat('Entari', rough=0.85, img=_img('entari', S, entari_fn)),
        'yazma': _mat('Yazma', rough=0.9, img=_img('yazma', S, yazma_fn)),
        'kusak': _mat('Kusak', rough=0.85, img=_img('kusak_k', S, kusak_fn)),
        'pabuc': _mat('Cizme', rough=0.55, img=deri),
    }


def arc_rings(name, profile, mat, seg=48, uv_scale=(4, 1)):
    """Halka profili, her halkada önde ayrı bir açıklık: (z, cx, cy, rx, ry, boşluk_yarı_açısı).
    Açı 0 = +X, −π/2 = ön (−Y). Başörtüsünde yüz açıklığı aşağı indikçe daralır."""
    bm = bmesh.new()
    rings = []
    for (z, cx, cy, rx, ry, gap) in profile:
        a0, a1 = -math.pi / 2 + gap, 1.5 * math.pi - gap
        rings.append([bm.verts.new((cx + math.cos(a0 + (a1 - a0) * i / seg) * rx,
                                    cy + math.sin(a0 + (a1 - a0) * i / seg) * ry, z)) for i in range(seg + 1)])
    uvl = bm.loops.layers.uv.new('UVMap')
    n = len(profile)
    for kk in range(n - 1):
        for i in range(seg):
            f = bm.faces.new((rings[kk][i], rings[kk + 1][i], rings[kk + 1][i + 1], rings[kk][i + 1]))
            for l, (a, b) in zip(f.loops, ((i, kk), (i, kk + 1), (i + 1, kk + 1), (i + 1, kk))):
                l[uvl].uv = (a / seg * uv_scale[0], 1 - b / (n - 1) * uv_scale[1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = h._link_obj(name, me, mat)
    sd = ob.modifiers.new('sub', 'SUBSURF'); sd.levels = 1
    so = ob.modifiers.new('k', 'SOLIDIFY'); so.thickness = 0.005; so.offset = -1
    dg = bpy.context.evaluated_depsgraph_get()
    new = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    ob.modifiers.clear(); old = ob.data; ob.data = new; bpy.data.meshes.remove(old)
    return ob


def _blend_to_pelvis(ob, k_of_z):
    """Etek ağırlıkları: üstte leğene, aşağı indikçe bacaklara daha çok uyar."""
    pel = ob.vertex_groups.get('pelvis') or ob.vertex_groups.new(name='pelvis')
    gi = {g.index: g for g in ob.vertex_groups}
    for v in ob.data.vertices:
        k = k_of_z(v.co.z)
        ws = {g.group: g.weight for g in v.groups}
        for gidx, w in ws.items():
            gi[gidx].add([v.index], w * k, 'REPLACE')
        pel.add([v.index], ws.get(pel.index, 0) * k + (1 - k), 'REPLACE')


def clothes():
    b0 = bpy.data.objects['Govde']
    if b0.modifiers.get('Gizle'):
        b0.modifiers.remove(b0.modifiers['Gizle'])
    body, bme = body_eval()
    rig = bpy.data.objects['Iskelet']
    deform = {b.name for b in rig.data.bones if b.use_deform}
    groups_of = {g.index: g.name for g in body.vertex_groups if g.name in deform}
    M = materials()
    for o in [o for o in bpy.data.objects if o.get('kiyafet')]:
        bpy.data.objects.remove(o, do_unlink=True)

    B = {b.name: (b.head_local.copy(), b.tail_local.copy()) for b in rig.data.bones}
    hip_z = B['pelvis'][0].z
    knee_z = B['calf_l'][0].z
    ankle_z = B['foot_l'][0].z
    neck_z = B['neck_01'][0].z
    head_z = B['head'][0].z
    wrist_l = B['hand_l'][0]
    torso = {'pelvis', 'spine_01', 'spine_02', 'spine_03', 'clavicle_l', 'clavicle_r', 'upperarm_l', 'upperarm_r',
             'lowerarm_l', 'lowerarm_r', 'neck_01'}
    made, skirt = [], []

    # --- entari üstü: gövde ve uzun kollar, bilekte hafif genişler
    def keep_ust(c, g):
        if g not in torso:
            return False
        if g == 'neck_01' and c.z > neck_z + 0.03:
            return False
        if g == 'pelvis' and c.z < hip_z - 0.1:
            return False
        return True

    def off_ust(co, n):
        arm = abs(co.x) > 0.18 and co.z < 1.4
        cuff = 0.0
        if arm:
            d = (co - wrist_l).length if co.x > 0 else (co - Vector((-wrist_l.x, wrist_l.y, wrist_l.z))).length
            cuff = 0.018 * (1 - smooth(d / 0.22))
        return 0.012 + (0.008 if arm else 0.0) + cuff
    def uv_ust(co):
        if abs(co.x) > 0.17:                # kol: kolun çevresi y, boyu x+z yönünde (yatay çizgi kalmasın)
            return (co.y * 4 + 0.5, (abs(co.x) - co.z) * 2.2)
        return (math.atan2(co.x, co.y) / (2 * math.pi) * 3 + 0.5, co.z * 3)
    made.append(shell('Entari', bme, groups_of, keep_ust, off_ust, M['entari'], uv_ust))

    # --- entari eteği: belden ayak bileğine, kloş
    cx, cy, rx, ry = cross_section(bme, hip_z - 0.06, hip_z + 0.0, xlim=0.3)
    hx, hy, hrx, hry = cross_section(bme, hip_z - 0.16, hip_z - 0.1, xlim=0.3)
    kx, ky, krx, kry = cross_section(bme, knee_z + 0.05, knee_z + 0.15)
    top, bot = hip_z + 0.06, ankle_z + 0.02
    prof = []
    for i in range(13):
        t = i / 12
        z = top + (bot - top) * t
        rxx = max(rx, hrx) + 0.025 + 0.02 * smooth(t / 0.25) + 0.13 * smooth((t - 0.15) / 0.85)
        ryy = max(ry, hry) + 0.03 + 0.02 * smooth(t / 0.25) + 0.12 * smooth((t - 0.15) / 0.85)
        if t < 0.12:     # bel: gövdeye otursun
            rxx = rx + 0.02 + (max(rx, hrx) + 0.045 - rx - 0.02) * smooth(t / 0.12)
            ryy = ry + 0.02 + (max(ry, hry) + 0.05 - ry - 0.02) * smooth(t / 0.12)
        prof.append((z, cx, cy + 0.01 * t, rxx, ryy))
    et = ring_mesh('EntariEtek', prof, M['entari'], seg=56, uv_scale=(5, 2.5))
    # etekte hafif dalga (kumaş kıvrımı)
    for v in et.data.vertices:
        t = (top - v.co.z) / (top - bot)
        a = math.atan2(v.co.y - cy, v.co.x - cx)
        w = 1 + 0.035 * smooth((t - 0.2) / 0.8) * math.sin(a * 11)
        v.co.x = cx + (v.co.x - cx) * w
        v.co.y = cy + (v.co.y - cy) * w
    made.append(et); skirt.append(et)

    # --- kuşak
    wx, wy, wrx, wry = cross_section(bme, hip_z + 0.08, hip_z + 0.14, xlim=0.3)
    kp = [(hip_z + 0.15, wx, wy, wrx + 0.02, wry + 0.02), (hip_z + 0.13, wx, wy, wrx + 0.028, wry + 0.026),
          (hip_z + 0.1, wx, wy, wrx + 0.03, wry + 0.028), (hip_z + 0.08, wx, wy, wrx + 0.026, wry + 0.024)]
    made.append(ring_mesh('Kusak', kp, M['kusak'], seg=48, uv_scale=(1, 1)))

    # --- pabuç
    made.append(boots(bme, groups_of, ankle_z - 0.08, M['pabuc']))

    # --- yazma: başın üstü, arkası ve yanları (yüz açık)
    hc = (B['head'][0] + B['head'][1]) / 2
    brow_z = head_z + 0.07

    def keep_yazma(c, g):
        if g not in ('head', 'neck_01'):
            return False
        if c.z > brow_z - 0.004:
            return True
        return c.y > hc.y + 0.012 and c.z > neck_z

    def uv_sph(co):
        d = co - hc
        return (math.atan2(d.x, d.y) / (2 * math.pi) * 3 + 0.5, d.z * 3)
    made.append(shell('Yazma', bme, groups_of, keep_yazma,
                      lambda co, n: 0.014 + 0.012 * smooth((co.z - brow_z) / 0.08), M['yazma'], uv_sph))
    # örtü: alından yüzün çevresine, çenenin altından boyna ve omuzlara iner
    bx, by, brx, bry = cross_section(bme, brow_z + 0.0, brow_z + 0.015, xlim=0.12)
    mx, my, mrx, mry = cross_section(bme, head_z - 0.005, head_z + 0.01, xlim=0.12)
    nx, ny, nrx, nry = cross_section(bme, neck_z - 0.01, neck_z + 0.01, xlim=0.12)
    sx, sy, srx, sry = cross_section(bme, neck_z - 0.09, neck_z - 0.07, xlim=0.24)
    made.append(arc_rings('YazmaOrtu', [
        (brow_z + 0.03, bx, by + 0.004, brx + 0.022, bry + 0.024, 0.62),
        (brow_z - 0.02, bx, by + 0.006, brx + 0.026, bry + 0.026, 0.58),
        (head_z + 0.02, mx, my + 0.01, mrx + 0.03, mry + 0.035, 0.5),
        (neck_z + 0.03, nx, ny - 0.004, nrx + 0.045, nry + 0.06, 0.22),
        (neck_z - 0.03, nx, ny + 0.0, nrx + 0.07, nry + 0.07, 0.06),
        (neck_z - 0.1, sx, sy + 0.01, srx * 0.85 + 0.04, sry + 0.05, 0.02),
    ], M['yazma'], seg=56, uv_scale=(6, 1.2)))

    for ob in made:
        ob['kiyafet'] = True
        transfer_weights(ob, bme, groups_of)
    hip_t = hip_z + 0.06
    for ob in skirt:
        _blend_to_pelvis(ob, lambda z: 0.1 + 0.45 * smooth((hip_t - z) / (hip_t - ankle_z)))
    hide_covered(body, B)
    bpy.data.meshes.remove(bme)
    return {o.name: len(o.data.vertices) for o in made}


def skin():
    return h.beard_bake(with_beard=False, tint_rgb=(0.95, 0.8, 0.7))


def animate():
    h.ARM_OUT = 0.14
    try:
        return h.animate()
    finally:
        h.ARM_OUT = 0.0


def export(path, tex_size=1024):
    return h.export(path, tex_size)
