"""
Builds the material of a falling raindrop (/Game/Efektler/Hava/M_Rain).

Unlit and translucent, so a streak costs the same on a phone as on a desktop; Source/Newroz/Weather.cpp
draws the streaks with it. The asset it writes is committed, so run it only when the material changes:
  UnrealEditor-Cmd Newroz.uproject -run=pythonscript -script=Araclar/build_weather.py
"""
import unreal

FOLDER = "/Game/Efektler/Hava"
NAME = "M_Rain"

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def main():
    path = f"{FOLDER}/{NAME}"
    mat = eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(f"Could not create {path}")
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    # Without this a game build draws the streaks with the engine's grey default material
    mat.set_editor_property("used_with_instanced_static_meshes", True)

    # The overcast sky caught in the drop: well above the fog's own brightness, or a streak reads as a dark scratch
    colour = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -400, 0)
    colour.set_editor_property("constant", unreal.LinearColor(1.3, 1.42, 1.55, 1.0))
    mel.connect_material_property(colour, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    opacity = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -400, 200)
    opacity.set_editor_property("r", 0.26)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

    mel.recompile_material(mat)
    if not eal.save_loaded_asset(mat):
        raise RuntimeError(f"Could not save {path}")
    unreal.log(f"Weather: {path} is ready")


main()
