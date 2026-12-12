// SA-PED-ENDFIELD - baseline v0.1.0.
//
// Intentionally does nothing except register with AML and write one log line.
// NO hooks, NO events, NO render-state changes, NO memory patches.
// Structure derived from the main.cpp of gtasa-android-plugins-base (MIT, 0xavion).

#include <mod/amlmod.h>
#include <mod/logger.h>

#if !defined(__aarch64__)
#error "SA PED ENDFIELD is ARM64-only (arm64-v8a). Do not build for other ABIs."
#endif
static_assert(sizeof(void *) == 8, "ARM64 (64-bit) build required");

MYMOD(sa_ped_endfield, SAPedEndfield, 0.1.0, SAPedEndfieldProject)

ON_MOD_LOAD() {
    logger->SetTag("SA PED Endfield");
    logger->Info("baseline v0.1.0 loaded (no hooks registered)");
}
