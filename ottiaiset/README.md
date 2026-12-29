# Öttiäiset

A sandbox demo: critters live in water and on land and evolve by natural selection. There is no
score and no fitness function. A critter that stays fed, breathing and uneaten long enough has
young, and their genes differ a little from its own. The texts are in Finnish.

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

## 3D

The sandbox opens in 3D (V switches to the flat view, `--2d` starts there). Each critter is one
skinned mesh over a skeleton built from its genes: `src/Rig.*` sets the bones for the body, fins,
head and up to eight legs of one to four joints, and solves the legs with the engine's two-bone
and FABRIK IK. Knees always fold upwards, and `thengine_ottiaiset_rig_tests` checks that legs
neither cross nor go through the body. L lines up twelve unlike critters of the world.

In 3D: drag to move, right drag to turn, wheel to come closer, click to select.

`assets/shaders/critter.vert` is the engine's skinning shader with a surface kind per vertex.
After changing it, rebuild `.spv` and `.dxil` as for `linkotahti`'s water shader (`vs_6_0`).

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
