# Linkotähti

[Try in your browser](https://signalsanctum.itch.io/linkothti) · [Engine API](../docs/API/README.md) · [Web deployment](../docs/Web.md)

A small game and the engine's demo and test project for PAK assets, streamed music, keyboard,
mouse, gamepad and touch input, `VectorBatch`, `PostProcessBloom` and 2D physics. The game UI
is in English. It has two modes:

- **Arcade:** swing the Glenz star on its rope through waves of jellies.
- **Puzzle:** throw the star from a fixed launcher. The rope catches on posts, a valve fills a
  tank that lifts a float switch (`ParticleFluid2D`, drawn as one surface by a metaball shader), and jellies (`SoftBody2D`) block the way.
  Jelly bumpers fling the star away, goo balls stick to posts and each other, and three or more
  balls of one colour burst when the star hits them. Only a thrown star lights switches (a goo
  switch takes a goo ball), and each level has a par of throws.

```bash
cmake -S . -B build-linux-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux-release --target linkotahti
./build-linux-release/linkotahti/linkotahti
```

Run from the repository root. Add `-DTHENGINE_USE_PAK_ASSETS=ON` to load from `paks/` instead of
loose files. `--autoplay` makes the arcade game play itself and `--autoplay-puzzle [level]`
plays the known puzzle solutions. The option `BUILD_LINKOTAHTI` is on when
thengine is the top-level project and off when a game pulls it in.

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Move | WASD, arrows, right mouse button | left stick, d-pad |
| Reel in (release to sling) | space, shift, left mouse button | A, RB, RT |
| Pause | Esc, P | Start |
| Quit / to menu | Q | Back |
| Music / full screen | M / F11 | X / Y |

In the puzzle mode:

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Aim | mouse, or A/D turn and W/S power (Shift: fine) | left stick, d-pad |
| Throw, or call the star back | left click, space, Enter | A |
| Throw goo instead of the star (level 4) | G, right click | LB |
| Restart level | R | B |
| Jump to a level | 1–5 | |
| To menu | Esc, Q | Start, Back |

The dotted line shows the first two seconds of the throw, and a gold ring marks what it would
light.

### Touch controls (tablets)

Tap a mode in the title menu. Landscape orientation is recommended. Keyboard, mouse and gamepad
controls remain available.

- **Arcade:** left on-screen stick to move, hold **Reel** with a second finger and release it to sling. **Pause** opens the pause menu.
- **Puzzle:** drag to aim, release to throw or recall the star. **Restart**, **Menu** and (when available) **Goo** are independent touch buttons. A canceled or out-of-canvas aim gesture does not throw the star.
- **Paused/Game over:** tap **Resume** / **Play again**, or **Menu**.

Levels are in `src/Puzzle.cpp`. After changing one, run
`thengine_linkotahti_puzzle_tests --solve` to search for throws that solve it, and put them in
`Puzzle::solution`.

## In the browser

`./build_web.sh` (with an Emscripten SDK activated) builds a WebGPU version into
`build-web/linkotahti/`; serve those files from any static web server. It needs a browser with
WebGPU. `?kentta=4` in the address plays the known solutions from that level on. The high score is
kept in the browser.

### Browser release smoke test

Test the published itch.io embed with a fresh browser profile, without experimental flags:

| OS | Browser | Expected |
| --- | --- | --- |
| Windows | Chrome / Edge stable | Title screen and playable game on supported GPUs |
| Windows | Firefox stable | Title screen and playable game on supported GPUs |
| Linux | Chrome stable | Game or clear WebGPU compatibility message (GPU, driver and X11/Wayland matter) |
| Linux | Firefox stable | Game or clear WebGPU compatibility message (depends on browser support) |
| Android tablet | Chrome stable | Game or compatibility message; verify touch controls when supported |
| iPad | Safari | Game or compatibility message; verify touch controls when supported |

For successful starts, check input, audio after interaction and high-score persistence after reload.
For failures, record the browser version, GPU, driver, X11/Wayland (Linux), console messages and
whether the page was embedded or standalone. An unsupported WebGPU configuration is not itself
a game bug, but a blank screen instead of an explanation is. See the [implementation status](https://github.com/gpuweb/gpuweb/wiki/Implementation-Status).

On a physical tablet, use two fingers simultaneously (move and reel), release each independently,
drag out of the canvas and back, interrupt a drag by switching apps/tabs, and verify that menu taps
never perform a second action. Also test drag-to-aim and release-to-throw in every puzzle level,
including the Goo toggle, portrait/landscape rotation and returning to the desktop controls.

Run the shell's simulated browser checks with `node --test linkotahti/tests/WebShellTests.cjs`
from the repository root. This is not a substitute for testing the actual published build.

The web build reads `.wgsl` shaders from the `assets_web` folders. After changing any GLSL shader, run
`python3 tools/build_wgsl.py` next to rebuilding its `.spv` and `.dxil`.

The sprites, sounds and music are generated: `python3 linkotahti/tools/make_assets.py`.

After changing `assets/shaders/water.frag`, rebuild its `.spv` (`glslangValidator -V`) and `.dxil`
(`spirv-cross --hlsl --shader-model 60`, then `dxc -T ps_6_0 -E main`).
