# SA-PED-ENDFIELD

Native C++ plugin for **GTA San Andreas Android 2.10 (ARM64 only)**, loaded by **Android Mod Loader (AML)**.

## Goal
Long-term goal: PED-only (character) rendering improvements toward a stylized semi-realistic look, without touching world, vehicles, `timecyc.dat`/`colorcycle.dat`, or applying global screen filters.

## Current status: v0.4.0 — first visual test (PED-only ambient light)
**Proven on a real device (v0.2.0/v0.3.0):** AML loads the plugin; the `CPed::Render` hook works (hundreds of calls per second, no crash); the `libGTASA.so` symbol dump works. The symbols used by v0.4.0 were confirmed present in the owner's game library.

**v0.4.0 (not yet tested in game):** after the game's own `CPed::SetupLighting`, the ambient light colour used for that ped is multiplied by `ambient_scale` and a per-channel tint; `CPed::RemoveLighting` then restores the frame ambient. Only peds are affected: no shaders, no RenderWare/world/vehicle changes, no `timecyc.dat`/`colorcycle.dat` edits, no screen filter.

**Config** `sa_ped_endfield.cfg` (created on first run in the game's `Android/data/<package>/files` folder; read once at game start, so restart the game after editing):
```
enabled=1
ambient_scale=1.30
tint_r=1.00
tint_g=1.00
tint_b=1.00
```
`enabled=0` disables the change. Final ped ambient = game ambient × `ambient_scale` × tint. `ambient_scale=1.00` with tint 1.00 = vanilla.

**What to look for:** CJ and other peds should look brighter in shade than before (about 30%). If world objects, buildings or vehicles also look different, tell the project owner: that would mean the ambient is not restored correctly. Emergency switch: an empty `sa_ped_endfield_disable.txt` in the same folder skips all hooks.

**Status files** (same folders): `sa_ped_endfield_status.txt` (hook states, config in use, how many times the ped ambient was changed), `sa_ped_endfield_loaded.txt`, and the one-time symbol dumps `sa_ped_endfield_symbols_*.txt`.

**Not available yet:** directional light, materials, skin/hair/eye/clothing looks, SSAO, shaders, runtime config reload. The Endfield-style look is a long-term goal; v0.4.0 only tests that PED-only lighting control works.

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
