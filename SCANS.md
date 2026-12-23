# Photogrammetry in Yosemite Simulator

Press **9** and look down to your right. The boulders at the foot of Vernal Fall carry individual cracks, worn edges and mineral stains from real rocks. Walk uphill from **6** to see a forked, decaying trunk on the left bank. Fallen timber also appears among the trees above Tunnel View.

## Origin and credits

Poly Haven documents its [Namaqualand fieldwork](https://blog.polyhaven.com/namaqualand/) and [A Verdant Trail expedition](https://blog.polyhaven.com/verdant-trail/). The three models come from these South African scanning campaigns. The publisher credits photography and processing or modeling for each asset. A Verdant Trail was primarily recorded around Little Falls in the Highveld. The exact capture location of the log is unspecified.

| Source and author credits | In the app | Source glTF triangles | Game triangles |
| --- | --- | ---: | ---: |
| [Namaqualand Boulder 03](https://polyhaven.com/a/namaqualand_boulder_03) · Dario Barresi, photography · Jenelle van Heerden, modeling | `scanTalus` | 64,826 | 4,100 |
| [Namaqualand Boulder 06](https://polyhaven.com/a/namaqualand_boulder_06) · Greg Zaal, photography · Jenelle van Heerden, modeling | `scanLedge` | 109,114 | 4,800 |
| [Dead Tree Trunk 02](https://polyhaven.com/a/dead_tree_trunk_02) · Jenelle van Heerden, photography · Rico Cilliers, processing | `scanTimber` | 83,128 | 8,300 |

[Granite Tile 03](https://polyhaven.com/a/granite_tile_03) by Charlotte Baglioni supplies the fine mineral pattern in `scanGrain.webp`. It comes from the interior of a single slab. The shader projects this detail across each rock at roughly 45 cm per repeat, preserving the larger surface features of each scan. The boulders' original mineral composition is unspecified. Their color and grain have been adapted to evoke Sierra granite. All placements in Yosemite are artistic reconstructions.

The [Poly Haven asset license](https://polyhaven.com/license) is [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Only processed asset data is included. The publisher's example renders and site content are excluded.

## Rendering

The game reads local, indexed meshes from `native/Land`. Each vertex stores position, UV, normal and tangent with handedness. Each model has a color map with baked cavity occlusion and a linear map containing tangent-space normal X and Y plus roughness. The renderer reconstructs normal Z, samples the local indirect light field and applies the same spray, shadow, snow and reflection passes used by the surroundings.

Rock instances share the original collision and shadow anchors. Each log samples the terrain at the fork and broken tip so both ends rest on the slope. The same model and orientation remain in use as the visitor approaches. Instance selection uses stable world coordinates and tree IDs.

## Rebuilding the assets

The processed assets ship with the project. To repeat the conversion from the repository root with Node.js 24, install the locked dependencies and a separate copy of Sharp. The script fetches the source files on the first run and caches them locally.

```sh
npm ci
tools=$(mktemp -d)
npm install --prefix "$tools" sharp@0.35.6
NODE_PATH="$tools/node_modules" node scripts/prepare-scans.cjs "${TMPDIR:-/tmp}/yosemite-scans"
```

The converter uses meshoptimizer 1.1.1 to reduce the meshes with UV and normal constraints. It writes 16-bit triangle indices, two 1024 px material sets for rock, one 1536 px set for wood and a 512 px granite detail map. All 13 files together occupy about 4.6 MiB.
