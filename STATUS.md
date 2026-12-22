# Status

- Version: 0.4
- Branch: cjfx-v04-kill-relief-whisper
- Target: GTA SA Android 2.10, ARM64, AML.
- Added configurable KillReliefMultiplier; default 1.7 multiplies existing AML KillRelief settings.
- Attributed NPC deaths clear temporary pressure and reduce up to 100% of accumulated stress.
- Added player-driven vehicle reference tracking for 5 seconds; vehicle collision/accident deaths are attributed if the dead NPC records the vehicle as last damage entity or accident vehicle.
- Procedural formant-shaped whisper cue is now dominant (75% default probability) with higher gain and no attenuation.
- Whisper audio is allowed to finish its cue even if the visual episode ends; kill/death reset stops it immediately.
- Direct game test is still required for vehicle-kill attribution and actual device audio loudness.
