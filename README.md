# CJ Psychological Effects v1.2 — Original photo face, embedded ARM64 AML

Psychological-horror plugin for GTA San Andreas Android 2.10 (ARM64) using AML.

## v1.2 — Original photo face, single-file build

- Uses the original \`cjfx_faces_overlay.png\` from the \`Muka\` branch.
- GitHub Actions converts the PNG into downscaled RGBA pixels and compresses them into a generated C++ header during the build.
- The RGBA texture is inflated in memory and uploaded through the same checked RenderWare image/raster/texture path as v1.1.
- No external PNG is read by the game; the installed mod remains a single \`.so\`.
- The synthesized spoken whisper remains embedded as compressed PCM and uses OpenSL ES.
- Texture allocation, decompression, raster upload, texture creation, and audio failures are logged with Android tag \`CJFX\`.
- Stress accumulation, damage pressure, vignette, kill relief, vehicle attribution, episode timing, and AML configuration are retained from v1.1.

## Installation

Install only:

    mods/
    └── libCJPsychologicalEffects.so

No separate \`cjfx_faces_overlay.png\` or \`cjfx_kill.pcm\` is required.

## Diagnostics

Use \`adb logcat -s CJFX\` while testing. Look for:
- \`Embedded photo face texture created successfully\`
- \`embedded voice loaded\`
- \`OpenSL audio player initialized\`
- \`whisper playback started\`

A successful ARM64 build verifies compilation and ELF architecture. Actual face visibility, blending, audio audibility, and crash-free operation still require testing on the target phone.
