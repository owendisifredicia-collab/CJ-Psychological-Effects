# CJ Psychological Effects v1.1 — Single-file ARM64 AML

Psychological-horror plugin for GTA San Andreas Android 2.10 (ARM64) using AML.

## v1.1 — Embedded single-file build

- The hallucination face is generated as an RGBA RenderWare image in memory, then uploaded to a RenderWare texture. No external PNG is read.
- The synthesized spoken whisper is embedded in the shared library as compressed PCM, decoded and size-checked in memory, then played through OpenSL ES.
- The shared library no longer searches for cjfx_faces_overlay.png or cjfx_kill.pcm.
- Audio engine, image allocation, raster upload, texture creation, and playback-start failures are written to Android logcat with tag CJFX.
- Stress accumulation, damage pressure, vignette, kill relief, vehicle attribution, episode timing, and AML configuration remain in place.

## Installation

Install only one file:

    mods/
    └── libCJPsychologicalEffects.so

Remove the separate cjfx_faces_overlay.png and cjfx_kill.pcm from the previous installation. They are no longer used. Back up the previous shared library before replacing it.

## Diagnostics

Use adb logcat -s CJFX while testing. Expected initialization messages include:
- Embedded face texture created successfully
- embedded voice loaded
- OpenSL audio player initialized
- whisper playback started

If audio is silent, retain the CJFX logcat lines from game startup through the first hallucination episode.

## Limitations

- The face image is generated procedurally in memory rather than reading the older external photo PNG, so its appearance is an eerie monochrome face texture rather than that exact photo asset.
- Successful ARM64 compilation verifies the shared-library build and embedded data compilation; actual texture visibility, alpha blending, and audio routing still require testing on the target phone.