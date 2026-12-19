# Model sources

All character models and animations here are by [Quaternius](https://quaternius.com) and licensed [CC0](https://creativecommons.org/publicdomain/zero/1.0/) (public domain). They come from the free Standard editions of these packs:

| Pack | Used for |
| --- | --- |
| [Universal Base Characters](https://quaternius.com/packs/universalbasecharacters.html) | Heads, eyes, eyebrows, hair and beards |
| [Modular Character Outfits - Fantasy](https://quaternius.com/packs/modularcharacteroutfitsfantasy.html) | Peasant (men and women) and Ranger outfits |
| [Universal Animation Library](https://quaternius.com/packs/universalanimationlibrary.html) | Idle, walk, jog, sprint, strikes, death, jump, roll, torch idle, dance |

All three share one skeleton, so every clip drives every outfit.

| File | Contents |
| --- | --- |
| `characters.glb` | Three kits, `man_peasant`, `man_ranger` and `woman_peasant`, each one skeleton with an outfit, the base character's head (the body under the clothes is cut away) and the optional hairstyles |
| `animations.glb` | 14 clips on the shared skeleton, without the mannequin mesh. Bone translations are dropped except on `root` and `pelvis`, so each kit keeps its own proportions |
| `peasant_2.webp`, `peasant_3.webp` | The peasant outfit's other two colourways, swapped onto the same UV atlas at load time |

Textures are 1K WebP and geometry and animation use meshopt compression. They were built with [glTF Transform](https://gltf-transform.dev).

Which character wears which kit is set in `src/characters/Cast.ts` (`lookFor`). Dehak, the Dêws and Şahmaran have no matching CC0 models yet and keep their procedural models (`src/characters/models.ts`).
