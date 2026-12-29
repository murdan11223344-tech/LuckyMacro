# LuckyMacro - Full Auto (experimental prototype)

Target: Geometry Dash **2.2091**, Geode **6.0.0**, Android arm64/arm32 (build target selected by Geode CLI).

## Honest feature status

This first source package is a **probabilistic input prototype**, not a complete AI that understands levels. It sends randomized jump/hold inputs to the first player object. It does not scan upcoming obstacles, simulate collisions, classify level difficulty, or guarantee the win-rate table discussed earlier. As a result, it may fail immediately and will not reliably solve Ship/Wave/other modes. The project is structured so a real per-mode predictor can be added later.

## Project files

- `mod.json` - Geode metadata and settings.
- `src/main.cpp` - experimental input hook and randomized timing.
- `CMakeLists.txt` - Geode CMake project.
- `.github/workflows/build.yml` - Android build workflow.

## Build on a computer

Install Geode CLI, CMake/Ninja, and Android NDK. Set `ANDROID_NDK_ROOT` to your NDK folder, then run:

```bash
geode sdk install-binaries -p android64
geode build -p android64
```

For a 32-bit Android target:

```bash
geode sdk install-binaries -p android32
geode build -p android32
```

The `.geode` package is normally created under `build-android64` or `build-android32`.

## Install

Copy the resulting `.geode` file into:

`/storage/emulated/0/Android/media/com.geode.launcher/game/geode/mods/`

Then open Geometry Dash through Geode Launcher. Start with auto-input disabled, enter a test level, and enable it in Geode mod settings only when ready. Disable immediately if input behaves unexpectedly.

## GitHub Actions

Push this folder to a GitHub repository. The workflow builds Android64 and uploads the build folder as an artifact. The first build may fail if the SDK/CLI runner image changes; check the Actions log.

## Next engineering milestone

A genuine full-auto solver needs level-object lookahead, collision geometry, speed/gravity/portal tracking, and a separate controller for Cube, Ship, Ball, UFO, Wave, Robot, and Spider. It should be validated in practice mode across test levels before being described as reliable.
