"""
Dicle'nin su malzemesini /Game/Efektler/Su altına kurar. Dalgalar gürültüyle hesaplanıyor, doku dosyası yok.
Opak bir malzeme: telefonda saydamlık ve sahne derinliği okumak pahalı.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/su_malzeme.py -AllowCommandletRendering
"""
import unreal

KLASOR = "/Game/Efektler/Su"
mel = unreal.MaterialEditingLibrary
kutup = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty
TUR = unreal.CustomMaterialOutputType

GURULTU = """
struct FG {
  // Tam sayılı: komşu hücreler ortak köşede birebir aynı değeri bulmalı, yoksa ek yerinde çizgi çıkar
  float h(float2 p) {
    uint2 q = uint2(int2(p) + 65536) * uint2(1597334673u, 3812015801u);
    uint k = (q.x ^ q.y) * 1597334673u;
    return float((k ^ (k >> 15)) & 65535u) / 65535.0;
  }
  float n(float2 p) {
    float2 i = floor(p), f = saturate(p - i), u = f * f * (3.0 - 2.0 * f);
    return lerp(lerp(h(i), h(i + float2(1, 0)), u.x), lerp(h(i + float2(0, 1)), h(i + float2(1, 1)), u.x), u.y);
  }
  float dalga(float2 p, float t) {
    return n(float2(p.x * 0.45, p.y * 0.22 - t * 0.35)) * 0.6
      + n(float2(p.x * 1.3 + t * 0.12, p.y * 0.8 - t * 0.9)) * 0.28
      + n(float2(p.x * 3.1 - t * 0.2, p.y * 2.3 - t * 1.7)) * 0.12;
  }
  // Zaman 600 saniyede bir başa sarar; son beş saniyede başa doğru kayar ki su sıçramasın
  float sar(float t) { return saturate((t - 595.0) / 5.0); }
  float akan(float2 p, float t) {
    float a = dalga(p, t);
    [branch] if (t > 595.0) a = lerp(a, dalga(p, t - 600.0), sar(t));
    return a;
  }
} g;
"""

# UV metre cinsinden: x nehrin ortasından yana, y akış boyunca. Uzakta dalga söner ki titremesin
NORMAL = GURULTU + """
float t = fmod(Zaman, 600.0);
float e = 0.12;
float h0 = g.akan(UV, t);
float2 egim = float2(g.akan(UV + float2(e, 0), t) - h0, g.akan(UV + float2(0, e), t) - h0) / e;
float guc = Dalga * saturate(1.0 - Uzaklik / 30000.0);
return normalize(float3(-egim * guc, 1.0));
"""

RENK = GURULTU + """
float t = fmod(Zaman, 600.0);
float kiyi = smoothstep(11.0, 21.0, abs(UV.x) + (g.n(UV * 0.15) - 0.5) * 5.0);
float3 c = lerp(Derin, Sig, kiyi);
// Akıntı çizgileri: boyuna uzamış, akışla giden açık lekeler
float cizgi = lerp(g.n(float2(UV.x * 0.9, UV.y * 0.06 - t * 0.12)), g.n(float2(UV.x * 0.9, UV.y * 0.06 - (t - 600.0) * 0.12)), g.sar(t));
return c * (0.8 + 0.45 * cizgi);
"""


def dugum(m, sinif, x, y, **ayar):
    d = mel.create_material_expression(m, sinif, x, y)
    for k, v in ayar.items():
        d.set_editor_property(k, v)
    return d


def ozel(m, kod, y, girdiler):
    c = dugum(m, unreal.MaterialExpressionCustom, -400, y, code=kod, output_type=TUR.CMOT_FLOAT3)
    liste = []
    for ad in girdiler:
        g = unreal.CustomInput()
        g.set_editor_property("input_name", ad)
        liste.append(g)
    c.set_editor_property("inputs", liste)
    for ad, d in girdiler.items():
        if not mel.connect_material_expressions(d, "", c, ad):
            unreal.log_error(f"Dicle: {ad} baglanamadi")
    return c


yol = f"{KLASOR}/M_Dicle"
m = unreal.load_asset(yol) if kutup.does_asset_exist(yol) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    "M_Dicle", KLASOR, unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
uv = dugum(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
zaman = dugum(m, unreal.MaterialExpressionTime, -900, 100)
normal = ozel(m, NORMAL, 0, {
    "UV": uv,
    "Zaman": zaman,
    "Uzaklik": dugum(m, unreal.MaterialExpressionPixelDepth, -900, 200),
    "Dalga": dugum(m, unreal.MaterialExpressionScalarParameter, -900, 300, parameter_name="Dalga", default_value=0.22),
})
renk = ozel(m, RENK, 400, {
    "UV": uv,
    "Zaman": zaman,
    "Derin": dugum(m, unreal.MaterialExpressionVectorParameter, -900, 400, parameter_name="Derin", default_value=unreal.LinearColor(0.018, 0.05, 0.045, 1)),
    "Sig": dugum(m, unreal.MaterialExpressionVectorParameter, -900, 600, parameter_name="Sig", default_value=unreal.LinearColor(0.11, 0.115, 0.07, 1)),
})
mel.connect_material_property(normal, "", MP.MP_NORMAL)
mel.connect_material_property(renk, "", MP.MP_BASE_COLOR)
mel.connect_material_property(dugum(m, unreal.MaterialExpressionScalarParameter, -200, 700, parameter_name="Puruz", default_value=0.12), "", MP.MP_ROUGHNESS)
mel.recompile_material(m)
kutup.save_loaded_asset(m, only_if_is_dirty=False)
unreal.log("Dicle: M_Dicle hazir")
