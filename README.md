# Yosemite Simulator

[Português](LEIA-ME.md) · [Download for Mac](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1-macOS-arm64.zip) · [Short film · 30 s · 720p](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1-short.mp4) · [At Forest Pace · 54 s · 1080p60](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1.mp4)

[![Yosemite Simulator preview featuring Half Dome at sunset, a bike ride, mule deer and Vernal Fall](capturas/v2.9.1/preview.webp)](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1.mp4)

When I went to California, heavy snow kept me from visiting Yosemite. I kept wondering what it would feel like to stand under those cliffs, hear the falls and walk into the trees. So I asked Astra to build me a way in.

**Yosemite Simulator 2.9.1** is a first-person exploration game for Apple Silicon Macs. Walk off the trail, ride through Curry Village and stop wherever you like. The valley runs offline, with a Brazilian Portuguese interface.

## A few places to stop

| Yosemite Creek · **4** | The pine grove · **0** |
| --- | --- |
| ![A black bear in the grass along Yosemite Creek](capturas/v2.9/creek-bear.jpg) | ![A gray squirrel eating on a fallen log](capturas/v2.9/squirrel.jpg) |
| Press **O** and watch the bear lower its nose to the grass. Across the river at **2**, look for another black bear with a cinnamon coat. | Wait by the fallen trunk. The squirrel feeds with both paws and can scramble up a pine. There’s another one by the path at **6**. |

**On foot, press O to follow an animal with your binoculars.** The binoculars keep the animal in focus while you stay in place. Scroll to zoom without losing the subject. Press **O** again to leave, or move the mouse to take over the framing. **B** puts the binoculars away. Animals move on their own, so their positions can change.

| El Capitan Meadow · **3** | Glacier Point · **7** |
| --- | --- |
| ![Mule deer among the lupines](capturas/v2.9/flowers.jpg) | ![Half Dome in the last light of the day](capturas/v2.9/glow.jpg) |
| Look for a flick of an ear above the flowers. Listen as a gust moves across the meadow, then follow a raven against the granite. | From daylight, press **T** once, then **G**. Watch the shadow climb Half Dome over the next 24 seconds. Press **G** again to hold the light. |

For the sound of the falls, follow the water upstream from **6** or jump to **9**. Turn toward the spray, watch the granite glisten and press **L** to wipe the lens. For a quieter ride, start at **8** and take the bike past the cabins at dusk.

## In motion

| A mule deer crossing the meadow · 0:12 | A cinnamon bear on the riverbank · 0:36 |
| --- | --- |
| ![Mule deer with all four hooves off the ground](capturas/v2.9/deer-run.jpg) | ![Cinnamon-colored black bear in a clearing near the Merced](capturas/v2.9/bear-walk.jpg) |

[Watch the details at half speed · 24 s · silent](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1-details.mp4)

At **0:12** in [the film](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1.mp4), watch the herd scatter. The buck looks ahead of the turn, trots into the open and gathers its hind legs to bound. At **0:18**, walk toward an oak and look up into the branches. At **0:24**, ride under the pines in one continuous shot. At **0:36**, watch how the cinnamon bear shifts its weight over each planted paw as it picks up speed. At **0:42**, follow the squirrel from a fallen log to the bark of a pine.

## Play

Unzip the [Mac download](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.9.1/Yosemite-2.9.1-macOS-arm64.zip), move `Yosemite.app` to Applications and open it. Requires **macOS 14 or later on Apple Silicon**. The app has an ad hoc signature and has not been notarized by Apple. macOS may block the downloaded copy. You can also build from source below.

| Controls | In the native game |
| --- | --- |
| Click and move the mouse | Look around |
| W A S D · Shift · Space | Walk, run, jump |
| E · W · A/D · S or Space · R | Mount or dismount, pedal, steer, brake, ring the bell |
| 0 | Pinheiral, the pine grove above Tunnel View |
| ⌥ + 4 · ⌥ + 0 | Look up into the oak at Yosemite Creek or the pines at Tunnel View |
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
| ![Sunlight filtering between the inner branches of an oak by Yosemite Creek](capturas/v2.9/oak-interior.jpg) | ![Needles and young shoots silhouetted against the sky](capturas/v2.9/pine-interior.jpg) |

**Try ⌥ + 4 or ⌥ + 0 in daylight.** You can move freely from either viewpoint. Walk a few steps sideways and watch the nearest leaves move across the branches beyond them. Each nearby oak leaf has a stalk, a curved blade and an irregular lobed edge. Pine needles grow in clusters around the shoot, each with a tapered three-dimensional cross section.

Around 5.8 million trees have fixed positions. Within 19 m of a trunk, each leaf and needle has its own geometry, even deep inside the crown. As you back away, the finer edges soften and groups of three needles gradually converge on the same shoot. The foliage stays fully 3D out to 40 m. Textured clusters blend in between 40 and 64 m. Young pines bend aside as you pass, then spring back. Oaks lose their leaves in snow.

Two boulders and a fallen log use [Poly Haven scans from South Africa](SCANS.md). The animals travel within local ranges. Deer warn one another, scatter and regroup. Bears sniff the ground, slow down before a bend and take short steps to turn. A squirrel may pause with an acorn in its mouth before it bolts for cover.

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
