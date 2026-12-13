# Changelog

## 0.7.0 (program-pairing log, read-only)
- Hooks `glAttachShader` and `glLinkProgram` (originals always called) and logs, once, each program's vertex/fragment pair to `sa_ped_endfield_programs.txt` and the text of fragment shaders used by PED programs to `sa_ped_endfield_ped_fragments.txt`.
- New config key `log_programs` (default 1; logging stops after the first run).
- Status file: new `Program log:` line (programs, PED programs, distinct PED fragment shaders).
- Host test with real shaders from the owner's log: pairing, PED detection, fragment de-duplication, unknown program ignored, sources unchanged.

## 0.6.0 (PED shader patch)
- Patches the game's lit, skinned PED vertex shaders at `glShaderSource` time: toon ramp on the main directional light, rim light, tighter specular. Exact-anchor matching (each line must occur once), 16 of the 18 skinned variants in the owner's log match; the 2 unlit ones are skipped.
- Safety net: hook on `glCompileShader`; if a patched shader fails to compile, the original source is restored and recompiled, the GL info log is written to `sa_ped_endfield_shader_patch_log.txt`, and patching stops after 3 failures.
- New config keys: `ped_shader`, `toon`, `rim_strength`, `rim_power`, `rim_r/g/b`, `spec_power`, `spec_amount`.
- Shader logging now only happens on the first run (as before), independent of patching.
- Host tests: patcher against the 18 real shaders (16 patched, brackets balanced); fallback logic against a fake GL driver (accept, reject+restore, non-PED untouched, stop after 3 failures).

## 0.5.0 (shader source log, read-only)
- Finds the `glShaderSource` GOT slot of `libGTASA.so` by parsing its import relocations (`DT_JMPREL`/`DT_RELA`) and hooks it with `aml->HookPLT`. The original is always called with unchanged arguments.
- Logs each distinct shader once (FNV-1a de-duplicated): `sa_ped_endfield_shaders_index.txt`, `_shaders_ped.txt` (contains `Bone`), `_shaders_all.txt`; plus `sa_ped_endfield_gl_imports.txt` (all gl*/egl* imports with GOT offsets).
- Auto-off after the first logged run; `log_shaders=0` in the config turns it off.
- Host tests: import-slot scanner against a real host library; logger (de-duplication, PED-like flag, explicit lengths, null input).

## 0.4.0 (first visual change: PED-only ambient light)
- Hooks `CPed::SetupLighting` and `CPed::RemoveLighting` (symbols confirmed in the owner's libGTASA.so dump). After the original SetupLighting, scales/tints the ambient colour read from `AmbientLightColourForFrame_PedsCarsAndObjects` and applies it with `SetAmbientColours(RwRGBAReal*)`; RemoveLighting restores the frame ambient via `SetAmbientColours()`.
- Config file `sa_ped_endfield.cfg` (`enabled`, `ambient_scale`, `tint_r/g/b`), auto-created, values validated and clamped.
- Safety: implausible colours are ignored; if the RemoveLighting hook cannot be installed the change is disabled; `enabled=0` or `sa_ped_endfield_disable.txt` skip the hooks.
- Host tests: config parsing and hook logic against fake game functions (modify, restore, disabled, NaN input).

## 0.3.0 (symbol dump, log only)
- Read-only dump of `libGTASA.so`'s exported dynamic symbols (via `dl_iterate_phdr`, `DT_HASH`/`DT_GNU_HASH`) to `sa_ped_endfield_symbols_all.txt` and a keyword-filtered `sa_ped_endfield_symbols_filtered.txt`. Written once; crash breadcrumb in the status file.
- Parser logic validated on a host library (3136 defined symbols = `readelf` count).
- `CPed::Render` counter from 0.2.0 unchanged. Still no visual change.

## 0.2.0 (ped-render instrumentation, log only; hook confirmed working on device)
- Hooks `CPed::Render` via `aml->Hook` on `_ZN4CPed6RenderEv`; the original is always called unchanged; only a call counter is kept.
- Writes `sa_ped_endfield_status.txt` (hook state, call count, calls/sec) every 1500 calls; crash breadcrumb written before the hook is installed.
- Emergency switch `sa_ped_endfield_disable.txt`.
- No PSDK used (no GPL code); no render-state, shader or memory changes.

## 0.1.1 (load-proof; confirmed loaded on device)
- Writes `sa_ped_endfield_loaded.txt` (to AML data, config and internal folders) and logs the `libGTASA.so` base, so a user can confirm on-device that AML loaded the plugin. Still no hooks or render changes.

## 0.1.0 (baseline; built by CI, run 48936692344)
- Minimal AML entry point: registers via `MYMOD`, logs once in `OnModLoad`. No hooks, events, patches or render-state changes.
- ARM64-only: `APP_ABI := arm64-v8a`, compile-time `#error` unless `__aarch64__`.
- `build.sh`: NDK detection, ABI guard, ELF64/AArch64 check, AML export check; no success without a valid `.so`.
- GitHub Actions workflow (NDK r27c): build, `.so` check, `llvm-readelf` validation, SHA-256, artifact upload, log upload on failure.
- Repository layout: entry point moved to `src/main.cpp`.
