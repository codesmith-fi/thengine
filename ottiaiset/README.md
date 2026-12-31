# Öttiäiset

[Try in your browser](https://signalsanctum.itch.io/ttiiset) · [Engine API](../docs/API/README.md) · [Web deployment](../docs/Web.md)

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
| Toggle feeding mode | B / Feed button |
| Mark or remove favorite A / B | Z / X or Fav A / Fav B |
| Assisted breeding | Y / Breed pair |
| Collect selected specimen | K / Collect |
| Open or close your terrarium | T / Terrarium / Back to world |
| Whole world | C |
| Panel: genes, history, hidden | G |
| New world / full screen / quit | R / F11 / Q |

## Touch & browser

The top-edge on-screen toolbar works with both taps and mouse clicks, away from browser fullscreen exit prompts. In landscape on a phone or tablet:

- Tap a critter to inspect its genes, health, age and behaviour. **Find critter** chooses one to follow.
- Drag with one finger to move the camera; pinch with two to zoom. In 3D, twist two fingers to turn the view, or toggle **Orbit** and drag with one finger to rotate and tilt the camera.
- **Feed** enables optional feeding in either view. Tap or click the aquarium to scatter golden edible plant food; drag/pinch still navigates. Tap **Feed** again (or press B/Esc) to return to inspection. Food is eaten by plant-eating critters, expires after 35 simulated seconds, and has a separate cap of 96 pieces. The line-up is inspection only.
- **Fav A** and **Fav B** mark two different living critters. Inspect a critter and tap a slot to assign or replace it; tap the same slot again with that critter selected to remove it. Favorites are marked in pink (A) and mint (B) in both views. Deselect first and tap an occupied slot to inspect and follow that favorite. Slots are freed when their critters die and cleared on a new world.
- **Breed pair** (Y) creates one child from two living, distinct favorites, even if they are far apart. Both must be at least 6 world seconds old, with at least 40% energy and 35% oxygen. Each contributes energy and has a five-world-second assisted-breeding cooldown. Offspring inherit a mix of both genomes with normal mutations and spawn near the parent whose habitat best fits them. After birth, the camera follows the child and speed returns to 1x (pause stays paused). Parent IDs are visible in the inspector; detailed genealogy and trait wishes are not yet implemented. This action is optional and natural reproduction is unchanged.
- **Pause** stops evolution; **Speed** cycles 1×, 2×, 4×, 8×, 16×, 64×. The simulation may run below the requested speed on slower devices.
- **Follow**, **Deselect**, **Reset view**, **Panel**, **Line-up**, **2D/3D view**, **New world** and **Fullscreen** are available without a keyboard. Fullscreen depends on the host browser.

Keyboard shortcuts, genuine mouse drags and mouse wheel remain available. Canceled touches and gestures outside the canvas do not select a critter or activate a toolbar button.

## Your terrarium

Inspect a living critter in the wild world and press **Collect** (K) to keep a protected
specimen copy, including its genome, captured habitat, generation, age, parent IDs, source
seed and collection time. The original remains in the world: collecting does not alter
natural selection. A replay of the same seed, critter ID and genome counts as the same
specimen; divergent genomes can be collected separately.

**Terrarium** (T) opens a separate animated, flat gallery of up to 64 specimens, six per
page, even on devices without the 3D shaders. Tap a compartment to inspect all genes.
Use **Previous / Next** (Left/Right) to browse and **Remove** (Delete, twice within
five seconds) to remove a specimen from the collection. **Back to world** (T/Esc)
returns to the same camera and simulation; the wild world does not advance while the
gallery is open. The gallery is a protected collection, not a second breeding or
feeding simulation.

**Hide HUD** (H) hides world panels and selection markers; use **Show HUD**,
H or Esc to restore them. The Collect control displays **[x] Collected!** for a collected
specimen.

Select a specimen and use **Rename** (N) to give it a name (up to 24 printable Latin
characters, including Finnish letters). Save or cancel the edit; an empty name removes it.
Names are retained with the collection.

**Wish** (W) cycles optional breeding goals: blue with legs, reef glider, tiny
grazer, giant hunter, or many legs. When selected, the bottom hint shows the
exact gene thresholds, matching trait count (0–2) for the inspected creature
and favorites A/B, best assisted offspring and successful birth attempts.
A matching assisted birth marks the wish fulfilled and selects the newborn as
usual, ready to collect. Natural births and failed breed commands do not count.
The wishes do not influence genes, RNG, resources or reproduction. Progress is
session-local per wish, retained when switching goals and reset on New world;
cycling back to Off returns to passive observation. Collection saves are unchanged.

**3D habitat** (V in the collection) brings all collected specimens into a shared,
animated glass terrarium with land and water. Drag to rotate; right-drag or enable
**Pan** to move; pinch or use the mouse wheel to zoom. **Cinema Drift** (O) starts a slow,
automatic orbit and manual camera gestures stop it. Tap a creature to inspect it.
**Collection** returns to the list. The wild simulation stays paused in either view. World, collection, habitat and family tree use
separate engine GameStateManager states and HUD layers; each 3D scene clears color
and depth before drawing to avoid previous-frame trails.

Friendly fire is OFF by default. Enabling it requires a second, explicit confirmation.
Hunters can then eat grazers, permanently removing them from the saved collection.
Switching friendly fire off stops the losses; it does not restore lost specimens.
The session-only **Terrarium gossip** diary shows the three most recent confirmed meals
(up to eight retained), with each pet's name or specimen ID and the victim's generation.
It survives leaving the habitat but not restarting the application. Add or remove up to four colored corner lights;
**Light color** cycles the most recently added light through five colors. The lamps use
the engine's dynamic cone lights and a dedicated colored terrarium flare shader (when available), with an
optional **Abrams Approved / Flares: OFF** toggle. Lighting settings (lamp count, individual palette indices, next color and flares)
are automatically saved with the collection and restored on the next launch.

**Cinema Mode** (H) hides the habitat toolbar, labels, diary and inspector and starts
a slow orbit. Drag, pan or zoom to take manual camera control. Use **Show HUD**, H or
Esc to return, or O to resume the orbit. Cinema Mode is available only with Friendly
Fire OFF, so a hidden warning cannot allow unexpected permanent losses.

The wild world covers 3040 × 1680 units (about 38.5% more area). Both camera modes
constrain the visible region to the terrain; the 3D view also maintains ground clearance.
The same seed may generate a different terrain than older builds.

**Family tree** (J) is available for a selected wild critter or collected specimen,
including from the 3D habitat. Tap/click the child, a parent or a grandparent to
inspect their genome. Each gene shows the actual source parent A/B, with an
asterisk if mutated after inheritance. Birth records (including dead ancestors)
are kept in a bounded 32,768-record archive in the wild world. Collection snapshots
preserve up to two ancestral generations; unavailable information is labelled
unknown rather than guessed. A matching ancestor from the session meal diary is
marked "Meal logged". The simulation pauses in the tree and Back/Esc returns
to the previous view, preserving habitat camera and friendly-fire state.

The habitat uses a procedural undulating shoreline, colored terrain, rock and plant
clusters and a dedicated lightweight water shader with animated normals, periodic
droplet rings, depth color, shoreline foam and Fresnel-like grazing highlights.
There is no reflection render pass or extra simulation. If the water shader is
unavailable the habitat uses the standard translucent material.

The collection survives new worlds and is saved immediately on collection/removal/rename.
Native builds use the stable filename `terrarium.txt` in the game's writable preference directory
(`codesmith/ottiaiset`); browser builds use versioned local storage for the game's
origin (key `ottiaiset.terrarium`). Nothing is uploaded or synced to an account. Clearing site data, private
browsing or an itch.io origin change may lose access to a browser save. If storage
is denied, full, or an existing save is invalid, the aquarium still works and
indicates that changes are session-only. An invalid or newer-schema save is not overwritten.

### Collection save compatibility

The text save begins with `OTTIAISET_TERRARIUM <version>`; the current schema is **5**.
Version 1 entries migrate to version 2 without changing their genes or metadata, gaining
stable collection IDs that persist even if other specimens are removed. Version 3 adds
optional UTF-8 names encoded as hex; old entries start unnamed without losing their IDs.
Version 4 adds gene inheritance masks and ancestor snapshots. Versions 1–3 retain
all existing data, including parent IDs, with unknown inheritance details.
Version 5 adds saved lighting settings; older collections receive the original
default two lights and enabled flares. Friendly Fire is never persisted. A version 1 file/key
at the old versioned location is retained untouched when migrated to the stable location.
Before upgrading an old schema already at the stable location, the original bytes are saved
to a distinct versioned backup. If backup or migration fails, the original remains intact.

For future schema changes, keep the same filename/key, increase `Terrarium::kSaveVersion`,
extend the version-specific decoder and migration, preserve all old fields, and retain
old-format fixtures in `TerrariumTests.cpp`. Test load -> migrate -> save -> reload,
including unknown future versions, malformed data and storage failures. Never silently
initialize over an unreadable or newer save.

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
| Size | harder to eat, can eat the smaller, more storage, more mass | upkeep grows with the square, slower |
| Slenderness | long body: wriggles well on its belly and swims a little better | |
| Muscle | speed | energy, with the cube, times mass |
| Leg pairs | 0 to 4; two or three balance best | weight and upkeep, drag in water |
| Joints | 1 to 4 bones in a leg; more reach | upkeep for every bone |
| Leg length | longer strides | weight, slow to swing |
| Step rate | quick steps or long slow ones; must suit the leg length | quick steps burn energy |
| Fins | tail and side fins: faster in water | in the way on land |
| Gills | lungs at 0, gills at 1: where it can breathe | in between it runs out of air in both |
| Sense | how far it sees | energy |
| Diet | plants at 0, meat at 1 | in between gets little out of either |
| Fear | how early it flees | time away from food |
| Habitat | which element it heads for | |
| Fertility | how full it must be to breed | |
| Care | share of energy given to the young | |
| Wander | how often it turns | |
| Hue | colour only, so it shows family and drift | |

In water a critter swims. On land it walks or crawls, whichever its body does faster.

A child is a mutated copy of its mother, or a mix with a close relative standing nearby.

## Code

`src/Genome.h` and `src/Ecosystem.*` are plain C++ with no engine or drawing, so another game
can use them. `src/CritterArt.*` draws the genes on the body; legs plant their feet
and bend with the engine's IK (`thengine/animation/InverseKinematics.h`). The tests run the world without a
window; `thengine_ottiaiset_tests --report SEED SECONDS` prints how one develops.
