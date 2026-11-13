# Super Kazooie 64 progress

## 2026-11-13 · Windows x64 release

- Packaged a prebuilt Lighthouse executable and SM64 runtime for the v0.1.0 preview. `Play.cmd` prepares local game data with the bundled tools and launches the game.
- Verified asset setup, Banjo archive import, and game startup from a freshly extracted ZIP. The bundled converter also generated both sound banks from legacy Banjo data.

## 2026-11-13 · Closed doors and room-entry animations

- Mario's wall checks now sweep against live Lighthouse props, including moving doors. In Gobi's Valley, the closed Sun Door stopped Mario. After the door opened, the same input took him through the normal entrance into the Memory Game pyramid.
- Restored Mario's vertical animation translation during scripted movement and added floor clearance for room entrances. Checked the entry sequence in the Memory Game pyramid and verified that Mario lands and stays grounded on Gobi's Valley's sloped Flight Pad.
- The standalone smoke tests cover host wall collision with a closed and open doorway, raised-floor landing, and the scripted pose's root height.

## 2026-11-13 · Talon Trot slopes, pads, and door thresholds

- Restored Banjo’s original slope flags. In Mumbo’s Mountain, Banjo slid back down a Talon Trot slope on foot and climbed the same slope with Talon Trot. Mario also climbed it with his own moveset.
- Added Lighthouse’s floor collision to Mario’s movement queries so raised props can support him. An isolated run verified that Mario landed and stayed grounded on the Shock Spring Pad in Treasure Trove Cove.
- Corrected Mario’s draw height when a scripted walk puts him below a doorway floor. The test recorded the correction outside Banjo’s house and verified that Mario could enter the house normally. The standalone smoke test also passed the raised-floor landing and doorway clearance cases.

## 2026-11-11 · Switch between Mario and Banjo

- Press the mapped N64 L button during normal movement to switch characters. The staged controls map it to E on keyboard and the left bumper on gamepad. Holding the button triggers one swap. Lighthouse’s L+R dialog skip still works.
- Mario uses the transplanted movement, attacks, and sound cues. Banjo uses the original Lighthouse player, model, and sound effects. Both share the current save and Banjo’s camera, and the selection carries across map transitions for the session.
- An isolated run verified Banjo’s claw swipe and sound, Mario’s punch and sound, swapping during a jump, and retaining Banjo across the transition into his house.

## 2026-11-11 · Attacks, Jiggy puzzles, and Banjo’s camera

- Restored Lighthouse’s Banjo camera and fed its view direction into Mario’s original movement code. Mario still uses the imported moves and sound cues.
- Routed attack contact into Lighthouse’s enemy and breakable handlers. A live test defeated a Grublin and broke a Quarrie rock with punches. Ground pound now preserves impact contact and uses Banjo’s impact radius. A live ground pound pressed the Mumbo’s Mountain witch switch.
- Passed pending Jiggy pickups to the host celebration and restored the floor probe used by puzzle podiums. In a live test, Mario collected the lair Jiggy, finished the celebration, and spent the piece to complete the Mumbo’s Mountain puzzle.
- Reduced Mario’s rendered size and wall and ceiling clearances by 10 percent. Mario’s model now uses the host’s render position during scripted transitions. A live test entered Banjo’s house through its front door, and the smoke test passed a low-clearance doorway.
- The live tests used a separate executable and skipped cutscenes. The playable executable uses normal file select and player input.

## 2026-11-11 · Restored manual play in the staged build

- The previous staging run reused two compiled objects from the bridge test after the source files were restored with older timestamps. Those objects retained the scripted walk and teleport.
- Recompiled both files, replaced the staged executable, and verified that the new binaries contain none of the test diagnostics. The rebuilt executable opened at file select and held Mario at the same position in Spiral Mountain past the old script’s movement and warp timing. The standalone movement and camera smoke tests passed.

## 2026-11-11 · Bridge traversal, damage poses and Mario audio

- Recorded Mario’s model matrices in Lighthouse’s frame interpolation. Small host position corrections now move Mario and Lakitu without restarting their state, and Lakitu eases back out after an obstruction clears.
- Kept Mario’s model visible during host-driven gameplay states. An isolated Spiral Mountain test triggered the host’s hurt state and rendered Mario’s original knockback animation.
- Mixed 97 cues extracted from the local Ghostship archive into Lighthouse’s audio output. Live diagnostics accepted Mario’s jump voice, takeoff, landing, and footstep cues. Lighthouse’s master and effects volume controls apply to the Mario clips.
- Unlocked Banjo’s full moveset for progression and marked the Spiral Mountain tutorial complete. Fixed the imported floor query to select the highest valid floor at Mario’s position when triangles overlap. From the bridge approach, scripted stick input ran Mario across the deck and through the original entrance trigger and cutscene into Gruntilda’s Lair.
- Rebuilt the staged Windows prototype with normal file select. The standalone smoke test covers movement, camera, sound events, the hurt pose, and overlapping floors. Audio cue coverage is selective, and full-game progression and frame pacing across hardware remain open.

## 2026-11-11 · Private GitHub repository

- Created the private `Mike790/SuperKazooie64` repository for source checkpoints. Use `codex/sm64-transplant` for the current development branch.
- Installed game data, generated archives, builds, and saves stay in ignored local directories.

## 2026-11-11 · Larger maps and normal save startup

- Extended the SM64 collision grid to cover Banjo's signed 16-bit map coordinates. The smoke test verified a floor at `(19000, 0, 19000)` and a clean rejection of a spawn outside the loaded floor.
- Kept Lighthouse's button and stick locks in the input path, including its transition lock. The adapter hands control back to Lighthouse when SM64 cannot resolve a floor.
- Verified Mario rendered after starting a fresh save and completing the original intro into Spiral Mountain. A separate fresh-save test with Lighthouse's Skip Spiral Mountain Tutorial setting enabled entered Gruntilda's Lair and rendered Mario there. The local prototype opens at file select.
- A scripted warp from Spiral Mountain to Mumbo's Mountain rebuilt the collision data for the new map and reached its opening scene. Progression through the intervening doors and objectives still needs testing.

## 2026-11-11 · Mario renders in Spiral Mountain

- Extracted the original high-poly Mario model, its textures and lights, and the 20-joint skeleton from the installed Ghostship archive. Lighthouse now draws Mario with poses sampled from the imported SM64 animations.
- Connected the original SM64 attack classification to Banjo hitbox categories, including the Beak Buster category for ground pounds. Enemy and switch behavior still needs in-game testing.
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
