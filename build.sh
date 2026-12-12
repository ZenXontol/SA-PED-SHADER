#!/usr/bin/env bash
# Build libsa_ped_endfield.so (arm64-v8a only) with the Android NDK.
# Adapted from build.sh of gtasa-android-plugins-base (MIT, 0xavion).
# Exit codes: 0 ok | 2 NDK missing | 3 ABI config wrong | 4 .so missing | 5 ELF check failed | 6 readelf missing
# It never reports success unless a valid AArch64 .so was actually produced.
set -euo pipefail
cd "$(dirname "$0")"

MODULE=sa_ped_endfield
OUT=libs/arm64-v8a/lib${MODULE}.so

is_ndk() { [ -n "${1:-}" ] && { [ -f "$1/ndk-build" ] || [ -f "$1/build/ndk-build" ]; }; }

NDK_PATH=
for d in "${ANDROID_NDK_HOME:-}" "${ANDROID_NDK_ROOT:-}" "${ANDROID_NDK:-}"; do
    is_ndk "$d" && { NDK_PATH=$d; break; }
done
if [ -z "$NDK_PATH" ] && [ -f NDKPath.txt ]; then
    read -r p <NDKPath.txt || true
    p=${p%$'\r'}
    is_ndk "$p" && NDK_PATH=$p
fi
if [ -z "$NDK_PATH" ]; then
    echo "BUILD BLOCKED: Android NDK not found." >&2
    echo "Set ANDROID_NDK_HOME or put the NDK path (folder containing ndk-build) in NDKPath.txt. Target: r27c." >&2
    exit 2
fi
echo "NDK located at: $NDK_PATH"
grep -E 'Pkg.Revision' "$NDK_PATH/source.properties" 2>/dev/null || echo "NDK revision: unknown (no source.properties)"

# ABI guard: refuse anything that is not arm64-v8a only.
if ! grep -Eq '^APP_ABI[[:space:]]*:=[[:space:]]*arm64-v8a[[:space:]]*$' Application.mk; then
    echo "ERROR: Application.mk must contain exactly 'APP_ABI := arm64-v8a'." >&2
    exit 3
fi

NDK_BUILD="$NDK_PATH/ndk-build"
[ -f "$NDK_BUILD" ] || NDK_BUILD="$NDK_PATH/build/ndk-build"

rm -rf libs obj
echo "[BUILD] ndk-build in $PWD"
"$NDK_BUILD" NDK_PROJECT_PATH=. APP_BUILD_SCRIPT=./Android.mk NDK_APPLICATION_MK=./Application.mk NDK_DEBUG=0

[ -f "$OUT" ] || { echo "ERROR: $OUT was not produced." >&2; exit 4; }

# Only arm64-v8a may exist under libs/.
OTHER=$(find libs -type f -name '*.so' ! -path 'libs/arm64-v8a/*' || true)
[ -z "$OTHER" ] || { echo "ERROR: non-arm64 libraries produced: $OTHER" >&2; exit 5; }

# ELF verification with the NDK's llvm-readelf.
READELF=$(ls "$NDK_PATH"/toolchains/llvm/prebuilt/*/bin/llvm-readelf 2>/dev/null | head -n1 || true)
[ -n "$READELF" ] || READELF=$(command -v llvm-readelf || true)
[ -n "$READELF" ] || { echo "ERROR: llvm-readelf not found; cannot validate ELF." >&2; exit 6; }
echo "--- $READELF -h $OUT ---"
HDR=$("$READELF" -h "$OUT")
echo "$HDR" | grep -E 'Class|Machine|Type'
echo "$HDR" | grep -Eq 'Class:[[:space:]]+ELF64' || { echo "ERROR: not ELF64." >&2; exit 5; }
echo "$HDR" | grep -q 'AArch64' || { echo "ERROR: Machine is not AArch64." >&2; exit 5; }
echo "--- AML entry points (must be exported) ---"
SYMS=$("$READELF" --dyn-syms -W "$OUT")
for s in __GetModInfo OnModLoad; do
    echo "$SYMS" | grep -Eq "[[:space:]]$s\$" || { echo "ERROR: export '$s' missing." >&2; exit 5; }
    echo "ok: $s"
done
sha256sum "$OUT"
echo "[BUILD] Compiled and ELF-validated: $OUT (load/runtime on GTA SA 2.10 ARM64 NOT tested)"
