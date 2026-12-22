# Visual prototype

The ARM64 adapter registers game-process and HUD callbacks via AML PSDK. It draws a screen-edge gradient when a selected visual effect is active. For integration testing only, a stress pulse is injected every 20 seconds of game processing. This is not the final gameplay trigger system. Other visual effect IDs currently share the vignette; audio IDs are not played. No INI parser or audio assets yet.

Build: GitHub Actions > Android ARM64 prototype on branch effect-core. The workflow checks out the PSDK and AML headers and uploads a shared library if compilation succeeds. No successful run has been confirmed. Build success does not prove game compatibility. Back up saves and disable other experimental mods before testing. Check AML logs if it fails to load.
