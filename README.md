# Yosemite Simulator

[Português](LEIA-ME.md) · [Download for Mac](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3-macOS-arm64.zip) · [Compare 2.2 and 2.3](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3.html) · [Light in the valley · 36 s](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3.mp4) · [Valley tour · 54 s](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.1.0/Yosemite-Simulator.mp4) · [All releases](https://github.com/felipelmc/yosemite-simulator/releases)

[![Vernal Fall from the foot of the granite steps in the native game](capturas/v2.3/place5.jpg)](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3.mp4)

When I went to California, heavy snow kept me from visiting Yosemite. I kept wondering what it would feel like to stand under those cliffs, hear the falls and walk into the trees. So I built a way in.

Yosemite Simulator is a first-person exploration game for Apple Silicon Macs. Walk off the trail, ride through Curry Village, or follow the sound of the Merced River. There’s no timer or prescribed route. Everything runs offline. The interface is in Brazilian Portuguese.

## A closer look · 2.3

[Download the interactive comparison](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.3.0/Yosemite-2.3.html) and open the file in a browser. Drag the divider across eight matching views rendered in Metal. The viewer works offline. The game runs as a native Mac app.

| At the river | At the end of the day |
| --- | --- |
| ![Low shrubs and reflections at Valley View](capturas/v2.3/place1.jpg) | ![Cabins seen from the bike at dusk](capturas/v2.3/camp.jpg) |
| **2 · Valley View** — Look across the water. The shrubs now continue along the far bank, and the reflection reaches both edges of the frame. | **8 · Curry Village** — Press **T** at midday and ride past the porches. Curtains, lights and gear vary from cabin to cabin. |

At **6**, follow the broken granite steps to Vernal Fall. Water spills over the lip in separate streams. Foam gathers around the rock ledges. Press **9** to skip to the spray.

## Wind and water

Start at **3** and look down. Watch the breeze travel across the meadow before it reaches the branches. Walk through the grass and turn around to see the stems spring back. At **5**, walk straight into the shallows. The ripples follow your footsteps, even with the sound muted.

At **9**, look across the wet boulders toward Vernal Fall. Face the spray, then turn away. The roar moves to the other side of your headphones. Water already on the lens keeps sliding. Press **L** to wipe it or switch off *Gotas na lente* in settings.

![Snow between the cabins and tracks in Curry Village](capturas/v2.2/snow.jpg)

Try **8** in daylight, press **T** twice and walk a few steps. Turn around. The snow that once kept me from seeing Yosemite now holds my footprints.

## A first visit

| | |
| --- | --- |
| ![A close look at the spray and granite below Vernal Fall](capturas/v2.3/place8.jpg) | ![Riding past the wooden cabins](capturas/v2.1/bike.jpg) |
| **6 · Vernal Fall** — Walk upstream on the left bank of the image. Press **9** to start in the spray at the foot of the falls. | **8 · Curry Village** — Press **E** to get on your bike. Ring the bell with **R** as you pass the cabins. |
| ![Canvas tents and camp chairs](capturas/v2.3/tents.jpg) | ![Half Dome catching the last light of the day](capturas/v2.1/evening.jpg) |
| **T · Seasons** — Cycle through daylight, dusk and snowfall. Watch snow collect on the tent roofs. | **7 · Glacier Point** — Press **H** to hide the interface, then use **B** to look across at Half Dome. |

## Play

The native build requires **macOS 14 or later** and **Apple Silicon**. Unzip the [Mac release](https://github.com/felipelmc/yosemite-simulator/releases/tag/v2.3.0), move `Yosemite.app` to Applications and open it. This is an ad hoc signed, unnotarized build. macOS may block a copy downloaded from the internet. You can also build it locally using the instructions below.

The [portable web edition](https://github.com/felipelmc/yosemite-simulator/releases/download/v2.1.0/Yosemite-Web.zip) runs in Chrome with WebGL 2. Unzip it and open `Yosemite.html`. It preserves the original seven photographic viewpoints and walking mode. The bicycle, cabins, close waterfall approach and higher-resolution terrain are exclusive to the native edition.

| Controls | In the native game |
| --- | --- |
| Click and move the mouse | Look around |
| W A S D · Shift · Space | Walk, run, jump |
| E · W · A/D · S or Space · R | Mount or dismount, pedal, steer, brake, ring the bell |
| 1–3 | Tunnel View, Valley View, El Capitan |
| 4–6 | Yosemite Falls, Mirror Lake, Vernal Fall |
| 7–9 | Glacier Point, Curry Village, Mist Trail |
| M | Place a destination marker or travel anywhere on the map |
| B or scroll | Use binoculars or adjust zoom |
| T · V | Change the weather or mute the sound |
| L | Wipe the lens near a waterfall |
| C | Save a photograph in `~/Pictures/Yosemite` |
| F · H | Toggle fullscreen or hide the interface |
| Esc | Release the cursor, then open settings for render scale, volume, lens droplets and birdsong |

## How the valley works

![Pines on the hillside below Tunnel View](capturas/v2.3/woods.jpg)

- **Terrain.** A roughly 27 × 19 km section of Yosemite Valley and its surroundings uses [USGS elevation data](https://data.usgs.gov/datacatalog/data/USGS%3A77ae0551-c61e-4979-aedd-d797abdcde0e) sampled on a two-metre grid. Concentric terrain meshes cover the foreground and distant ridgelines. Six viewpoints blend photographic detail into the granite.
- **Forest.** Roughly 5.8 million trees have stable world positions. Nearby trunks and branches, young pines, ferns, exposed roots, fallen wood and patches of leaf litter add close-up detail. Individual features fade according to camera distance. Distant trees use simplified geometry.
- **Water.** The renderer draws a reflected view of the landscape. Moving layers of water, rapids, drifting spray and directional audio bring the approach to Vernal Fall to life.
- **Village.** The cabin exteriors, canvas tents, porches and picnic tables are an interpretation of [Curry Village](https://www.nps.gov/places/000/curry-village.htm). Buildings have no interiors.

The scenery is approximate. Vegetation and water are simulated, some detail transitions remain visible, and the map covers only part of the national park. In-game cycling and terrain traversal are unconstrained by real park rules. For a real visit use the [National Park Service guide](https://www.nps.gov/yose/planyourvisit/index.htm).

## Build from source

On an Apple Silicon Mac with Xcode Command Line Tools installed, clone the repository and run the following commands. The build restores the elevation grid from five compressed parts, checks its SHA-256 digest and signs the app locally.

```sh
git clone https://github.com/felipelmc/yosemite-simulator.git
cd yosemite-simulator
./scripts/build-native.sh
open Yosemite.app
```

The native code uses Objective-C++, AppKit, Metal and AVFoundation. The processed assets are included in the repository. There is no external game engine or network service to configure.

<details>
<summary>Rendering checks, demo recording and web build</summary>

```sh
out="$(mktemp -d)"
game=./Yosemite.app/Contents/MacOS/Yosemite
"$game" --render "$out"
"$game" --test "$out"
"$game" --elements "$out"
"$game" --continuity
"$game" --benchmark
```

The checks capture the nine starting points, test movement to the waterfall, riding and braking, exercise the map and audio resources, and compare frames across 16 scenery cell boundaries with a moving and a stationary camera. The elements test checks gust strength, spray exposure and water contact, then saves images of the effects. The benchmark measures six scenes offscreen at 2560 × 1080.

Run `./scripts/weather-reel.sh` with Node.js and FFmpeg (with drawtext and libx264) to capture six scripted passes in Metal. The offline stereo mix uses the wind, exposure, direction and foot contacts recorded for every frame. `./scripts/demo.sh` records the longer valley tour with the current renderer. Both export 1920 × 1080 at 30 fps.

To recreate the comparison, run both `--render` and `--elements` with each native version in separate output directories. Pass them to `node scripts/compare.mjs /path/to/2.2 /path/to/2.3`. The standalone HTML contains the original JPEG frames.

For the TypeScript and Three.js edition, use Node.js 24 and `npm ci`, then `npm run dev`. Run `npm test` with Chrome installed to build and test the offline HTML file.

</details>

## Credits

This is an independent project. The National Park Service provided park references and field recordings. Additional assets come from the USGS, Wikimedia Commons, Mapzen and [Poly Haven](https://polyhaven.com/license). The films draw on photography by Nitesh Aggerwal, Steffen Schmitz, Jarek Tuszyński, Quentin Dr and Thomas Wolf (www.foto-tw.de), and wind recorded by Robert EA Harvey. The edits are available under [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).

See the [full asset credits and licenses](public/fontes.txt), [photo metadata](public/images/credits.json) and [software notices](public/licenses) for individual terms, original sources and adaptations.

[Notas de realismo, referências e testes em português](REALISMO.md)
