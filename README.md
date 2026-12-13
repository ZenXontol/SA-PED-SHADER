# SA-PED-ENDFIELD

Native C++ plugin for **GTA San Andreas Android 2.10 (ARM64 only)**, loaded by **Android Mod Loader (AML)**.

## Goal
Long-term goal: PED-only (character) rendering improvements toward a stylized semi-realistic look, without touching world, vehicles, `timecyc.dat`/`colorcycle.dat`, or applying global screen filters.

## Current status: v0.7.0 — program-pairing log (stage 1 of per-pixel PED shading)
**Proven on a real device (v0.6.0):** AML loads the plugin; the `CPed::Render` hook, PED ambient hooks and shader hooks work. The PED shader patch (16 skinned PED vertex shaders) compiled on the owner's GPU with 0 failures; the owner's screenshots show a visible blue rim light and tinting on peds only, with and without another graphics mod installed.

**Not yet tested in game:** v0.7.0.

**v0.7.0 — what it adds (read-only).** The plugin hooks the game's `glAttachShader` and `glLinkProgram` imports and, once, writes which vertex shader is linked with which fragment shader (`sa_ped_endfield_programs.txt`) and the full text of every fragment shader used by a PED program (`sa_ped_endfield_ped_fragments.txt`). Originals are always called unchanged; it turns itself off afterwards (delete `sa_ped_endfield_programs.txt` to log again) or with `log_programs=0`.

**Why:** to confirm which fragment shaders PED programs use, and whether any of them is shared with non-PED programs. In the owner's earlier shader log, the 16 PED vertex shaders share exactly one set of varyings with one simple fragment shader, and no non-PED vertex shader does; this log checks that conclusion. Stage 2 (per-pixel toon and rim in the fragment shader) depends on it.

**Still active from earlier versions:** the PED shader patch (toon ramp, rim light, tighter specular on the main directional light, per vertex; compile failures restore the original), the PED ambient light change (v0.4.0), and the one-time shader/symbol logs.

**Config** `sa_ped_endfield.cfg` (auto-created in `Android/data/<package>/files`; read once at game start — restart after editing). Keys missing from an older file use the defaults below:
```
enabled=1          # PED ambient light change (v0.4.0)
ambient_scale=1.30 # 1.00 = vanilla
tint_r=1.00
tint_g=1.00
tint_b=1.00
log_shaders=1      # logs only on the first run, then stays off
log_programs=1     # vertex/fragment pairing log, first run only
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
