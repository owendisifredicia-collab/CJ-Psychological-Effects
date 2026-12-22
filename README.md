# CJ Psychological Effects — stress-ultra

Experimental ARM64 GTA SA Android 2.10 AML plugin. Build with the Android NDK and the SDK/AML checkouts specified in .github/workflows/android.yml.

## Behavior
Stress rises during gameplay and decreases when an observed NPC death is attributed to the player. Damage adds a separate temporary pressure effect. Episodes have a cooldown. The grey wash and screen bands are approximations, not framebuffer desaturation or distortion. The silhouette is a simple screen-space shape. Audio cues are synthesized breath-like noise, a tone, and rhythmic thumps, not recorded speech or footsteps.

NPC kill attribution polls the ped pool at 10 Hz and may miss deaths or attribution (especially vehicles and delayed damage). No facial animation or counterattack detection.

## Validation
Source is experimental; no successful build or in-game test has been verified for this branch. Do not replace the stable version until a build and device test succeed. The workflow uploads libCJPsychologicalEffects.so when successful. Install only the resulting .so in the AML mods folder.
