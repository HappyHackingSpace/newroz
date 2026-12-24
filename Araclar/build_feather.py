"""Builds the one material the pigeons use. Run it in the editor: Tools > Execute Python Script.

Each bird part is an instance of an engine basic shape; its colour rides along as three
per-instance numbers, so every flock draws with this single material.
"""
import unreal

FOLDER = "/Game/Hayvanlar"
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary

path = f"{FOLDER}/M_Feather"
mat = unreal.load_asset(path) if eal.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    "M_Feather", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
mel.delete_all_material_expressions(mat)
mat.set_editor_property("used_with_instanced_static_meshes", True)
color = mel.create_material_expression(mat, unreal.MaterialExpressionPerInstanceCustomData3Vector, -400, 0)
color.set_editor_property("data_index", 0)
color.set_editor_property("const_default_value", unreal.LinearColor(0.16, 0.18, 0.21, 1))
mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
roughness = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 200)
roughness.set_editor_property("r", 0.7)
mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mat)
if not eal.save_loaded_asset(mat):
    raise RuntimeError(f"Could not save {path}")
unreal.log("Newroz: feather material is ready.")
