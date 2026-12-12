# Attribution and file provenance

This project starts from **gtasa-android-plugins-base** (MIT, © 2026 0xavion), which bundles AML (MIT, © 2026 RusJJ) and stb (public domain/MIT). Upstream notices are kept in `licenses/`. This is a technical checklist, not legal advice. The license for this project's own code is not yet chosen (see `LICENSE`).

Upstream archive used: `gtasa-android-plugins-base-master.zip`, SHA-256 `a1dc9ab572dc31ce9800da0931190a26d385602c265fcaa58911e7e80ee67785`.

## Copied unmodified from upstream (byte-identical, hashes checked)
`mod/amlmod.h`, `mod/iaml.h`, `mod/interface.h`, `mod/logger.h`, `mod/logger.cpp`,
`mod/thirdparty/stb/stb_sprintf.h`, `.clang-format`,
`licenses/AML.txt`, `licenses/stb.txt`, `licenses/gtasa-android-plugins-base.LICENSE.txt` (upstream `LICENSE`).

## Derived from upstream and modified
`Android.mk`, `Application.mk`, `build.sh`, `.gitignore` (template files adapted for ARM64-only / this module),
`src/main.cpp` (replaces the template's demo `main.cpp`).

## New in this project
`.github/workflows/build.yml`, `README.md`, `LICENSE` (status note), `NOTICE.md`, `BUILD_REPORT.md`, `CHANGELOG.md`.

## Deliberately NOT included
- `plugin-sdk/` (AML PSDK, **GPL-3.0**): not needed by the baseline; no GPL code is in this tree or binary. CI fails if a `plugin-sdk/` folder appears, so adding it is a conscious step requiring a license review first.
- Dear ImGui, SAUtils, menu/GUI/music/demo code and their license files: unused.
- `build.ps1`, `create.*`, the upstream release workflow (built ARM32 and the `modtemplate` name).
