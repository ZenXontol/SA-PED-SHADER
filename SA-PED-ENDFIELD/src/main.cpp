// SA-PED-ENDFIELD - v0.1.1 load-proof build.
//
// Still NO hooks, NO events, NO render-state changes, NO memory patches, NO game-memory writes.
// It only (a) logs to logcat and (b) writes a small text file so a user can confirm on-device,
// with a file manager, that AML actually loaded this plugin.
// Structure derived from the main.cpp of gtasa-android-plugins-base (MIT, 0xavion).

#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#if !defined(__aarch64__)
#error "SA-PED-ENDFIELD is ARM64-only (arm64-v8a). Do not build for other ABIs."
#endif
static_assert(sizeof(void *) == 8, "ARM64 (64-bit) build required");

MYMOD(sa_ped_endfield, SAPedEndfield, 0.1.1, SAPedEndfieldProject)

#define SAPE_VERSION "0.1.1"
#define SAPE_MARKER_NAME "sa_ped_endfield_loaded.txt"

// Writes the marker into dir (if dir is usable). Returns true on success.
static bool WriteMarker(const char *dir, const char *body) {
    if (dir == NULL || dir[0] == '\0')
        return false;
    char path[512];
    int n = snprintf(path, sizeof(path), "%s/%s", dir, SAPE_MARKER_NAME);
    if (n <= 0 || n >= (int)sizeof(path))
        return false;
    FILE *f = fopen(path, "w");
    if (f == NULL) {
        logger->Error("marker: cannot open %s", path);
        return false;
    }
    fputs(body, f);
    fclose(f);
    logger->Info("marker written: %s", path);
    return true;
}

ON_MOD_LOAD() {
    logger->SetTag("SA PED Endfield");
    logger->Info("baseline v" SAPE_VERSION " loaded (no hooks registered)");

    // Read-only lookup of the game library base address; nothing is patched or hooked.
    uintptr_t gameBase = (aml != NULL) ? aml->GetLib("libGTASA.so") : 0;
    logger->Info("libGTASA.so base = 0x%llx", (unsigned long long)gameBase);

    char body[768];
    snprintf(body, sizeof(body),
             "SA-PED-ENDFIELD v" SAPE_VERSION " was loaded by AML.\n"
             "Build: " __DATE__ " " __TIME__ " (compile time)\n"
             "Hooks registered: none. Visual changes: none.\n"
             "libGTASA.so found by AML: %s\n"
             "Android API: %d\n",
             gameBase != 0 ? "yes" : "NO",
             (aml != NULL) ? aml->GetAndroidVersion() : -1);

    // Try several AML-provided folders; any one is enough to prove the load.
    bool any = false;
    if (aml != NULL) {
        any |= WriteMarker(aml->GetAndroidDataPath(), body);
        any |= WriteMarker(aml->GetConfigPath(), body);
        any |= WriteMarker(aml->GetInternalPath(), body);
    }
    if (!any)
        logger->Error("marker: could not be written to any folder");
}
