# Super Kazooie 64 progress

## 2026-11-11 · Mario renders in Spiral Mountain

- Extracted the original high-poly Mario model, its textures and lights, and the 20-joint skeleton from the installed Ghostship archive. Lighthouse now draws Mario with poses sampled from the imported SM64 animations.
- Connected the original SM64 attack classification to Banjo hitbox categories. Ground pounds reach the host's Beak Buster handlers. Enemy and switch behavior still needs in-game testing.
- Fed SM64's field-of-view updates into Lighthouse. A sight-line check pulls the camera in when Banjo map geometry blocks Lakitu's view. The camera can get close to Mario near walls.
- The direct-boot Spiral Mountain test displayed Mario and exercised running, jumping, ground pounding, and a C-left camera input. The test recorded original SM64 action and animation frames in the live map.
- Run `tools/stage_playable.ps1` from the prepared workspace to build and stage the prototype. The local launcher is `playable/Lighthouse.exe`. Rendering currently uses the default cap, face, and hand branches. Dynamic platforms, cross-map progression, and exact behavioral parity remain open.

## 2026-11-11 · Spiral Mountain movement and camera integration

- Built Lighthouse with the SM64 adapter enabled. The adapter imports static Banjo map triangles, steps Mario at 30 Hz, and feeds Lakitu's position and focus into Lighthouse's dynamic viewport. Lighthouse retains control of attract demos and non-idle scripted player states.
- Migrated the installed Banjo archive's legacy soundfonts with the pinned Torch converter. It emitted 402 sound-effect entries and 228 instrument sound entries from the local data. The staging script rebuilds the local test installation from the installed archives.
- A direct-boot test in Spiral Mountain loaded 5,590 collision surfaces. Scripted input triggered SM64 running and jumping, and the character landed on the map. The test verified viewport rendering in the level. Camera clipping near geometry remains visible.
- Lighthouse currently draws the Banjo model. Mario rendering, dynamic object collision, player-facing interactions, map traversal and exact gameplay parity remain open.

## 2026-11-11 · Windows host and standalone SM64 runtime

- Restored Lighthouse 1.2.2's pinned dependencies and built the Windows host.
- Built `SK64Mario.dll` from the supplied Ghostship movement, action, collision, and Lakitu camera code. The adapter loads 209 Mario animations extracted locally from the installed SM64 archive.
- The standalone smoke test passed idle, running, held and tapped jumps, long jumps, and ground pounds on a test floor. Held and tapped jumps peaked at 242 and 96.5 units. The test also checked that camera position and focus remained finite.
- The next milestone is to drive Mario through live Banjo map collision and connect Lakitu to Lighthouse's viewport. The playable character model and gameplay parity still need verification.
