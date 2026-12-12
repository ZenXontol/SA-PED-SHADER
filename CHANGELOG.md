# Changelog

## 0.2.0 (ped-render instrumentation, log only)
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
