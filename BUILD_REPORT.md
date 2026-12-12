# BUILD REPORT — SA-PED-ENDFIELD (CI result table below is for v0.1.0)

> **Status by version**
> - v0.1.0: built by CI (run 48936692344).
> - v0.1.1: built by CI and **confirmed loaded by AML on a real device** (marker file; Android API 33).
> - v0.2.0: built by CI and tested on device: `CPed::Render` hook installed, ~230-460 calls/s, no crash.
> - v0.3.0: built by CI and tested on device: symbol dump done (21931 symbols).
> - v0.4.0/v0.5.0: built by CI and run on device (status file of v0.5.0): PED lighting hooks `installed`, PED ambient changed 17506 times, shader log `installed` with 114 unique shaders (18 PED-like), no crash seen in that session. **The visual result of v0.4.0 has not been reported yet.**
> - **v0.6.0: NOT compiled yet and NOT tested on device.** Host-checked: syntax against a mock AML interface; the patcher against all 18 PED-like shaders from the owner's log (16 patched, 2 skipped, brackets balanced); the compile-failure fallback against a fake GL driver. **Unproven:** that the patched GLSL actually compiles on the device's GPU driver (no GLSL compiler was available here; the runtime fallback exists for this reason), that `HookPLT` works on `glCompileShader`, and the visual result (look, banding, rim brightness) and stability.

## Actual compilation status: **COMPILED AND ELF-VALIDATED BY GITHUB ACTIONS (1 run)**
The first CI run built `libsa_ped_endfield.so` and passed every workflow check (see "CI result" below). Load/runtime behaviour in GTA SA 2.10 ARM64 + AML remains **untested**: a successful build is not evidence that the plugin works in the game.

## CI result (from the run log supplied by the project owner)
| Item | Value |
|---|---|
| Repository | `ZenXontol/SA-PED-SHADER` |
| Run | https://github.com/ZenXontol/SA-PED-SHADER/actions/runs/48936692344 |
| NDK | r27c, `Pkg.Revision = 27.2.12479018` (assumption about 27.2.x confirmed) |
| Compile / link | `main.cpp`, `logger.cpp` -> `libsa_ped_endfield.so`, ABI `arm64-v8a` only; no compiler warnings in the log |
| Size | 19368 bytes |
| ELF header | Class `ELF64`, Type `DYN`, Machine `AArch64` |
| AML exports | `__GetModInfo`, `OnModLoad` present (GLOBAL DEFAULT FUNC) |
| SHA-256 | `2cf73da97d45240116024cf6a865e6d4023ac0d9137ebafa7e90d11f0841c7d8` |
| Artifact | `libsa_ped_endfield-arm64-v8a` (12758 bytes zipped) |
| Only warning | GitHub notice: `actions/checkout@v4` and `actions/upload-artifact@v4` are forced from Node 20 to Node 24 (not a build problem) |

## Upstream sources used
| Source | License | Used for |
|---|---|---|
| `gtasa-android-plugins-base-master.zip` (SHA-256 `a1dc9ab5…7785`) | MIT © 2026 0xavion | template structure, `build.sh`/`Android.mk` basis, bundled AML headers, logger, `stb_sprintf.h` |
| AML headers inside the template (`mod/`) | MIT © 2026 RusJJ | plugin interface |
| `AndroidModLoader-main.zip`, `aml-psdk-main.zip` | MIT / **GPL-3.0** | audited only; **no code taken** |

## Files created or changed (vs. upstream)
- **New:** `.github/workflows/build.yml`, `README.md`, `LICENSE` (status note), `NOTICE.md`, `BUILD_REPORT.md`, `CHANGELOG.md`, `src/main.cpp` (minimal entry, replaces demo).
- **Modified from template:** `Android.mk` (module `sa_ped_endfield`, 2 sources), `Application.mk` (arm64-v8a only), `build.sh` (NDK detection, ABI guard, ELF/exports checks), `.gitignore`.
- **Unmodified upstream (10 files, hash-verified):** `mod/amlmod.h`, `mod/iaml.h`, `mod/interface.h`, `mod/logger.h`, `mod/logger.cpp`, `mod/thirdparty/stb/stb_sprintf.h`, `.clang-format`, `licenses/AML.txt`, `licenses/stb.txt`, `licenses/gtasa-android-plugins-base.LICENSE.txt`.
- **Not included:** ImGui, demo/menu/music code, PSDK (`plugin-sdk/`), `build.ps1`, `create.*`, upstream release workflow.

## Checks that passed (host-side only)
- Upstream files byte-identical to the uploaded archive (SHA-256).
- `bash -n build.sh`.
- Workflow YAML parses; triggers are `push` to `main` and `workflow_dispatch`.
- The workflow's "Verify NDK and ARM64-only" step, run locally against a fake NDK folder: passes on a correct config; fails on non-arm64 `APP_ABI`, on a `plugin-sdk/` folder, and on a wrong NDK revision.
- `build.sh` without an NDK exits 2 with `BUILD BLOCKED`.
- `mod/logger.cpp` passes `g++ -fsyntax-only -Wall -Wextra` on x86_64 with stub Android headers.
- No shader, hook, RenderWare, `timecyc`/`colorcycle`, ImGui or PSDK references in code/build files (only "no hooks"-style comments).

## Checks NOT done
- ~~Real compile/link with NDK r27c~~ — done by CI (see above).
- ~~Exports `__GetModInfo` / `OnModLoad`~~ — confirmed by CI.
- ~~Workflow behaviour on GitHub~~ — worked on the first run.
- Not independently checked: the downloaded artifact's hash against the run log; the failure path of the workflow (log upload on failure) has never been triggered.
- Loading in AML, AML version compatibility, GTA SA 2.10 ARM64 runtime, logcat output, stability.

## Next evidence needed
Load test on a real device (AML version, GTA SA 2.10 ARM64): confirm the `.so` loads and `logcat` (tag `SA PED Endfield`) shows `v0.1.1 loaded (no hooks registered)`. Record the result here.
