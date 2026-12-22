# CJ Psychological Effects — ARM64 AML

GTA San Andreas Android 2.10 (ARM64) plugin for AML. The plugin compiles with the Android NDK and the pinned AML PSDK checkout in the GitHub Actions workflow.

## Gameplay

- Psychological pressure slowly builds during active gameplay.
- Player-attributed NPC kills reduce accumulated stress and clear temporary damage pressure.
- Player damage adds a separate pressure effect; it fades after the configured quiet period.
- Hallucination episodes can produce screen interference, a shadow-like screen silhouette, breath-like audio, a high tone, or rhythmic thumps.
- Effects reset when CJ dies or the player ped is unavailable.

The visual wash is an overlay approximation, not true framebuffer desaturation. Screen interference and the silhouette are simple 2D overlays, not world-space objects. Audio is synthesized and nonverbal; it is not recorded speech or actual spoken whispers. NPC-kill attribution polls the ped pool at 10 Hz and is best-effort, so unusual deaths, delayed damage, or rapid pool reuse can be missed.

## Configuration

AML creates the mod's configuration automatically. Settings are read from the AML config for net.cj.psychologicaleffects.

| Section | Key | Default | Meaning |
|---|---|---:|---|
| General | Enabled | true | Enable or disable the mod |
| General | VisualEffects | true | Enable screen effects |
| General | AudioEffects | true | Enable synthesized audio cues |
| Visuals | ScreenInterference | true | Enable horizontal interference bands |
| Visuals | ShadowFigure | true | Enable the shadow-like overlay |
| PsychologicalEffects | StressTimeToMaxSeconds | 180 | Time for ambient stress to reach full intensity |
| PsychologicalEffects | KillRelief | 0.55 | Stress removed by an attributed NPC kill (0–1) |
| PsychologicalEffects | DamagePressureGain | 0.18 | Pressure added when damage is detected |
| PsychologicalEffects | DamagePressurePerHealthPoint | 0.015 | Additional pressure per health point lost |
| PsychologicalEffects | DamageHoldSeconds | 3 | Delay before damage pressure fades |
| PsychologicalEffects | DamagePressureDecayPerSecond | 0.35 | Damage-pressure fade rate |
| PsychologicalEffects | HallucinationStressThreshold | 0.40 | Stress level required for episodes |
| PsychologicalEffects | LowHealthStart | 35 | Health level at which low-health visuals begin |
| PsychologicalEffects | LowHealthCritical | 10 | Health level for maximum low-health contribution |
| PsychologicalEffects | VisualStrength | 1 | Visual intensity multiplier |
| PsychologicalEffects | EpisodeCooldownMinSeconds | 12 | Minimum gap between episodes |
| PsychologicalEffects | EpisodeCooldownMaxSeconds | 35 | Maximum gap between episodes |
| PsychologicalEffects | EpisodeDurationSeconds | 1.8 | Duration of one episode |

## Build and install

The Android ARM64 GitHub Actions workflow builds libCJPsychologicalEffects.so for arm64-v8a. Download the build artifact from the Actions run, extract the shared library, and place it in the AML mods folder for GTA SA Android 2.10 ARM64.

This build has passed CI compilation. In-game behavior still requires testing on the target device and AML/GTA version.
