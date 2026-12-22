# CJ Psychological Effects v0.3 — ARM64 AML

GTA San Andreas Android 2.10 (ARM64) psychological-horror plugin for AML.

## Changes in v0.3

- Reworked vignette: layered edge gradients form a soft tunnel-vision shape, with stronger corners and a subtle pulse.
- Stress becomes noticeable sooner; damage also adds a small amount of persistent stress.
- Hallucination episodes can occur at lower stress and vary more as stress rises.
- Visual episodes include randomized screen interference, peripheral human-like shadow silhouettes, brief cold flashes, and paired shadow appearances.
- Synthesized audio episodes include breath/whisper-like texture, tinnitus, footsteps, heartbeat, low dissonant rumble, and muted impacts.
- Killing an NPC attributed to CJ reduces accumulated stress, clears damage pressure, fades the overlay promptly, and cancels the current episode.

No facial animation, counterattack, or gameplay combat AI is added.

## Configuration

AML creates the mod's configuration automatically. Settings are read from the AML config for net.cj.psychologicaleffects.

| Section | Key | Default | Meaning |
|---|---|---:|---|
| General | Enabled | true | Enable or disable the mod |
| General | VisualEffects | true | Enable screen effects |
| General | AudioEffects | true | Enable synthesized audio cues |
| Visuals | ScreenInterference | true | Enable glitch/interference bands |
| Visuals | ShadowFigure | true | Enable peripheral silhouettes |
| PsychologicalEffects | StressTimeToMaxSeconds | 105 | Time for ambient stress to reach full intensity |
| PsychologicalEffects | KillRelief | 0.60 | Stress removed by an attributed NPC kill (0–1) |
| PsychologicalEffects | DamagePressureGain | 0.22 | Immediate pressure added by damage |
| PsychologicalEffects | DamagePressurePerHealthPoint | 0.018 | Additional pressure per health point lost |
| PsychologicalEffects | StressFromDamagePerHealthPoint | 0.0035 | Persistent stress gained from damage |
| PsychologicalEffects | DamageHoldSeconds | 4 | Delay before damage pressure fades |
| PsychologicalEffects | DamagePressureDecayPerSecond | 0.25 | Damage-pressure fade rate |
| PsychologicalEffects | HallucinationStressThreshold | 0.22 | Stress level required for episodes |
| PsychologicalEffects | LowHealthStart | 40 | Health level at which low-health visuals begin |
| PsychologicalEffects | LowHealthCritical | 10 | Health level for maximum low-health contribution |
| PsychologicalEffects | VisualStrength | 1.25 | General visual intensity multiplier |
| PsychologicalEffects | VignetteStrength | 1.35 | Tunnel-vision/vignette multiplier |
| PsychologicalEffects | EpisodeCooldownMinSeconds | 8 | Minimum gap between episodes |
| PsychologicalEffects | EpisodeCooldownMaxSeconds | 22 | Maximum gap between episodes |
| PsychologicalEffects | EpisodeDurationSeconds | 2.2 | Duration of one episode |

Values can be edited in the AML config file and take effect after the game/mod is restarted.

## Notes and limitations

The vignette, desaturation-like wash, bands, and silhouettes are screen-space 2D overlays, not a real post-processing shader or world-space NPCs. Audio is generated procedurally and is nonverbal; it is not recorded speech. NPC kill attribution polls the ped pool at 10 Hz and is best-effort, so unusual deaths, delayed damage, vehicle kills, or rapid pool reuse can be missed. Audio is a short synthesized cue and may be stopped when a later episode replaces it.

## Build and install

The Android ARM64 GitHub Actions workflow builds libCJPsychologicalEffects.so for arm64-v8a. Download the CJPsychologicalEffects-v0.3-ARM64 artifact from the Actions run, extract the shared library, and place it in the AML mods folder for GTA SA Android 2.10 ARM64.

CI success confirms compilation, not in-game compatibility. Test on the target device before replacing an installed version.
