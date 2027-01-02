"""
Uzak ova ve dağların malzemesini /Game/Efektler/Ufuk altına kurar: ova, kaya ve kar yüksekliğe ve eğime göre karışır.

  UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/ufuk_malzeme.py -AllowCommandletRendering
Önce Araclar/ufuk_verisi.py çalışmalı: yüzeyin eğimi, gerçek yüksekliği ve vadileri onun çizdiği dokudan okunur.
"""
import os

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
float z = D.b * 3000;  // gerçek yükseklik, metre
float leke = g.n(p / 170.0) * 0.6 + g.n(p / 45.0) * 0.4;
float ince = g.n(p / 21.0);
float egim = saturate(length(D.rg - 0.5) * 2.6);
float sirt = smoothstep(0.35, 0.7, D.a);
// Ova: mart sonu, yeşermiş ekinle sürülmüş toprak yan yana; yükseldikçe ve vadiye indikçe değişir
float3 c = lerp(float3(0.085, 0.11, 0.04), float3(0.15, 0.112, 0.072), smoothstep(0.4, 0.62, leke));
// Bozkır yamacı, sonra meşe çalılığı, dik yerde çıplak kaya
c = lerp(c, float3(0.125, 0.112, 0.068), smoothstep(780.0, 1000.0, z + leke * 160.0));
c = lerp(c, float3(0.055, 0.06, 0.032), smoothstep(0.52, 0.66, leke * 0.5 + ince * 0.25 + (1 - sirt) * 0.3) * smoothstep(900.0, 1150.0, z) * 0.75);
c = lerp(c, float3(0.15, 0.138, 0.122) * lerp(0.75, 1.15, ince), smoothstep(0.24, 0.5, egim + (ince - 0.5) * 0.2));
c *= lerp(0.62, 1.12, D.a);
// Kar sırtta ve kuzeyde kalır, yalnız gerçekten dik yamaçtan dökülür: eğim, yüksekliğin büyütüldüğü kadar geri küçültülür
float yan = min(length(D.rg - 0.5) * 2, 0.995), dik = yan / sqrt(1 - yan * yan) / 5.0;
float kar = smoothstep(1400.0, 1750.0, z + (leke - 0.5) * 300.0 + (sirt - 0.5) * 260.0 + (D.g - 0.5) * 500.0) * (1 - 0.85 * smoothstep(0.36, 0.7, dik + (ince - 0.5) * 0.2));
return lerp(c, float3(0.70, 0.73, 0.78), kar);
"""

g = unreal.AssetImportTask()
for k, v in {"filename": os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Saved", "Ufuk", "T_Ufuk.png"), "factory": unreal.TextureFactory(),
             "destination_path": KLASOR, "destination_name": "T_Ufuk", "automated": True, "replace_existing": True, "save": False}.items():
    g.set_editor_property(k, v)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([g])
doku = unreal.load_asset(f"{KLASOR}/T_Ufuk")
# Kaynağın tam yolu varlığa yazılmasın, yalnız dosya adı kalsın
doku.get_editor_property("asset_import_data").scripted_add_filename("T_Ufuk.png", 0, "")
for k, v in {"srgb": False, "compression_settings": unreal.TextureCompressionSettings.TC_BC7, "address_x": unreal.TextureAddress.TA_WRAP, "address_y": unreal.TextureAddress.TA_CLAMP}.items():
    doku.set_editor_property(k, v)
kutup.save_loaded_asset(doku, only_if_is_dirty=False)

yol = f"{KLASOR}/M_UzakDag"
m = unreal.load_asset(yol) if kutup.does_asset_exist(yol) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    "M_UzakDag", KLASOR, unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(m)
m.set_editor_property("tangent_space_normal", False)
ornek = mel.create_material_expression(m, unreal.MaterialExpressionTextureSample, -800, 150)
ornek.set_editor_property("texture", doku)
ornek.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
c = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 0)
c.set_editor_property("code", RENK)
c.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
girdiler = {
    "Yer": (mel.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -800, 0), ""),
    "D": (ornek, "RGBA"),
}
liste = []
for ad in girdiler:
    g = unreal.CustomInput()
    g.set_editor_property("input_name", ad)
    liste.append(g)
c.set_editor_property("inputs", liste)
for ad, (d, cikis) in girdiler.items():
    if not mel.connect_material_expressions(d, cikis, c, ad):
        unreal.log_error(f"Ufuk: {ad} baglanamadi")
yon = mel.create_material_expression(m, unreal.MaterialExpressionCustom, -400, 500)
yon.set_editor_property("code", "float2 n = D.rg * 2 - 1; return float3(n, sqrt(saturate(1 - dot(n, n))));")
yon.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
girdi = unreal.CustomInput()
girdi.set_editor_property("input_name", "D")
yon.set_editor_property("inputs", [girdi])
mel.connect_material_expressions(ornek, "RGBA", yon, "D")
mel.connect_material_property(yon, "", unreal.MaterialProperty.MP_NORMAL)
puruz = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 300)
puruz.set_editor_property("r", 0.95)
mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(puruz, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(m)
kutup.save_loaded_asset(m, only_if_is_dirty=False)
unreal.log("Ufuk: M_UzakDag hazir")
