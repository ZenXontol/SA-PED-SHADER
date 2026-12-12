# BUILD REPORT — SA-PED-ENDFIELD baseline v0.1.0

## Actual compilation status: **NOT YET COMPILED**
No Android NDK was available where this repository was prepared. **No `.so` has been built by the preparer.** The first real compilation will be the first GitHub Actions run. Until that run succeeds, nothing here is claimed to build. Even after it succeeds, load/runtime behaviour in GTA SA 2.10 ARM64 + AML remains **untested**.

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
- Real compile/link with NDK r27c (CI will do this).
- `src/main.cpp` syntax: not verified on host (needs real JNI headers via `iaml.h`).
- That `__GetModInfo` / `OnModLoad` are exported (CI checks this and fails if missing).
- Behaviour of the workflow on GitHub itself (action versions `actions/checkout@v4`, `nttld/setup-ndk@v1`, `actions/upload-artifact@v4`; assumption that r27c reports `Pkg.Revision 27.2.x`).
- Loading in AML, AML version compatibility, GTA SA 2.10 ARM64 runtime, logcat output, stability.

## Update after first CI run
Record here: run URL, NDK revision, warnings, `llvm-readelf -h` output, SHA-256 of the `.so`.
