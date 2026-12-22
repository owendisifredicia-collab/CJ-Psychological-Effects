# Status

The portable scheduler in src/effects.hpp is not a working GTA plugin. It selects effect IDs based on stress and cooldown. tests/core.cpp and the core-test workflow cover basic scheduler behavior; a successful run has not yet been confirmed.

No Android build, game integration, visual renderer, audio assets/playback or INI parser yet. The next step is to inspect the AML SDK and implement a game adapter. Do not install host test binaries in AML.
