# SA-PED-ENDFIELD

Native C++ plugin for **GTA San Andreas Android 2.10 (ARM64 only)**, loaded by **Android Mod Loader (AML)**.

## Goal
Long-term goal: PED-only (character) rendering improvements toward a stylized semi-realistic look, without touching world, vehicles, `timecyc.dat`/`colorcycle.dat`, or applying global screen filters.

## Current status: v0.5.0 — PED ambient light (v0.4.0) + one-time shader log
**Proven on a real device (v0.2.0/v0.3.0):** AML loads the plugin; the `CPed::Render` hook works; the `libGTASA.so` symbol dump works.

**Not yet tested in game:** v0.4.0 (PED-only ambient light) and v0.5.0 (shader log).

**v0.4.0 — PED-only ambient light.** After the game's own `CPed::SetupLighting`, the ambient light colour used for that ped is multiplied by `ambient_scale` and a per-channel tint; `CPed::RemoveLighting` then restores the frame ambient. Only peds are affected.

**v0.5.0 — shader log (read-only).** On the first launch the plugin hooks the game's own `glShaderSource` import, writes each distinct shader source once to text files, and always passes the unchanged source on to the game. Purpose: identify the PED skinning shader from the owner's own game before any shader is modified. It turns itself off afterwards (delete `sa_ped_endfield_shaders_index.txt` to log again) or with `log_shaders=0`.

**Config** `sa_ped_endfield.cfg` (auto-created in `Android/data/<package>/files`; read once at game start, restart after editing):
```
enabled=1
ambient_scale=1.30
tint_r=1.00
tint_g=1.00
tint_b=1.00
log_shaders=1
```
`enabled=0` disables the ped lighting change. `ambient_scale=1.00` and tint 1.00 = vanilla.

**Files written** (game `files` folder): `sa_ped_endfield_status.txt`, `sa_ped_endfield_loaded.txt`, symbol dumps, and from v0.5.0 `sa_ped_endfield_shaders_index.txt`, `_shaders_ped.txt` (shaders mentioning `Bone`), `_shaders_all.txt` (capped at about 900 KB) and `sa_ped_endfield_gl_imports.txt`.

**Emergency switch:** an empty `sa_ped_endfield_disable.txt` in the same folder skips all hooks.

**Other graphics mods:** mods that also rewrite lighting or shaders (for example a full graphics overhaul in the same mods folder) can hide or alter these effects. Test with them removed first.

**Not available yet:** modifying any shader, directional light, material looks (skin/hair/eye/clothing), SSAO, runtime config reload. The Endfield-style look is a long-term goal.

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
