"""
Builds the material of Kawa's anvil and of the iron worked on it (/Game/Efektler/Demirhane/M_HotIron).

One scalar, Heat, takes it from cold dark iron (0) to glowing orange (1); Source/Newroz/Forge.cpp drives it.
The asset it writes is committed, so run it only when the material itself changes:
  UnrealEditor-Cmd Newroz.uproject -run=pythonscript -script=Araclar/build_forge.py
"""
import unreal

FOLDER = "/Game/Efektler/Demirhane"
NAME = "M_HotIron"

tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def expr(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for key, value in props.items():
        e.set_editor_property(key, value)
    return e


def main():
    path = f"{FOLDER}/{NAME}"
    mat = eal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(f"Could not create {path}")
    mel.delete_all_material_expressions(mat)

    iron = expr(mat, unreal.MaterialExpressionConstant3Vector, -500, -200, constant=unreal.LinearColor(0.035, 0.035, 0.04, 1.0))
    mel.connect_material_property(iron, "", unreal.MaterialProperty.MP_BASE_COLOR)
    metallic = expr(mat, unreal.MaterialExpressionConstant, -500, -50, r=0.6)
    mel.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)
    roughness = expr(mat, unreal.MaterialExpressionConstant, -500, 50, r=0.5)
    mel.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # Squared, so the glow dies off faster than the heat, the way iron goes from yellow to dull red
    heat = expr(mat, unreal.MaterialExpressionScalarParameter, -900, 250, parameter_name="Heat", default_value=0.0)
    squared = expr(mat, unreal.MaterialExpressionMultiply, -700, 250)
    mel.connect_material_expressions(heat, "", squared, "A")
    mel.connect_material_expressions(heat, "", squared, "B")
    glow = expr(mat, unreal.MaterialExpressionConstant3Vector, -700, 400, constant=unreal.LinearColor(30.0, 9.0, 1.2, 1.0))
    emissive = expr(mat, unreal.MaterialExpressionMultiply, -500, 300)
    mel.connect_material_expressions(squared, "", emissive, "A")
    mel.connect_material_expressions(glow, "", emissive, "B")
    mel.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.recompile_material(mat)
    if not eal.save_loaded_asset(mat):
        raise RuntimeError(f"Could not save {path}")
    unreal.log(f"Forge: {path} is ready")


main()
