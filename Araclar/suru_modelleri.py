"""
Obaların sürüsünü hazırlar (#105): ivesi koyunu, koç, kuzu, keçi. Kaynak modeller 50 bin üçgen; sürüye hafifi gerekir.
Her hayvan üç ayrıntı basamağına iner, rengi ve tüy kabartması tek dokuya pişer, yürüyüşü ile otlaması köşe köşe bir
dokuya yazılır: oyunda iskelet hesaplanmaz, bütün sürü tek çizimle yürür (Source/Newroz/Suruler.cpp).

  blender -b --factory-startup --python Araclar/suru_modelleri.py -- <indirilen glb'lerin klasörü>

Kaynak: Kaynaklar/Modeller/KAYNAK.md. Çıktı: Kaynaklar/Modeller/suru/<Ad>.glb, <Ad>_renk.png, <Ad>_kabartma.png,
<Ad>_hareket.exr (yer farkı, cm), <Ad>_yon.exr (normal farkı). Dokuda her sütun bir köşe, her satır bir karedir.
"""
import math
import os
import sys

import bpy
import numpy as np

KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CIKTI = os.path.join(KOK, "Kaynaklar", "Modeller", "suru")
GELEN = sys.argv[sys.argv.index("--") + 1]
# Ad: kaynak, üçgen sayıları, kahverengi baş ve bacak, yağlı kuyruk
HAYVANLAR = {"Koyun": ("sheep", (2600, 800, 300), True, True), "Koc": ("ram", (2900, 900, 320), True, True),
             "Kuzu": ("lamb", (1900, 600, 240), True, False), "Keci": ("goat", (3000, 950, 340), False, False)}
KLIPLER = ("Walk", "Graze", "Idle")
KARE = 16
BOY = 1024


def secili(*nesneler):
    bpy.ops.object.select_all(action="DESELECT")
    for o in nesneler:
        o.select_set(True)
    bpy.context.view_layer.objects.active = nesneler[-1]


def agirlik(o, adlar):
    """Köşelerin verilen kemiklere toplam bağı."""
    no = {g.index for g in o.vertex_groups if any(g.name.startswith(a) for a in adlar)}
    w = np.zeros(len(o.data.vertices))
    for v in o.data.vertices:
        w[v.index] = min(1.0, sum(g.weight for g in v.groups if g.group in no))
    return w


def nitelik(o, ad, deger):
    a = o.data.color_attributes.new(ad, "FLOAT_COLOR", "POINT")
    a.data.foreach_set("color", np.repeat(deger[:, None], 4, 1).astype(np.float32).ravel())


def isima(o, maske, kahve):
    """Malzemeleri, rengi ya da boyanabilir tüyün maskesini ışık almadan yayacak hale getirir."""
    for m in o.data.materials:
        n, l = m.node_tree.nodes, m.node_tree.links
        cikis = next(x for x in n if x.bl_idname == "ShaderNodeOutputMaterial")
        bsdf = next(x for x in n if x.bl_idname == "ShaderNodeBsdfPrincipled")
        yay = n.new("ShaderNodeEmission")
        tuy = m.name.split(".")[0] in ("Coat", "Hair")
        if maske:
            yay.inputs[0].default_value = (1, 1, 1, 1) if tuy else (0, 0, 0, 1)
        elif bsdf.inputs["Base Color"].is_linked:
            renk = bsdf.inputs["Base Color"].links[0].from_socket
            if tuy and kahve:
                k = n.new("ShaderNodeVertexColor")
                k.layer_name = "kahve"
                g = n.new("ShaderNodeTexNoise")
                g.inputs["Scale"].default_value = 26
                t = n.new("ShaderNodeMath")
                t.operation = "MULTIPLY_ADD"
                t.inputs[1].default_value = 0.5
                t.inputs[2].default_value = -0.25
                l.new(g.outputs[0], t.inputs[0])
                s = n.new("ShaderNodeMath")
                l.new(k.outputs[0], s.inputs[0])
                l.new(t.outputs[0], s.inputs[1])
                r = n.new("ShaderNodeMapRange")
                r.interpolation_type = "SMOOTHSTEP"
                r.inputs[1].default_value, r.inputs[2].default_value = 0.42, 0.62
                l.new(s.outputs[0], r.inputs[0])
                x = n.new("ShaderNodeMix")
                x.data_type, x.blend_type = "RGBA", "MULTIPLY"
                x.inputs[7].default_value = (0.15, 0.078, 0.045, 1)
                l.new(r.outputs[0], x.inputs[0])
                l.new(renk, x.inputs[6])
                renk = x.outputs[2]
            l.new(renk, yay.inputs[0])
        else:
            yay.inputs[0].default_value = bsdf.inputs["Base Color"].default_value
        m["eski"] = bsdf.name
        l.new(yay.outputs[0], cikis.inputs[0])


def geri(o):
    for m in o.data.materials:
        n = m.node_tree.nodes
        m.node_tree.links.new(n[m["eski"]].outputs[0], next(x for x in n if x.bl_idname == "ShaderNodeOutputMaterial").inputs[0])


def pisir(yuksek, alcak, tur, ad, renk=False):
    i = bpy.data.images.new(ad, BOY, BOY, float_buffer=True, is_data=not renk)
    d = alcak.data.materials[0].node_tree.nodes
    t = d.get("hedef") or d.new("ShaderNodeTexImage")
    t.name, t.image = "hedef", i
    d.active = t
    b = bpy.context.scene.render.bake
    b.use_selected_to_active, b.cage_extrusion, b.max_ray_distance, b.margin = True, 0.02, 0.06, 12
    b.normal_space, b.normal_g = "TANGENT", "NEG_Y"
    secili(yuksek, alcak)
    bpy.ops.object.bake(type=tur)
    a = np.empty(BOY * BOY * 4, np.float32)
    i.pixels.foreach_get(a)
    return a.reshape(BOY, BOY, 4)


def resim(ad, a, tur):
    """a[0] resmin üst satırıdır."""
    i = bpy.data.images.new(ad, a.shape[1], a.shape[0], alpha=True, float_buffer=tur == "OPEN_EXR", is_data=True)
    if tur == "PNG":
        i.alpha_mode = "CHANNEL_PACKED"
    i.pixels.foreach_set(a[::-1].astype(np.float32).ravel())
    s = bpy.context.scene
    i.filepath_raw = os.path.join(CIKTI, ad + (".exr" if tur == "OPEN_EXR" else ".png"))
    i.file_format = tur
    if tur == "OPEN_EXR":
        s.render.image_settings.file_format, s.render.image_settings.color_mode, s.render.image_settings.color_depth = "OPEN_EXR", "RGBA", "16"
        s.render.image_settings.exr_codec = "ZIP"
        i.save_render(i.filepath_raw, scene=s)
    else:
        i.save()


def srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= 0.0031308, x * 12.92, 1.055 * x ** (1 / 2.4) - 0.055)


def hazirla(ad, kaynak, ucgenler, kahve, yagli):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine, s.cycles.samples, s.cycles.device = "CYCLES", 8, "CPU"
    s.render.threads_mode, s.render.threads = "FIXED", 8
    s.view_settings.view_transform = "Raw"
    bpy.ops.import_scene.gltf(filepath=os.path.join(GELEN, kaynak + ".glb"))
    isk = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    for o in list(bpy.data.objects):
        if o.name.startswith("Icosphere"):
            bpy.data.objects.remove(o)
    yuk = next(o for o in bpy.data.objects if o.type == "MESH")
    isk.data.pose_position = "REST"
    # Kirpik saç teli kalınlığında: sürüde görünmez, üçgen yer
    kirpik = [i for i, m in enumerate(yuk.data.materials) if m.name.startswith("Lash")]
    secili(yuk)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="DESELECT")
    bpy.ops.object.mode_set(mode="OBJECT")
    for p in yuk.data.polygons:
        p.select = p.material_index in kirpik
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.delete(type="FACE")
    bpy.ops.object.mode_set(mode="OBJECT")
    if yagli:
        # İvesinin yağlı kuyruğu: geniş, yassı, sarkık
        w = agirlik(yuk, ("Tail",))
        k = np.empty(len(w) * 3)
        yuk.data.vertices.foreach_get("co", k)
        k = k.reshape(-1, 3)
        w = w * w * (3 - 2 * w)
        orta = (k * w[:, None]).sum(0) / w.sum()
        k[:, 0] += (k[:, 0] - orta[0]) * w * 2.6
        k[:, 1] += (k[:, 1] - orta[1]) * w * 0.9 + w * 0.012
        yuk.data.vertices.foreach_set("co", k.ravel())
    bas = np.clip(agirlik(yuk, ("Head", "Jaw", "Ear")) + agirlik(yuk, ("Neck3",)) * 0.55, 0, 1)
    bacak = agirlik(yuk, ("Front_Lower", "Front_Cannon", "Hind_Cannon", "Front_Hoof", "Hind_Hoof"))
    nitelik(yuk, "kahve", np.maximum(bas, bacak * 0.9))

    al = []
    for k, hedef in enumerate(ucgenler):
        o = (al[-1] if al else yuk).copy()
        o.data = o.data.copy()
        o.name = f"{ad}_LOD{k}"
        s.collection.objects.link(o)
        for m in list(o.modifiers):
            o.modifiers.remove(m)
        if k == 0:
            # Yüz ve kulak daha az sadeleşir: göz önce oraya gider
            g = o.vertex_groups.new(name="koru")
            for i, w in enumerate(agirlik(o, ("Head", "Ear", "Jaw"))):
                g.add([i], 1.0 - 0.75 * float(w), "REPLACE")
            secili(o)
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_all(action="SELECT")
            bpy.ops.mesh.remove_doubles(threshold=0.0004)
            bpy.ops.object.mode_set(mode="OBJECT")
        o.data.calc_loop_triangles()
        d = o.modifiers.new("d", "DECIMATE")
        if k == 0:
            d.vertex_group, d.vertex_group_factor = "koru", 1.0
        d.ratio = hedef / len(o.data.loop_triangles)
        secili(o)
        bpy.ops.object.modifier_apply(modifier="d")
        if k == 0:
            o.vertex_groups.remove(o.vertex_groups["koru"])
            while o.data.uv_layers:
                o.data.uv_layers.remove(o.data.uv_layers[0])
            o.data.uv_layers.new(name="UVMap")
            bpy.ops.object.mode_set(mode="EDIT")
            bpy.ops.mesh.select_all(action="SELECT")
            bpy.ops.uv.smart_project(angle_limit=math.radians(70), island_margin=0.006, area_weight=0.4)
            bpy.ops.object.mode_set(mode="OBJECT")
            o.data.materials.clear()
            m = bpy.data.materials.new("Suru")
            m.use_nodes = True
            o.data.materials.append(m)
            for p in o.data.polygons:
                p.material_index = 0
        for c in list(o.data.color_attributes):
            o.data.color_attributes.remove(c)
        o.data.shade_smooth()
        al.append(o)

    for o in al[1:]:
        o.hide_render = True
    kab = pisir(yuk, al[0], "NORMAL", "n")
    golge = pisir(yuk, al[0], "AO", "g")[..., :1]
    isima(yuk, False, kahve)
    renk = pisir(yuk, al[0], "EMIT", "r")[..., :3]
    geri(yuk)
    isima(yuk, True, kahve)
    maske = pisir(yuk, al[0], "EMIT", "m")[..., :1]
    os.makedirs(CIKTI, exist_ok=True)
    resim(ad + "_renk", np.concatenate([srgb(renk * (0.45 + 0.55 * golge)), np.clip(maske, 0, 1)], 2)[::-1], "PNG")
    kab[..., 3] = 1
    resim(ad + "_kabartma", kab[::-1], "PNG")

    # Motorun içe aktarması (x, y, z) -> (x, -y, z). Hayvan -Y'ye bakar; oyunda +X'e baksın diye önce çevrilir.
    don = np.array([[0, -1, 0], [1, 0, 0], [0, 0, 1]], float)
    unreal = np.array([1, -1, 1]) * 100
    sayi = [len(o.data.vertices) for o in al]
    W = sum(sayi)
    en = W + W % 2

    def oku(o):
        d = o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
        k, n = np.empty(len(d.vertices) * 3), np.empty(len(d.vertices) * 3)
        d.vertices.foreach_get("co", k)
        d.vertices.foreach_get("normal", n)
        M = np.array(o.matrix_world)
        return (k.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]) @ don.T, n.reshape(-1, 3) @ M[:3, :3].T @ don.T

    duran = [oku(o) for o in al]
    for o in al:
        m = o.modifiers.new("i", "ARMATURE")
        m.object = isk
    isk.data.pose_position = "POSE"
    yer, yon = np.zeros((KARE * len(KLIPLER), en, 4)), np.zeros((KARE * len(KLIPLER), en, 4))
    yer[..., 3] = yon[..., 3] = 1
    for c, klip in enumerate(KLIPLER):
        h = bpy.data.actions[klip]
        isk.animation_data.action = h
        if h.slots:
            isk.animation_data.action_slot = h.slots[0]
        b, e = h.frame_range
        for i in range(KARE):
            f = b + (e - b) * i / KARE
            s.frame_set(int(f), subframe=f - int(f))
            x = 0
            for o, (k0, n0) in zip(al, duran):
                k, n = oku(o)
                yer[c * KARE + i, x:x + len(k), :3] = (k - k0) * unreal
                yon[c * KARE + i, x:x + len(k), :3] = (n - n0) * np.sign(unreal)
                x += len(k)
    resim(ad + "_hareket", yer, "OPEN_EXR")
    resim(ad + "_yon", yon, "OPEN_EXR")

    x = 0
    for o, (k0, _) in zip(al, duran):
        o.modifiers.clear()
        o.parent = None
        o.matrix_world.identity()
        o.vertex_groups.clear()
        o.data.vertices.foreach_set("co", k0.ravel())
        u = o.data.uv_layers.new(name="Kose")
        ko = np.empty(len(o.data.loops), int)
        o.data.loops.foreach_get("vertex_index", ko)
        u.data.foreach_set("uv", np.stack([(ko + x + 0.5) / en, np.full(len(ko), 0.5)], 1).astype(np.float32).ravel())
        o.data.update()
        x += len(k0)
    secili(*al)
    bpy.ops.export_scene.gltf(filepath=os.path.join(CIKTI, ad + ".glb"), use_selection=True, export_animations=False, export_skins=False, export_materials="PLACEHOLDER",
                              export_tangents=False, export_yup=True)
    o = al[0].data
    k = duran[0][0]
    print("SURU", ad, [len(q.data.polygons) for q in al], sayi, "doku", en, "x", yer.shape[0], "olcu", np.round(np.ptp(k, 0), 2), "en cok oynama cm", round(float(np.abs(yer[..., :3]).max()), 1))


for ad, ayar in HAYVANLAR.items():
    hazirla(ad, *ayar)
