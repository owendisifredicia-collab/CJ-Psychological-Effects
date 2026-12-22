# Status

- Branch: cjfx-ultra-finish
- Target: GTA SA Android 2.10, ARM64, AML.
- The plugin now uses AML's built-in configuration interface.
- Ambient stress rises during play; player-attributed NPC kills reduce stress and clear damage pressure.
- Visual effects are 2D screen overlays; audio cues are synthesized and nonverbal.
- Ped-pool kill attribution is best-effort polling at 10 Hz.
- CI compilation is required after each source update. A successful Android build does not replace an in-game compatibility test.
