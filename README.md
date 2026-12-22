# CJ Psychological Effects v0.6 — ARM64 AML

GTA San Andreas Android 2.10 (ARM64) psychological-horror plugin for AML.

## Changes in v0.4–v0.8–v0.8–v0.6

- Attributed kills now reduce stress much more strongly. The relief multiplier also applies to existing AML configurations that already contain the older KillRelief value.
- Vehicle deaths count when CJ was driving the vehicle: the plugin remembers recently player-driven vehicle pool references for five seconds and matches them against the victim's last damage entity or accident vehicle. Passengers and unrelated NPC-driven cars do not count.
- The whisper-like audio cue is now the dominant sound during psychological episodes (75% default chance).
- The whisper is generated locally with noise shaped by changing vocal-formant filters, syllabic breath envelopes, compression, and higher output gain. It is a custom nonverbal whisper texture, not a downloaded voice recording or intelligible spoken phrase.
- Audio can finish its short cue after the visual episode ends. Killing an attributed NPC or CJ dying still stops the sound immediately.

## Changes in v0.6

- Replaced the old human-shaped shadow silhouettes with animated, abstract face apparitions drawn directly by the HUD renderer.
- Faces are shown during every psychological episode. The number increases from one to four as accumulated stress rises.
- Each face uses asymmetrical eyes, a fractured facial bridge, a hollow mouth, subtle drift, and flicker. Apparitions stay near screen edges so they do not cover the center of gameplay.
- No external texture pack or extra image files are required.
- The new `Visuals / AbstractFaces` setting controls the effect. Existing installations fall back to the legacy `Visuals / ShadowFigure` value if `AbstractFaces` has not been set.

## Changes in v0.7

- Replaced the procedural geometric faces from v0.6 with a photo-textured, grayscale apparition overlay derived from the selected first face image.
- The PNG is converted to a soft alpha overlay: the two faces remain visible while the empty center/background fades out, avoiding an opaque rectangular screen image.
- The overlay is drawn full-screen during stress episodes, with flicker and opacity modulation. It can partially cover gameplay by design.
- Place `cjfx_faces_overlay.png` in the same folder as `libCJPsychologicalEffects.so`. The plugin resolves its own library path and loads the PNG from that directory.
- No texture pack or game TXD replacement is needed.

## Changes in v0.8

- Fixed the photo overlay crash from v0.7. The previous code passed an absolute PNG filepath to `CSprite2d::SetTexture`, but that function performs a texture-name lookup in the current TXD rather than loading a disk image.
- The new loader reads the PNG through RenderWare's image reader, validates dimensions/depth, creates a texture raster, copies the image into the raster, and attaches the resulting `RwTexture` directly to the HUD sprite.
- Loading occurs from the game-process event after the renderer is initialized, not during the HUD draw callback.
- Missing/unsupported image files fail closed: the overlay stays disabled rather than attempting to draw an invalid texture.
- Keep `cjfx_faces_overlay.png` beside `libCJPsychologicalEffects.so`.

## Configuration additions

AML creates/updates the mod configuration automatically. Settings are read from the AML config for net.cj.psychologicaleffects.

| Section | Key | Default | Meaning |
|---|---|---:|---|
| PsychologicalEffects | KillRelief | 0.60 | Base stress reduction per attributed kill |
| PsychologicalEffects | KillReliefMultiplier | 1.7 | Multiplies the existing KillRelief value; 0.60 × 1.7 is enough to clear nearly all stress |
| PsychologicalEffects | WhisperChancePercent | 75 | Chance that a psychological episode plays the whisper cue |
| PsychologicalEffects | WhisperVolume | 1.85 | Relative synthesized whisper gain (0.5–2.5) |\n| Visuals | AbstractFaces | true | Enables animated abstract face apparitions during stress episodes |

All previous v0.3 settings remain available. For the complete list, see the table in the earlier v0.3 README history or inspect the AML-generated INI.

## Attribution details and limitations

Direct deaths attributed to CJ still count. For vehicle deaths, the plugin records the pool reference of a vehicle only while CJ is its actual driver. It keeps that reference for five seconds after he leaves, then checks whether the dead NPC records that vehicle as its last damage entity or accident vehicle. This supports deaths detected just after an impact or immediately after CJ exits. Pool polling remains best-effort at 10 Hz; very delayed deaths, mission-script deaths, or unusual physics attribution can still be missed.

The whisper is procedural and nonverbal. It should sound more voice-like and prominent than v0.3, but it is not a human recording or spoken dialogue. Other cues remain synthesized as well.

## Build and install

The Android ARM64 GitHub Actions workflow builds libCJPsychologicalEffects.so for arm64-v8a. Download the CJPsychologicalEffects-v0.6-ARM64 artifact from the Actions run, extract the shared library and the accompanying `cjfx_faces_overlay.png`, then place both files next to each other in the AML mod folder for GTA SA Android 2.10 ARM64.

CI success confirms compilation, not in-game compatibility. Test on the target device before replacing your backup.
