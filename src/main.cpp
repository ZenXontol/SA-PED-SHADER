// SA-PED-ENDFIELD - v0.2.0 ped-render instrumentation (LOG ONLY).
//
// What this build does:
//   * hooks CPed::Render through AML (aml->Hook on the exported symbol), calls the ORIGINAL
//     function unchanged every time, and only counts calls;
//   * writes status text files so progress can be checked with a file manager.
// What it does NOT do: no shaders, no RenderWare/render-state changes, no game-memory writes,
// no timecyc/colorcycle changes, no screen filter. The picture must look identical to vanilla.
// Emergency switch: create an empty file named sa_ped_endfield_disable.txt in the game's
// Android/data/<package>/files folder (or the AML config folder) and the hook is not installed.
//
// Structure derived from the main.cpp of gtasa-android-plugins-base (MIT, 0xavion).

#include <atomic>
#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#if !defined(__aarch64__)
#error "SA-PED-ENDFIELD is ARM64-only (arm64-v8a). Do not build for other ABIs."
#endif
static_assert(sizeof(void *) == 8, "ARM64 (64-bit) build required");

MYMOD(sa_ped_endfield, SAPedEndfield, 0.2.0, SAPedEndfieldProject)

#define SAPE_VERSION "0.2.0"
#define SAPE_LOADED_FILE "sa_ped_endfield_loaded.txt"
#define SAPE_STATUS_FILE "sa_ped_endfield_status.txt"
#define SAPE_DISABLE_FILE "sa_ped_endfield_disable.txt"
#define SAPE_PED_RENDER_SYM "_ZN4CPed6RenderEv" // CPed::Render(), same symbol the PSDK uses
#define SAPE_STATUS_EVERY 1500                   // rewrite status file every N CPed::Render calls

static char g_dirs[3][400];
static int g_dirCount = 0;

static uint64_t NowNs() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void AddDir(const char *dir) {
    if (dir == NULL || dir[0] == '\0' || g_dirCount >= 3)
        return;
    for (int i = 0; i < g_dirCount; ++i)
        if (strcmp(g_dirs[i], dir) == 0)
            return;
    snprintf(g_dirs[g_dirCount++], sizeof(g_dirs[0]), "%s", dir);
}

// Writes name=body into every known folder. Returns how many folders succeeded.
static int WriteEverywhere(const char *name, const char *body) {
    int ok = 0;
    for (int i = 0; i < g_dirCount; ++i) {
        char path[512];
        int n = snprintf(path, sizeof(path), "%s/%s", g_dirs[i], name);
        if (n <= 0 || n >= (int)sizeof(path))
            continue;
        FILE *f = fopen(path, "w");
        if (f == NULL)
            continue;
        fputs(body, f);
        fclose(f);
        ++ok;
    }
    return ok;
}

static bool DisableFileExists() {
    for (int i = 0; i < g_dirCount; ++i) {
        char path[512];
        int n = snprintf(path, sizeof(path), "%s/%s", g_dirs[i], SAPE_DISABLE_FILE);
        if (n > 0 && n < (int)sizeof(path) && access(path, F_OK) == 0)
            return true;
    }
    return false;
}

// ---- CPed::Render instrumentation (log only) --------------------------------------------------

static void (*g_origPedRender)(void *) = NULL;
static std::atomic<uint64_t> g_renderCalls{0};
static uint64_t g_firstCallNs = 0;
static const char *g_hookState = "not attempted";

static void WriteStatus(uint64_t calls, void *lastPed) {
    double secs = (double)(NowNs() - g_firstCallNs) / 1e9;
    char body[640];
    snprintf(body, sizeof(body),
             "SA-PED-ENDFIELD v" SAPE_VERSION " status\n"
             "Hook CPed::Render: %s\n"
             "CPed::Render calls so far: %llu\n"
             "Seconds since first call: %.1f\n"
             "Average calls per second: %.1f\n"
             "Last CPed pointer: %p\n"
             "Visual changes: none (log only)\n",
             g_hookState, (unsigned long long)calls, secs, secs > 0.0 ? (double)calls / secs : 0.0, lastPed);
    WriteEverywhere(SAPE_STATUS_FILE, body);
}

// Runs on the game's render thread: keep it tiny. The original is ALWAYS called.
static void Hook_PedRender(void *ped) {
    uint64_t n = g_renderCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n == 1) {
        g_firstCallNs = NowNs();
        logger->Info("first CPed::Render call, ped=%p", ped);
        g_hookState = "installed, calls observed";
        WriteStatus(n, ped);
    } else if (n % SAPE_STATUS_EVERY == 0) {
        WriteStatus(n, ped);
    }
    if (g_origPedRender != NULL)
        g_origPedRender(ped);
}

ON_MOD_LOAD() {
    logger->SetTag("SA PED Endfield");
    logger->Info("v" SAPE_VERSION " loading");

    if (aml == NULL) {
        logger->Error("AML interface missing; nothing done");
        return;
    }
    AddDir(aml->GetAndroidDataPath());
    AddDir(aml->GetConfigPath());
    AddDir(aml->GetInternalPath());

    uintptr_t gameBase = aml->GetLib("libGTASA.so");
    logger->Info("libGTASA.so base = 0x%llx", (unsigned long long)gameBase);

    char body[512];
    snprintf(body, sizeof(body),
             "SA-PED-ENDFIELD v" SAPE_VERSION " was loaded by AML.\n"
             "Build: " __DATE__ " " __TIME__ " (compile time)\n"
             "libGTASA.so found by AML: %s\n"
             "Android API: %d\n"
             "See %s for CPed::Render hook progress.\n",
             gameBase != 0 ? "yes" : "NO", aml->GetAndroidVersion(), SAPE_STATUS_FILE);
    WriteEverywhere(SAPE_LOADED_FILE, body);

    if (DisableFileExists()) {
        g_hookState = "NOT installed (disable file present)";
        logger->Info("%s found: hook skipped", SAPE_DISABLE_FILE);
        WriteStatus(0, NULL);
        return;
    }
    if (gameBase == 0) {
        g_hookState = "NOT installed (libGTASA.so not found)";
        WriteStatus(0, NULL);
        return;
    }

    // Breadcrumb BEFORE touching anything, so a crash here is visible in the status file.
    g_hookState = "installing (if this stays, the game crashed during install)";
    g_firstCallNs = NowNs();
    WriteStatus(0, NULL);

    void *lib = aml->GetLibHandle("libGTASA.so");
    uintptr_t sym = (lib != NULL) ? aml->GetSym(lib, SAPE_PED_RENDER_SYM) : 0;
    if (sym == 0) {
        g_hookState = "NOT installed (symbol " SAPE_PED_RENDER_SYM " not found)";
        logger->Error("%s", g_hookState);
        WriteStatus(0, NULL);
        return;
    }
    logger->Info("CPed::Render at 0x%llx", (unsigned long long)sym);

    if (aml->Hook((void *)sym, (void *)&Hook_PedRender, (void **)&g_origPedRender) && g_origPedRender != NULL) {
        g_hookState = "installed, waiting for first call (no ped rendered yet)";
        logger->Info("CPed::Render hook installed (log only)");
    } else {
        g_origPedRender = NULL;
        g_hookState = "NOT installed (aml->Hook failed)";
        logger->Error("%s", g_hookState);
    }
    WriteStatus(0, NULL);
}
