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

## Genes

Every critter has the same twelve, each from 0 to 1.

| Gene | Effect | Price |
| --- | --- | --- |
| koko (size) | harder to eat, can eat the smaller, more storage | upkeep grows with the square, slower |
| lihakset (muscle) | speed | energy, with the cube |
| evät (fins) | legs at 0, fins at 1: speed on land or in water | half of each is worse than either |
| kidukset (gills) | lungs at 0, gills at 1: where it can breathe | in between it runs out of air in both |
| aisti (sense) | how far it sees | energy |
| lihansyönti (diet) | plants at 0, meat at 1 | in between gets little out of either |
| arkuus (fear) | how early it flees | time away from food |
| vesihakuisuus (habitat) | which element it heads for | |
| lisääntymiskynnys (fertility) | how full it must be to breed | |
| hoiva (care) | share of energy given to the young | |
| vaeltelu (wander) | how often it turns | |
| väri (hue) | colour only, so it shows family and drift | |

A child is a mutated copy of its mother, or a mix with a close relative standing nearby.

## Code

`src/Genome.h` and `src/Ecosystem.*` are plain C++ with no engine or drawing, so another game
can use them. `src/CritterArt.*` draws the genes on the body; legs plant their feet
and bend with the engine's two-bone IK (`thengine/animation/InverseKinematics.h`). The tests run the world without a
window; `thengine_ottiaiset_tests --report SEED SECONDS` prints how one develops.
