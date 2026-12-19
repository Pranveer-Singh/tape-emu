# Tape Emu (VST3 for FL Studio)

## Build (no Visual Studio needed)
1. Create a new empty GitHub repo.
2. Put the contents of this folder in it (CMakeLists.txt, Source/, .github/ at the repo root) and push.
3. On GitHub: Actions tab -> "Build plugin" -> wait ~10 min for the green check.
4. Open the finished run -> Artifacts -> download "TapeEmu-VST3-Windows".
5. Unzip and copy the "Tape Emu.vst3" folder to C:\Program Files\Common Files\VST3\
6. FL Studio: Options -> Manage plugins -> Find installed plugins. Look for "Tape Emu" under Effects.

## Controls
Drive, Wow, Flutter, Tone (HF rolloff), Noise (hiss), Mix, Output.
The plugin reports ~4 ms latency so the dry signal stays phase-aligned with the wet one.
