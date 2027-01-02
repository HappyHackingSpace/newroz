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

`Araclar/build_kit.py` imports the 1K JPG sets below into `Content/Malzemeler/Dokular` (DirectX normal maps, so no green-channel flip is needed). The `_height` maps of the stone and wood sets sink the joints between the stones. All are CC0 from Poly Haven.

| Assets | Poly Haven asset | Author | Used for |
| --- | --- | --- | --- |
| `T_castle_wall_slates_*` | [castle_wall_slates](https://polyhaven.com/a/castle_wall_slates) | Rob Tuytel | Basalt and limestone of the walls |
| `T_brown_planks_05_*` | [brown_planks_05](https://polyhaven.com/a/brown_planks_05) | Rob Tuytel | Gate doors |
| `T_sparse_grass_*` | [sparse_grass](https://polyhaven.com/a/sparse_grass) | Amal Kumar | Open ground of the terrain: earth, grass and rock under a tint |
| `T_cobblestone_floor_08_*` | [cobblestone_floor_08](https://polyhaven.com/a/cobblestone_floor_08) | Rob Tuytel | Paving inside the walls, avenues and squares |

`Araclar/dicle_kiyisi_kur.py` imports these for the river bank in the same way:

| Assets | Poly Haven asset | Author | Used for |
| --- | --- | --- | --- |
| `T_rock_face_03_*` | [rock_face_03](https://polyhaven.com/a/rock_face_03) | Dario Barresi, Rico Cilliers | Fiskaya's basalt, boulders, millstones |
| `T_rough_wood_*` | [rough_wood](https://polyhaven.com/a/rough_wood) | Rob Tuytel | Jetty, boats, rafts, mill wheel and timber |
| `T_rocky_trail_*` | [rocky_trail](https://polyhaven.com/a/rocky_trail) | Amal Kumar | Path, stream banks, earth roof |
| `T_brown_leather_*` | [brown_leather](https://polyhaven.com/a/brown_leather) | Rob Tuytel | Skins under the rafts |
| `T_hessian_230_*` | [hessian_230](https://polyhaven.com/a/hessian_230) | colormass, Rico Cilliers | Sacks and rope |

`Araclar/yapi_kur.py` imports these for the houses, streets and monuments in the same way; it also uses `T_rough_wood_*` and `T_hessian_230_*` from above:

| Assets | Poly Haven asset | Author | Used for |
| --- | --- | --- | --- |
| `T_stone_wall_05_*` | [stone_wall_05](https://polyhaven.com/a/stone_wall_05) | Charlotte Baglioni | Cut basalt, and the black and white courses of the mosques |
| `T_sandstone_blocks_08_*` | [sandstone_blocks_08](https://polyhaven.com/a/sandstone_blocks_08) | Rob Tuytel | Cut limestone |
| `T_clay_plaster_*` | [clay_plaster](https://polyhaven.com/a/clay_plaster) | Amal Kumar | Lime plaster, clay oven |
| `T_brown_mud_dry_*` | [brown_mud_dry](https://polyhaven.com/a/brown_mud_dry) | Rob Tuytel | Earth roofs, grain |
| `T_clay_roof_tiles_02_*` | [clay_roof_tiles_02](https://polyhaven.com/a/clay_roof_tiles_02) | Amal Kumar | Roof of the courthouse |
| `T_rock_surface_*` | [rock_surface](https://polyhaven.com/a/rock_surface) | Amal Kumar | Carved stone: quoins, window and door frames, mouldings; tinted grey for lead roofs |

`Araclar/koy_kur.py` imports one more for the villages (#105) in the same way; the rest of their materials use the textures above:

| Assets | Poly Haven asset | Author | Used for |
| --- | --- | --- | --- |
| `T_broken_wall_*` | [broken_wall](https://polyhaven.com/a/broken_wall) | Rob Tuytel | Rubble walls of the village houses |

`T_TerrainMask` is drawn by the script from `Veri/harita.json`: red inside the walls and brighter on the avenues, green in the citadel, blue for the Hevsel gardens.

`Araclar/bahce_kur.py` Hevsel ve kır (#287) için aynı biçimde şunları indirir (`diff` ve `nor`, 1K, CC0):

| Varlık | Poly Haven | Yapan | Ne için |
| --- | --- | --- | --- |
| `T_farm_soil_*` | [farm_soil](https://polyhaven.com/a/farm_soil) | Amal Kumar | Bostan, tarla, ark ve toprak yollar |
| `T_bark_willow_*` | [bark_willow](https://polyhaven.com/a/bark_willow) | Dario Barresi, Dimitrios Savva | Bütün ağaçların kabuğu |
| `T_rock_surface_*` | [rock_surface](https://polyhaven.com/a/rock_surface) | Amal Kumar | Kırdaki bazalt taşları |

`T_BahceYaprak` dışarıdan alınmadı: yaprak, çiçek ve otlar `Araclar/bahce_modelleri.py` içinde modellenip çizildi.
