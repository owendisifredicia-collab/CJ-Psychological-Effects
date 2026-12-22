# CJ Psychological Effects v0.9 — ARM64 AML

Psychological-horror plugin for GTA San Andreas Android 2.10 (ARM64) using AML.

## Release changes

**v0.9 — PNG decoder and spoken whisper fix**
- Reads the image with RenderWare's explicit RtPNGImageRead callback instead of relying on RwImageRead extension registration.
- Searches beside the loaded .so and up to two parent folders, retries lookup when the asset is not yet readable, and logs loader failures under Android log tag CJFX.
- Replaces filtered-noise whisper audio with an original synthesized spoken word: “kill”. Other radio-like noise cues are removed; a failed whisper chance roll is silent.


**v0.8 — PNG crash fix**
- Fixed the v0.7 crash caused by passing an absolute PNG filepath to `CSprite2d::SetTexture`. That method resolves texture names from the active TXD; it does not load a filesystem image.
- The new path reads the PNG through RenderWare, validates its dimensions and depth, creates a raster and texture, then attaches the valid `RwTexture` to the HUD sprite.
- PNG loading runs during the game-process event after renderer initialization, not from the HUD draw callback.
- If the PNG is missing or cannot be decoded, the photo overlay is disabled rather than drawing an invalid texture.

**v0.7 — Photo-textured faces**
- Replaced geometric faces with a grayscale photo-textured hallucination overlay.
- The empty center/background is faded to transparency, leaving the two face apparitions.
- The overlay can partially cover gameplay during stress episodes.
- Keep a file named exactly `cjfx_faces_overlay.png` beside `libCJPsychologicalEffects.so`. The loader also checks the parent folders for one-level-per-mod AML layouts.

**v0.6 — Abstract face hallucinations**
- Replaced the human-shaped shadow silhouettes with abstract face apparitions.
- One to four faces appeared according to accumulated stress, with asymmetrical features, drift, and flicker.

**v0.5 — Zero-floor vignette**
- Removed the fixed minimum alpha from the vignette and wash, so stress at zero produces no permanent dark border.
- After an attributed kill, opacity is reset to zero.

**v0.4 — Kill relief, vehicle attribution, and whisper**
- Added a configurable kill-relief multiplier to existing AML configurations.
- Vehicle deaths are attributed when CJ was the actual driver and the victim records the vehicle as its last damage entity or accident vehicle.
- Added a procedural, nonverbal whisper-like sound. It is not a recorded human voice or spoken dialogue.

## Installation

The complete v0.8 package contains two required files:
- `libCJPsychologicalEffects.so`
- `cjfx_faces_overlay.png`

Place both files in the same AML mod folder. Do not rename them. Back up the previous version before replacing it.

If the PNG is missing or unsupported, the photo overlay stays disabled; the remaining stress, vignette, and audio systems remain available.

## Configuration

AML creates or updates the configuration for `net.cj.psychologicaleffects`.

| Section | Key | Default | Meaning |
|---|---|---:|---|
| General | Enabled | true | Enables the mod |
| General | VisualEffects | true | Enables visual effects |
| General | AudioEffects | true | Enables audio effects |
| Visuals | AbstractFaces | true | Enables the photo face overlay |
| Visuals | ScreenInterference | true | Enables screen-band interference |
| PsychologicalEffects | KillRelief | 0.60 | Base stress reduction per attributed kill |
| PsychologicalEffects | KillReliefMultiplier | 1.7 | Multiplies the base kill relief |
| PsychologicalEffects | WhisperChancePercent | 75 | Chance an episode speaks “kill”; otherwise that episode is silent |
| PsychologicalEffects | WhisperVolume | 1.85 | Relative synthesized “kill” voice gain (0.5–2.5) |

Other v0.3 settings remain available in the AML-generated INI, including stress accumulation, damage pressure, hallucination threshold, episode cooldown, and vignette strength.

## Limitations and test status

- Vehicle-kill attribution is best-effort and may miss delayed or mission-scripted deaths.
- The “kill” whisper is procedurally synthesized speech, not a recording of a human voice.
- Android ARM64 CI compilation and core tests passing confirms build validity, not device runtime behavior.
- PNG decoding, GLES texture creation, alpha blending, HUD appearance, and synthesized speech still require in-game verification on the target device.

### Face-loader diagnostics

Use adb logcat -s CJFX when testing. A successful load prints 'Face overlay loaded successfully'; failures identify whether the PNG path, PNG decoder, raster creation, or texture creation failed.
