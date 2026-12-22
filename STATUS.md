# Status

- Version: 0.8
- Branch: cjfx-v08-safe-texture-loader
- Target: GTA SA Android 2.10, ARM64, AML.
- Fixed v0.7 crash cause: CSprite2d::SetTexture was given an absolute PNG filesystem path even though it resolves texture names from the current TXD.
- New loader uses RenderWare RwImageRead, RwImageFindRasterFormat, RwRasterCreate, RwRasterSetFromImage, and RwTextureCreate; attaches the valid texture directly to CSprite2d.
- PNG loading runs in gameProcessEvent after renderer initialization, not from drawHudEvent.
- Image dimensions and bit depth are bounded; failed loads leave the photo overlay disabled.
- Preserved zero-floor vignette, stress relief, vehicle attribution, abstract face overlay display timing, and audio cues.
- CI build/core tests must pass. Runtime testing is required to confirm PNG decoding, GLES texture creation, alpha blending, and cleanup on the Android 2.10 device.
