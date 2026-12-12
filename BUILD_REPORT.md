# BUILD REPORT — SA-PED-ENDFIELD (CI result table below is for v0.1.0)

> **Status by version**
> - v0.1.0: built by CI (run 48936692344), hash `2cf73da9…`.
> - v0.1.1: built by CI (`.so` SHA-256 `c6ae4004bc3f38be1563fbfa0accce20ff5e137718b3ee7346452bb7329c6754`) and **confirmed loaded by AML on a real device** via its marker file (AML found `libGTASA.so`, Android API 33). This is the first runtime evidence.
> - v0.2.0: built by CI and **tested on device**: status file reported `Hook CPed::Render: installed, calls observed`, 16500 calls in 71.6 s (230.3/s), no crash observed. Short test only; long-session stability not established.
> - v0.3.0: built by CI and **tested on device**: status `Symbol dump: done`; 21931 exported symbols dumped from `libGTASA.so`.
> - **v0.5.0: NOT compiled yet and NOT tested on device.** Adds the shader source log. Host-checked: syntax against a mock AML interface; import-slot scanner and logger logic. **Unproven:** that `libGTASA.so` imports `glShaderSource` through a slot the scanner finds (the `gl_imports` file will show), that `HookPLT` on that slot works, and that the log does not disturb the game. Includes everything of v0.4.0 below.
> - **v0.4.0 (included in v0.5.0): NOT tested on device.** First version that changes the picture (PED-only ambient light). Checked so far: host syntax check against a mock AML interface; host tests of config parsing and of the hook logic against fake game functions. **Unproven:** that the two lighting hooks install, that `AmbientLightColourForFrame_PedsCarsAndObjects` is a 4-float `RwRGBAReal` (assumed from RenderWare/GTA SA conventions, not verified on this build), that `CPed::RemoveLighting` + `SetAmbientColours()` fully restore the ambient (a leak onto non-ped entities is the main risk), and visual result and stability.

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
