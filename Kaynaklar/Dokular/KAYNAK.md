# Texture sources

All photo textures here are from [Poly Haven](https://polyhaven.com) and licensed [CC0](https://polyhaven.com/license) (public domain). They are the 1K sets, re-encoded to WebP.

| Files | Poly Haven asset | Author | Used for |
| --- | --- | --- | --- |
| `tas_duvar_diff/nor/arm.webp` | [castle_wall_slates](https://polyhaven.com/a/castle_wall_slates) | Rob Tuytel | Basalt walls and houses (recoloured to grey), limestone |
| `arnavut_kaldirimi_diff/nor/arm.webp` | [cobblestone_floor_08](https://polyhaven.com/a/cobblestone_floor_08) | Rob Tuytel | Street paving, avenues |
| `cakil_diff/nor/arm.webp` | [cobblestone_02](https://polyhaven.com/a/cobblestone_02) | Amal Kumar | Terrain ground |

`diff` is the colour map, `nor` the OpenGL normal map, and `arm` packs ambient occlusion (red), roughness (green) and metalness (blue). Colour variants are made at load time with a CSS filter (`src/world/textures.ts`).
Fabric, ablak stone, wood, kilim and the other textures are generated in code.

## Unreal'a aktarırken

- Unreal WebP içe aktarmayabilir: dosyayı önce PNG'ye çevir ya da [Poly Haven](https://polyhaven.com)'dan aynı dokunun PNG/EXR halini indir (CC0, yeniden dağıtılabilir).
- `nor` dosyaları **OpenGL** normal haritasıdır. Unreal DirectX biçimini bekler: dokunun ayarlarında **Flip Green Channel** seçeneğini aç.
- `arm` dokusunda **sRGB** kapalı olmalı (AO, pürüz ve metallik renk değil veri taşır).

## Unreal textures

`Araclar/build_kit.py` imports the 1K JPG sets below into `Content/Malzemeler/Dokular` (DirectX normal maps, so no green-channel flip is needed). All are CC0 from Poly Haven.

| Assets | Poly Haven asset | Author | Used for |
| --- | --- | --- | --- |
| `T_castle_wall_slates_*` | [castle_wall_slates](https://polyhaven.com/a/castle_wall_slates) | Rob Tuytel | Basalt and limestone of the walls |
| `T_brown_planks_05_*` | [brown_planks_05](https://polyhaven.com/a/brown_planks_05) | Rob Tuytel | Gate doors |
| `T_beige_wall_001_*` | [beige_wall_001](https://polyhaven.com/a/beige_wall_001) | Dimitrios Savva, Rico Cilliers | Plastered houses |
| `T_sparse_grass_*` | [sparse_grass](https://polyhaven.com/a/sparse_grass) | Amal Kumar | Open ground of the terrain: earth, grass and rock under a tint |
| `T_cobblestone_floor_08_*` | [cobblestone_floor_08](https://polyhaven.com/a/cobblestone_floor_08) | Rob Tuytel | Paving inside the walls, avenues and squares |

`T_TerrainMask` is drawn by the script from `Veri/harita.json`: red inside the walls and brighter on the avenues, green in the citadel, blue for the Hevsel gardens.
