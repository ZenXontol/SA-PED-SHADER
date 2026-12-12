# Changelog

## 0.1.0 (baseline, not yet built by CI at time of writing)
- Minimal AML entry point: registers via `MYMOD`, logs once in `OnModLoad`. No hooks, events, patches or render-state changes.
- ARM64-only: `APP_ABI := arm64-v8a`, compile-time `#error` unless `__aarch64__`.
- `build.sh`: NDK detection, ABI guard, ELF64/AArch64 check, AML export check; no success without a valid `.so`.
- GitHub Actions workflow (NDK r27c): build, `.so` check, `llvm-readelf` validation, SHA-256, artifact upload, log upload on failure.
- Repository layout: entry point moved to `src/main.cpp`.
