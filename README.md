# SA-PED-ENDFIELD

Native C++ plugin for **GTA San Andreas Android 2.10 (ARM64 only)**, loaded by **Android Mod Loader (AML)**.

## Goal
Long-term goal: PED-only (character) rendering improvements toward a stylized semi-realistic look, without touching world, vehicles, `timecyc.dat`/`colorcycle.dat`, or applying global screen filters.

## Current status: v0.3.0 — ped-render instrumentation + symbol dump, log only
**Proven on a real device:** AML loads the plugin and finds `libGTASA.so` (Android 13 / API 33). The v0.2.0 hook on `CPed::Render` installed and counted calls (about 230 per second in the owner's test) with no crash.

**v0.3.0 (not yet tested in game):** keeps the `CPed::Render` call counter and additionally READS the exported symbol table of the loaded `libGTASA.so` and writes it to text files, so a safe lighting/material hook point can be chosen from facts instead of guesses. Files (game `Android/data/<package>/files` folder, AML config folder, internal storage root):
- `sa_ped_endfield_loaded.txt` — plugin loaded.
- `sa_ped_endfield_status.txt` — hook state, call count, calls/sec, symbol-dump state.
- `sa_ped_endfield_symbols_filtered.txt` — symbols related to lights, ambient, RenderWare render state, materials, skin, shaders, `CPed`.
- `sa_ped_endfield_symbols_all.txt` — every exported symbol (only in the first folder, written once; delete it to redo).

**Emergency switch:** create an empty `sa_ped_endfield_disable.txt` in one of those folders; the hook is then not installed (the symbol dump still runs unless the game crashes before it).

**Not available yet:** any visual change (shaders, lighting, skin/hair/eye/clothing materials, config file, SSAO). The game must look exactly like vanilla.

## Compatibility target
| Item | Target |
|---|---|
| Game | GTA San Andreas Android 2.10 |
| ABI | `arm64-v8a` only (ARM32 is rejected by `build.sh` and CI) |
| Loader | AML (version compatibility not verified) |
| Toolchain | Android NDK r27c, C++17, `APP_PLATFORM := android-24` |
| Output | `libsa_ped_endfield.so` |

## Build automatically (GitHub Actions)
1. Push to `main` (or open **Actions → Build → Run workflow**).
2. The workflow installs NDK r27c, runs `./build.sh`, checks the `.so` exists, validates it as ELF64/AArch64 with `llvm-readelf`, and computes SHA-256.
3. If compilation or any check fails, the run is marked **failed** and a `build-log` artifact is uploaded.

## Get the `.so`
Open the finished workflow run → **Artifacts** → download `libsa_ped_endfield-arm64-v8a` (zip containing `libsa_ped_endfield.so`, its `.sha256`, and the ELF header dump). Compare the hash with the run summary.

Install by placing the `.so` in your AML mods folder for the game, as described in the AML documentation for your AML version. Verify that location for your own install.

## Build locally
```bash
export ANDROID_NDK_HOME=/path/to/android-ndk-r27c   # or put the path in NDKPath.txt
./build.sh
```
Output: `libs/arm64-v8a/libsa_ped_endfield.so`. Without an NDK the script exits with `BUILD BLOCKED`.

## Layout
```
.github/workflows/build.yml   CI build
src/main.cpp                  plugin entry (no hooks)
mod/                          AML headers + logger (upstream, unmodified)
licenses/                     upstream license texts
Android.mk, Application.mk    ndk-build config (arm64-v8a only)
build.sh                      build + ELF validation
NOTICE.md, LICENSE            attribution and license status
BUILD_REPORT.md, CHANGELOG.md
```

## License
No license has been chosen for this project's new code yet; see `LICENSE`. Upstream components keep their own licenses (`licenses/`, `NOTICE.md`).
