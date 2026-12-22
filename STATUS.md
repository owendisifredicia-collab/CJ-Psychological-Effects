# Status — v1.2 original photo face

- Working branch: cjfx-v12-original-photo-face
- Baseline: cjfx-v11-embedded-single-so (unchanged).
- Target: GTA San Andreas Android 2.10, ARM64, AML.
- Face source: original assets/cjfx_faces_overlay.png, copied from branch Muka by reusing its Git blob.
- Build step: standard-library Python PNG decoder converts non-interlaced 8-bit RGBA to 1024px-wide RGBA, then zlib-compresses/base64-encodes it into a generated header.
- Runtime: embedded RGBA is decoded, size-checked, copied into RwImage rows, and uploaded using RenderWare raster/texture APIs.
- Whisper PCM, OpenSL ES playback, stress logic, kill relief, and INI controls are retained from v1.1.
- Package: one file, libCJPsychologicalEffects.so.
- Runtime rendering/audio stability remains unverified until device testing.
