# SA-PED-ENDFIELD

Native C++ plugin for **GTA San Andreas Android 2.10 (ARM64 only)**, loaded by **Android Mod Loader (AML)**.

## Goal
Long-term goal: PED-only (character) rendering improvements toward a stylized semi-realistic look, without touching world, vehicles, `timecyc.dat`/`colorcycle.dat`, or applying global screen filters.

## Current status: v0.6.0 — PED stylized lighting (shader patch)
**Proven on a real device (v0.5.0):** AML loads the plugin; the `CPed::Render` hook, the PED ambient-light hooks and the `glShaderSource` hook all install and run without crashes. The shader log captured 114 distinct shaders, 18 of them skinned (PED) vertex shaders; the status file reported the PED ambient being changed about 17,500 times.

**Not yet tested in game:** v0.6.0 itself (the shader patch) and its visual result.

**v0.6.0 — what it changes.** Before the game compiles them, the 16 *lit*, skinned PED vertex shaders (found in the owner's own shader log) get three edits; every anchor line must be present exactly once or the shader is left untouched:
- a soft toon ramp on the main directional light (`toon`),
- a rim light, tinted and scaled by the scene light (`rim_*`),
- a tighter specular highlight (`spec_power`, `spec_amount`; game original: 4.0 and 0.125).

Only PED shaders are touched (2 unlit skinned shaders, fragment shaders, world and vehicle shaders are not). **Safety net:** if the GPU driver rejects a patched shader, the original source is restored and recompiled automatically (details in `sa_ped_endfield_shader_patch_log.txt`); after 3 such failures patching stops.

**v0.4.0 — PED ambient light** (still active): ambient colour of each ped is scaled/tinted after `CPed::SetupLighting` and restored by `CPed::RemoveLighting`.

**Config** `sa_ped_endfield.cfg` (auto-created in `Android/data/<package>/files`; read once at game start — restart after editing). Keys missing from an older file use the defaults below:
```
enabled=1          # PED ambient light change (v0.4.0)
ambient_scale=1.30 # 1.00 = vanilla
tint_r=1.00
tint_g=1.00
tint_b=1.00
log_shaders=1      # logs only on the first run, then stays off
ped_shader=1       # 0 = game's original PED shaders
toon=0.65          # 0..1, 0 = original diffuse
rim_strength=0.35
rim_power=3.0
rim_r=0.70
rim_g=0.88
rim_b=1.00
spec_power=12.0
spec_amount=0.22
```
For a purely shader-based look set `enabled=0`, or lower `ambient_scale` toward 1.00, since the toon ramp and the ambient boost add up.

**Status and log files** (same folder): `sa_ped_endfield_status.txt` (hook states, patched/failed shader counts), `sa_ped_endfield_loaded.txt`, `sa_ped_endfield_shader_patch_log.txt` (only if a patch failed), the one-time symbol and shader dumps.

**Emergency switch:** an empty `sa_ped_endfield_disable.txt` in the same folder skips the hooks added before the shader stage; set `ped_shader=0` to stop the shader patch.

**Other graphics mods:** mods that also rewrite shaders or lighting (for example a full graphics overhaul in the same mods folder) can hide, alter or conflict with these effects. Test with them removed first.

**Limits of this stage:** lighting is computed per vertex in the game's PED shaders, so the toon ramp is smoothed across triangles; a crisper per-pixel look would need fragment-shader changes (a later step). No new textures, normal or specular maps. The "Endfield" look is a long-term goal; v0.6.0 is a first stylization pass.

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
