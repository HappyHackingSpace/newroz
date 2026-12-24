"""
Uzak ova ve dağların malzemesini /Game/Efektler/Ufuk altına kurar: ova, kaya ve kar yüksekliğe ve eğime göre karışır.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/ufuk_malzeme.py -AllowCommandletRendering
"""
import unreal

KLASOR = "/Game/Efektler/Ufuk"
mel = unreal.MaterialEditingLibrary
kutup = unreal.EditorAssetLibrary

RENK = """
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
} g;
float2 p = Yer.xy * 0.01;
float z = Yer.z * 0.01;
float leke = g.n(p / 170.0) * 0.6 + g.n(p / 45.0) * 0.4;
// Ova: mart sonu, yeşermiş ekinle sürülmüş toprak yan yana
float3 c = lerp(float3(0.10, 0.13, 0.045), float3(0.17, 0.125, 0.075), smoothstep(0.4, 0.62, leke));
c = lerp(c, float3(0.13, 0.115, 0.095), smoothstep(150.0, 480.0, z + leke * 90.0));
float kar = smoothstep(950.0, 1200.0, z + (leke - 0.5) * 420.0) * smoothstep(0.55, 0.8, N.z);
return lerp(c, float3(0.72, 0.75, 0.8), kar);
"""

yol = f"{KLASOR}/M_UzakDag"
m = unreal.load_asset(yol) if kutup.does_asset_exist(yol) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    "M_UzakDag", KLASOR, unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
c = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 0)
c.set_editor_property("code", RENK)
c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
girdiler = {
    "Yer": mel.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -800, 0),
    "N": mel.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -800, 150),
}
liste = []
for ad in girdiler:
    g = unreal.CustomInput()
    g.set_editor_property("input_name", ad)
    liste.append(g)
c.set_editor_property("inputs", liste)
for ad, d in girdiler.items():
    if not mel.connect_material_expressions(d, "", c, ad):
        unreal.log_error(f"Ufuk: {ad} baglanamadi")
puruz = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 300)
puruz.set_editor_property("r", 0.95)
mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(puruz, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(m)
kutup.save_loaded_asset(m, only_if_is_dirty=False)
unreal.log("Ufuk: M_UzakDag hazir")
