# Status

- Version: 0.9
- Branch: cjfx-v09-face-png-kill-voice
- Target: GTA SA Android 2.10, ARM64, AML.
- Face PNG now uses the explicit RenderWare RtPNGImageRead decoder rather than extension-dependent RwImageRead.
- Asset lookup checks beside the loaded .so and two parent directories; missing-file lookups retry every two seconds.
- Loader diagnostics use Android log tag CJFX.
- Face texture is set to linear filtering and clamp addressing.
- Audio cue is synthesized voiced speech for the word “kill” on every hallucination episode when AudioEffects is enabled; nonverbal radio-like fallback cues were removed.
- Preserves stress accumulation, damage pressure, vignette behavior, kill relief, vehicle attribution, episode timing, and existing configuration keys.
- CI build/core tests must pass. Target-device testing is still required for PNG decoding, GPU texture creation, alpha blending, HUD rendering, speech intelligibility, and audio routing.
