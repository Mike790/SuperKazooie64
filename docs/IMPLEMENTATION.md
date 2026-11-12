# Super Kazooie 64

Host: the supplied Lighthouse 1.2.2 source and the user's local Banjo-Kazooie assets.
Character source: the supplied Ghostship development source and the user's local SM64 assets.

## Two-day implementation order

1. Restore pinned build dependencies and build the untouched host.
2. Compile Ghostship's actual Mario action files, movement solver, math, and camera into an isolated module. Use original action constants and 30 Hz simulation.
3. Feed Banjo geometry into SM64's surface queries. Exchange controller state, position, facing, health, and attack state with Lighthouse.
4. Load Mario's own animations and model from the installed SM64 archive. Render him through Lighthouse.
5. Preserve Banjo actors, collectibles, map transitions, saves, and music; adapt their player-facing interactions.
6. Build a separate playable installation, exercise movement/camera/collectibles/enemies/transitions, and fix observed failures.

## Source integration points inspected

- `Ghostship-develop/src/game/mario.c`: original action dispatcher, inputs, animation selection, action initialization.
- `Ghostship-develop/src/game/mario_actions_{stationary,moving,airborne,submerged,automatic,object,cutscene}.c`: actual move implementations.
- `Ghostship-develop/src/game/mario_step.c`: ground/air quarter steps, gravity, slope response, ledges and walls.
- `Ghostship-develop/src/engine/surface_collision.c`: SM64 floor, ceiling and wall collision rules.
- `Ghostship-develop/src/game/camera.c`: Lakitu camera modes, smoothing, obstruction handling and C buttons.
- `Lighthouse-1.2.2/src/core2/ba/bsmethods.c::func_80295C14`: player update boundary.
- `Lighthouse-1.2.2/src/core2/nc/camera_nodemanager.c::ncCamera_update`: camera output boundary.
- `Lighthouse-1.2.2/include/core2/model.h`: Banjo triangle, vertex and collision grid formats.

The SM64 module is isolated to avoid collisions between the two games' original global symbols and N64 types. Port-specific hooks use vanilla defaults. Physics and action bodies come from the local Ghostship source, not a newly invented controller.

## Dependency provenance

Lighthouse tag 1.2.2 resolves to tag object `ae723795c88a56b3593acfada091001a60cba0fc`.
Its libultraship gitlink is `e175b95944fd41003246edaaef27c9b46b5e6fb2` (JeodC/libultraship).
Its Torch gitlink is `7f5d55f9de53f96e61c11399cb3066f8dd8e835e` (HarbourMasters/Torch).

The installed game archives and saves are private local inputs. They are excluded from version control and must not be included in a public source distribution.

## Validation status

See [progress.md](../progress.md) for verified milestones and open gameplay work.

## Build the Windows prototype

The staging script uses the local toolchain configured by `tools/env.ps1`. It expects MSVC and the Windows SDK, CMake, Ninja, Python, and vcpkg under `.tools`. Restore the pinned libultraship and Torch checkouts in the paths listed above and initialize their nested submodules. Keep the locally installed games in `BanjoKazooie-Lighthouse` and `SuperMario64-Ghostship`.

```powershell
.\tools\stage_playable.ps1
Start-Process .\playable\Lighthouse.exe -WorkingDirectory .\playable
```

The staging script builds Lighthouse with `SK64_TRANSPLANT` enabled, extracts Mario's model, animations and sound clips, and converts the legacy Banjo soundfonts when necessary. If the installed Banjo archive is missing, staging can reuse a compatible converted archive already under `playable`. The staged build has its own saves and configuration.

```powershell
. .\tools\env.ps1
cmake -S sm64 -B .build/sm64 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build .build/sm64
python tests/sm64_smoke.py
```
