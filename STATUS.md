# Status

- Version: 0.6
- Branch: cjfx-v06-abstract-faces
- Target: GTA SA Android 2.10, ARM64, AML.
- Replaced the old blocky human silhouettes with procedural abstract face apparitions rendered through CSprite2d.
- Faces appear during each psychological episode; one to four faces are selected according to accumulated stress.
- Faces use asymmetric features, irregular contours, drifting positions, and flicker; all appearances remain near the screen edges.
- Added Visuals / AbstractFaces. For existing INI files, the old ShadowFigure setting remains a fallback when AbstractFaces is absent.
- Preserved v0.5 zero-floor vignette, stress relief, vehicle kill attribution, and procedural whisper behavior.
- Core tests and Android ARM64 build must pass in CI. Direct device testing is still required to verify HUD appearance, performance, and positioning.
