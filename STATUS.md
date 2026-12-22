# Status

- Version: 0.7
- Branch: cjfx-v07-photo-face-overlay
- Target: GTA SA Android 2.10, ARM64, AML.
- Replaced procedural geometric faces with a photo-textured grayscale overlay based on the selected generated face artwork.
- The overlay uses a soft alpha mask to fade the empty background and keep the two face apparitions visible without an opaque rectangle.
- Texture is loaded from cjfx_faces_overlay.png beside the plugin shared library using dladdr to resolve the library directory.
- Face overlay is drawn full-screen only during stress episodes and retains episode flicker.
- Preserved v0.5 zero-floor vignette, kill relief, player-driven vehicle kill attribution, and procedural whisper behavior.
- CI compilation and core tests must pass. Direct device testing is needed to verify the PNG reader, library-relative asset loading, blending, and performance on GTA SA Android 2.10 ARM64.
