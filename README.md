# Yosemite Simulator

[Português](LEIA-ME.md) · [Download for Mac](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.7.0/Yosemite-2.7-macOS-arm64.zip) · [Watch Beneath the Canopy · 54 s · 60 fps](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.7.0/Yosemite-2.7.mp4)

[![The last sunlight on El Capitan above the Merced River, rendered in Yosemite Simulator](capturas/v2.7/merced.jpg)](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.7.0/Yosemite-2.7.mp4)

When I went to California, heavy snow kept me from visiting Yosemite. I kept wondering what it would feel like to stand under those cliffs, hear the falls and walk into the trees. So I built a way in.

**Yosemite Simulator 2.7** is a first-person exploration game for Apple Silicon Macs. Walk off the trail, ride through Curry Village and stop wherever you like. The valley runs offline, with a Brazilian Portuguese interface.

## A few places to stop

| Yosemite Creek · **4** | The pine grove · **0** |
| --- | --- |
| ![A black bear in the grass along Yosemite Creek](capturas/v2.7/creek-bear.jpg) | ![A gray squirrel eating on a fallen log](capturas/v2.7/squirrel.jpg) |
| Press **O** and watch the bear lower its nose to the grass. Across the river at **2**, look for another black bear with a cinnamon coat. | Wait by the fallen trunk. The squirrel feeds with both paws and can scramble up a pine. There’s another one by the path at **6**. |

**On foot, press O to follow an animal with your binoculars.** The binoculars keep the animal in focus while you stay in place. Scroll to zoom without losing the subject. Press **O** again to leave, or move the mouse to take over the framing. **B** puts the binoculars away. Animals move on their own, so their positions can change.

| El Capitan Meadow · **3** | Glacier Point · **7** |
| --- | --- |
| ![Mule deer among the lupines](capturas/v2.7/flowers.jpg) | ![Half Dome in the last light of the day](capturas/v2.7/glow.jpg) |
| Look for a flick of an ear above the flowers. Listen as a gust moves across the meadow, then follow a raven against the granite. | From daylight, press **T** once, then **G**. Watch the shadow climb Half Dome over the next 24 seconds. Press **G** again to hold the light. |

For the sound of the falls, follow the water upstream from **6** or jump to **9**. Turn toward the spray, watch the granite glisten and press **L** to wipe the lens. For a quieter ride, start at **8** and take the bike past the cabins at dusk.

## In motion

| A mule deer crossing the meadow · 0:12 | A cinnamon bear on the riverbank · 0:36 |
| --- | --- |
| ![Buck in mid-stride on the edge of the meadow](capturas/v2.7/deer-walk.jpg) | ![A cinnamon-colored black bear shifting its weight](capturas/v2.7/bear-walk.jpg) |

[Watch the details at half speed · 24 s · silent](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.7.0/Yosemite-2.7-details.mp4)

Follow one of the bear’s front paws. The shoulder rolls over it while it carries the bear’s weight. As the paw leaves the ground, the elbow bends and the long hairs on the shoulder trail the movement. At **0:18** in [the film](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.7.0/Yosemite-2.7.mp4), follow a fork in an oak up to the sunlit leaves. At **0:24**, look for the finer shoots bending under a pine bough.

## Play

Unzip the [Mac download](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.7.0/Yosemite-2.7-macOS-arm64.zip), move `Yosemite.app` to Applications and open it. Requires **macOS 14 or later on Apple Silicon**. The app has an ad hoc signature and has not been notarized by Apple. macOS may block the downloaded copy. You can also build from source below.

| Controls | In the native game |
| --- | --- |
| Click and move the mouse | Look around |
| W A S D · Shift · Space | Walk, run, jump |
| E · W · A/D · S or Space · R | Mount or dismount, pedal, steer, brake, ring the bell |
| 0 | Pinheiral, the pine grove above Tunnel View |
| G | Start or pause accelerated daylight |
| I | Toggle local indirect light |
| 1–3 | Tunnel View, Valley View, El Capitan |
| 4–6 | Yosemite Falls, Mirror Lake, Vernal Fall |
| 7–9 | Glacier Point, Curry Village, Mist Trail |
| M | Place a destination marker or travel anywhere on the map |
| O | Follow an animal on foot or stop following |
| B or scroll | Use binoculars or adjust the zoom up to 16× |
| T · V | Change the weather or mute the sound |
| L | Wipe the lens near a waterfall |
| C | Save a photograph in `~/Pictures/Yosemite` |
| F · H | Toggle fullscreen or hide the interface |
| Esc | Release the cursor, then open settings for render scale, volume, lens droplets and birdsong |

## Inside the valley

The native Metal renderer covers about 27 × 19 km around Yosemite Valley using [USGS elevation data](https://data.usgs.gov/datacatalog/data/USGS%3A77ae0551-c61e-4979-aedd-d797abdcde0e). The same ridges that break the skyline cast shadows across the valley, the haze and the reflected landscape. Nearby light scatters off the ground, foliage and cabin walls.

| Inside a valley oak | Under a pine bough |
| --- | --- |
| ![Sunlight filtering between the inner branches of an oak by Yosemite Creek](capturas/v2.7/oak-interior.jpg) | ![Needles and young shoots silhouetted against the sky](capturas/v2.7/pine-interior.jpg) |

Around 5.8 million trees have fixed positions. On nearby trees the trunk, branches and smaller shoots bend at different rates. Light filters through the crown according to the amount of wood and foliage above each branch. At a distance they blend into images. Oaks lose their leaves in snow. Two boulders and one fallen trunk use [Poly Haven scans from South Africa](SCANS.md). The animals are animated 3D models with local routines and individual reactions to the visitor.

This is an interpretation of part of the park. The plant and animal locations, water, trails and cabin exteriors are approximate. Some transitions in detail remain visible. For a real trip, consult the [National Park Service](https://www.nps.gov/yose/planyourvisit/index.htm).

## Build from source

On an Apple Silicon Mac with Xcode Command Line Tools installed, run

```sh
git clone https://github.com/felipelmc/yosemite-simulator.git
cd yosemite-simulator
./scripts/build-native.sh
open Yosemite.app
```

The build reconstructs and verifies the elevation grid and signs the app locally. See [rendering and test notes](REALISMO.md) for capture commands and measurements. The separate [web project](WEB.md) uses TypeScript and Three.js.

## Credits

This is an independent project. The National Park Service provided park references and field recordings. Additional assets come from the USGS, Wikimedia Commons, Mapzen and [Poly Haven](https://polyhaven.com/license). The films draw on photography by Nitesh Aggerwal, Steffen Schmitz, Jarek Tuszyński, Quentin Dr and Thomas Wolf (www.foto-tw.de), and wind recorded by Robert EA Harvey. The edits are available under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

See the [full asset credits and licenses](public/fontes.txt), [photo metadata](public/images/credits.json) and [software notices](public/licenses) for individual terms, original sources and adaptations.
