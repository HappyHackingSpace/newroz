"""
Yıldızlı gökyüzünün malzemesini /Game/Efektler/Gok altına kurar. Yıldızlar hesapla diziliyor, doku dosyası yok.
"Is Sky" malzemesi: atmosferin rengini kendisi çizer, üstüne yıldızları ekler; bulutlar yıldızların önünde kalır.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/yildiz_malzeme.py -AllowCommandletRendering
"""
import unreal

KLASOR = "/Game/Efektler/Gok"
mel = unreal.MaterialEditingLibrary
kutup = unreal.EditorAssetLibrary

YILDIZ = """
struct FG {
  float3 h3(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return frac((p.xxy + p.yxx) * p.zyx); }
  float n(float3 p) {
    float3 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f);
    float4 a = float4(h3(i).x, h3(i + float3(1,0,0)).x, h3(i + float3(0,1,0)).x, h3(i + float3(1,1,0)).x);
    float4 b = float4(h3(i + float3(0,0,1)).x, h3(i + float3(1,0,1)).x, h3(i + float3(0,1,1)).x, h3(i + float3(1,1,1)).x);
    float4 c = lerp(a, b, f.z); float2 d = lerp(c.xz, c.yw, f.x); return lerp(d.x, d.y, f.y);
  }
  // Yön uzayını hücrelere böler, her hücreye en çok bir yıldız koyar
  float3 kat(float3 d, float s, float oran, float px, float t) {
    float3 p = d * s, i = floor(p), r = h3(i + 7.0);
    if (r.x > oran) return 0;
    float3 o = h3(i + 91.0);
    float3 y = normalize(i + 0.25 + 0.5 * o);
    float buyuk = pow(r.y, 8.0);
    float yari = max(px, 0.0007) * (0.8 + 0.7 * buyuk);
    float isik = smoothstep(yari, 0.0, length(d - y)) * (0.07 + buyuk * 1.8);
    isik *= 0.85 + 0.15 * sin(t * (1.5 + 3.0 * r.z) + r.y * 40.0);
    return isik * lerp(float3(1.0, 0.82, 0.62), float3(0.72, 0.84, 1.0), o.x);
  }
} g;
float3 d = normalize(Yon);
float px = length(fwidth(d));
float t = fmod(Zaman, 600.0);
float3 eksen = normalize(float3(0.45, -0.55, 0.7));
float serit = exp(-pow(dot(d, eksen) * 3.2, 2.0));
float toz = g.n(d * 5.0) * 0.6 + g.n(d * 13.0) * 0.4;
float3 c = g.kat(d, 24.0, 0.3, px, t) * 1.8 + g.kat(d, 62.0, 0.22 + 0.5 * serit, px, t) * 0.4;
c += float3(0.55, 0.62, 0.8) * serit * smoothstep(0.35, 0.85, toz) * 0.16;
// Ufka yakın hava kalınlaşır, yıldız görünmez
return c * smoothstep(0.03, 0.3, d.z) * Gece * Parlaklik;
"""


def dugum(sinif, x, y, **ayar):
    d = mel.create_material_expression(m, sinif, x, y)
    for k, v in ayar.items():
        d.set_editor_property(k, v)
    return d


yol = f"{KLASOR}/M_Yildizlar"
m = unreal.load_asset(yol) if kutup.does_asset_exist(yol) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    "M_Yildizlar", KLASOR, unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("is_sky", True)
m.set_editor_property("two_sided", True)

# Kameradan piksele giden yön
yer = dugum(unreal.MaterialExpressionWorldPosition, -1200, 0)
kamera = dugum(unreal.MaterialExpressionCameraPositionWS, -1200, 150)
yon = dugum(unreal.MaterialExpressionSubtract, -950, 50)
mel.connect_material_expressions(yer, "", yon, "A")
mel.connect_material_expressions(kamera, "", yon, "B")

c = dugum(unreal.MaterialExpressionCustom, -600, 0, code=YILDIZ, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
girdiler = {
    "Yon": yon,
    "Zaman": dugum(unreal.MaterialExpressionTime, -950, 200),
    "Gece": dugum(unreal.MaterialExpressionScalarParameter, -950, 300, parameter_name="Gece", default_value=0.0),
    "Parlaklik": dugum(unreal.MaterialExpressionScalarParameter, -950, 400, parameter_name="Parlaklik", default_value=0.25),
}
liste = []
for ad in girdiler:
    g = unreal.CustomInput()
    g.set_editor_property("input_name", ad)
    liste.append(g)
c.set_editor_property("inputs", liste)
for ad, d in girdiler.items():
    if not mel.connect_material_expressions(d, "", c, ad):
        unreal.log_error(f"Yildizlar: {ad} baglanamadi")

toplam = c
# Atmosferin kendi rengi, güneş diski (0) ve ay diski (1)
for i, (sinif, ayar) in enumerate((
    (unreal.MaterialExpressionSkyAtmosphereViewLuminance, {}),
    (unreal.MaterialExpressionSkyAtmosphereLightDiskLuminance, {"light_index": 0}),
    (unreal.MaterialExpressionSkyAtmosphereLightDiskLuminance, {"light_index": 1}),
)):
    t = dugum(unreal.MaterialExpressionAdd, -300 + 150 * i, 0)
    mel.connect_material_expressions(toplam, "", t, "A")
    mel.connect_material_expressions(dugum(sinif, -600, 250 + 150 * i, **ayar), "", t, "B")
    toplam = t
if not mel.connect_material_property(toplam, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR):
    unreal.log_error("Yildizlar: isik baglanamadi")
mel.recompile_material(m)
kutup.save_loaded_asset(m, only_if_is_dirty=False)
unreal.log("Yildizlar: M_Yildizlar hazir")
