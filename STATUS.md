# Status — v1.1 embedded single file

- Branch: cjfx-v11-embedded-single-so
- Target: GTA San Andreas Android 2.10, ARM64, AML.
- Face asset: generated as RGBA pixels in memory and converted to a RenderWare texture; no external PNG or filesystem search.
- Whisper asset: existing 22,914-sample mono 16-bit / 22,050 Hz PCM embedded as zlib-compressed base64 and inflated to a size-checked in-memory buffer.
- Audio: OpenSL ES player initialization and playback errors logged under Android tag CJFX.
- Package: one file, libCJPsychologicalEffects.so.
- Build validation: GitHub Actions checks ELF64 and AArch64 headers.
- Runtime validation: requires installation and testing on GTA SA Android 2.10 ARM64; face rendering and audio audibility are not claimed as device-tested.