# Öttiäiset

A sandbox demo: critters live in water and on land and evolve by natural selection. There is no
score and no fitness function. A critter that stays fed, breathing and uneaten long enough has
young, and their genes differ a little from its own. The interface is in English.

```bash
cmake -S . -B build-linux-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux-release --target ottiaiset
./build-linux-release/ottiaiset/ottiaiset
```

`--seed N` repeats a world, `--warp S` runs `S` seconds of world time before showing it,
`--speed 1`..`6` sets the starting speed and `--follow` starts on a hunter. The option
`BUILD_OTTIAISET` is on when thengine is the top-level project and off when a game pulls it in.

| Action | Input |
| --- | --- |
| Pause / speed 1x to 64x | space / 1 to 6 |
| Zoom / move | mouse wheel / drag |
| Select a critter / a random one / a hunter | click / Tab / Shift+Tab |
| Follow it / let go | F / Esc |
| Whole world | C |
| Panel: genes, history, hidden | G |
| New world / full screen / quit | R / F11 / Q |

## Touch & browser

The top-edge on-screen toolbar works with both taps and mouse clicks, away from browser fullscreen exit prompts. In landscape on a phone or tablet:

- Tap a critter to inspect its genes, health, age and behaviour. **Find critter** chooses one to follow.
- Drag with one finger to move the camera; pinch with two to zoom. In 3D, twist two fingers to turn the view, or toggle **Orbit** and drag with one finger to rotate and tilt the camera.
- **Pause** stops evolution; **Speed** cycles 1×, 2×, 4×, 8×, 16×, 64×. The simulation may run below the requested speed on slower devices.
- **Follow**, **Deselect**, **Reset view**, **Panel**, **Line-up**, **2D/3D view**, **New world** and **Fullscreen** are available without a keyboard. Fullscreen depends on the host browser.

Keyboard shortcuts, genuine mouse drags and mouse wheel remain available. Canceled touches and gestures outside the canvas do not select a critter or activate a toolbar button.

Build the WebGPU version (activate the Emscripten SDK first):

```bash
./build_web.sh ottiaiset
python3 -m http.server -d build-web/ottiaiset 8000
```

Open `http://localhost:8000/ottiaiset.html`. Add `?2d` to start with the lighter flat view or `?seed=123` to repeat a world. If 3D shaders are unavailable, the aquarium falls back to 2D. Publishing requires HTTPS; to create an itch.io HTML ZIP, put `ottiaiset.html` at its root as `index.html` alongside `ottiaiset.js`, `ottiaiset.wasm` and `ottiaiset.data`.

## 3D

The sandbox opens in 3D (V switches to the flat view, `--2d` starts there). Each critter is one
skinned mesh over a skeleton built from its genes: `src/Rig.*` sets the bones for the body, fins,
head and up to eight legs of one to four joints, and solves the legs with the engine's two-bone
and FABRIK IK. Knees always fold upwards, and `thengine_ottiaiset_rig_tests` checks that legs
neither cross nor go through the body. L lines up twelve unlike critters of the world.

In 3D: drag to move, right drag to turn, wheel to come closer, click to select.

The WebGPU build reserves headroom in SDL's fixed 1 MiB per-slot uniform buffer: at most 192 visible critters use full skinning in each frame, prioritising the selected and nearest critters; the rest use lightweight coloured instances. This affects rendering only, not the population or evolution. Fast-forward also yields after roughly 8 ms of simulation work per browser frame (a single simulation step can exceed it). The web build uses standard-density rendering, so high-DPR phones do not multiply the size of the swapchain and depth buffers. Native rendering is unchanged.

`assets/shaders/critter.vert` is the engine's skinning shader with a surface kind per vertex.
After changing it, rebuild `.spv` and `.dxil` as for `linkotahti`'s water shader (`vs_6_0`), and run `python3 tools/build_wgsl.py ottiaiset/assets/shaders` for the WebGPU version.

## Genes

Every critter has the same seventeen, each from 0 to 1. `src/Body.h` turns them into a body.

| Gene | Effect | Price |
| --- | --- | --- |
| koko (size) | harder to eat, can eat the smaller, more storage, more mass | upkeep grows with the square, slower |
| pitkulaisuus (slender) | long body: wriggles well on its belly and swims a little better | |
| lihakset (muscle) | speed | energy, with the cube, times mass |
| jalkaparit (leg pairs) | 0 to 4; two or three balance best | weight and upkeep, drag in water |
| nivelet (joints) | 1 to 4 bones in a leg; more reach | upkeep for every bone |
| jalan pituus (leg length) | longer strides | weight, slow to swing |
| askeltiheys (rhythm) | quick steps or long slow ones; must suit the leg length | quick steps burn energy |
| evät (fins) | tail and side fins: faster in water | in the way on land |
| kidukset (gills) | lungs at 0, gills at 1: where it can breathe | in between it runs out of air in both |
| aisti (sense) | how far it sees | energy |
| lihansyönti (diet) | plants at 0, meat at 1 | in between gets little out of either |
| arkuus (fear) | how early it flees | time away from food |
| vesihakuisuus (habitat) | which element it heads for | |
| lisääntymiskynnys (fertility) | how full it must be to breed | |
| hoiva (care) | share of energy given to the young | |
| vaeltelu (wander) | how often it turns | |
| väri (hue) | colour only, so it shows family and drift | |

In water a critter swims. On land it walks or crawls, whichever its body does faster.

A child is a mutated copy of its mother, or a mix with a close relative standing nearby.

## Code

`src/Genome.h` and `src/Ecosystem.*` are plain C++ with no engine or drawing, so another game
can use them. `src/CritterArt.*` draws the genes on the body; legs plant their feet
and bend with the engine's IK (`thengine/animation/InverseKinematics.h`). The tests run the world without a
window; `thengine_ottiaiset_tests --report SEED SECONDS` prints how one develops.
