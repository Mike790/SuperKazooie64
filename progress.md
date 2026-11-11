# Super Kazooie 64 progress

## 2026-11-11 · Windows host and standalone SM64 runtime

- Restored Lighthouse 1.2.2's pinned dependencies and built the Windows host.
- Built `SK64Mario.dll` from the supplied Ghostship movement, action, collision, and Lakitu camera code. The adapter loads 209 Mario animations extracted locally from the installed SM64 archive.
- The standalone smoke test passed idle, running, held and tapped jumps, long jumps, and ground pounds on a test floor. Held and tapped jumps peaked at 242 and 96.5 units. The test also checked that camera position and focus remained finite.
- The next milestone is to drive Mario through live Banjo map collision and connect Lakitu to Lighthouse's viewport. The playable character model and gameplay parity still need verification.
