# Linkotähti

A small arcade game and the engine's demo and test project for PAK assets, streamed music,
keyboard, mouse and gamepad input. Swing the orb on its rope through the enemies. The game's
own texts are in Finnish.

```bash
cmake -S . -B build-linux-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux-release --target linkotahti
./build-linux-release/linkotahti/linkotahti
```

Run from the repository root. Add `-DTHENGINE_USE_PAK_ASSETS=ON` to load from `paks/` instead of
loose files. `--autoplay` makes the game play itself. The option `BUILD_LINKOTAHTI` is on when
thengine is the top-level project and off when a game pulls it in.

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Move | WASD, arrows, right mouse button | left stick, d-pad |
| Reel in (release to sling) | space, shift, left mouse button | A, RB, RT |
| Pause | Esc, P | Start |
| Quit / to menu | Q | Back |
| Music / full screen | M / F11 | X / Y |

Sprites, sounds and music are generated: `python3 linkotahti/tools/make_assets.py`.
