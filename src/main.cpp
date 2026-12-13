// SA-PED-ENDFIELD - v0.7.0: PED shader patch (v0.6.0) + ambient (v0.4.0) + shader log + program-pairing log.
//
// v0.4.0 adds ONE visual change: after CPed::SetupLighting the ambient light colour used for that
// ped is multiplied by a configurable scale/tint (sa_ped_endfield.cfg); CPed::RemoveLighting then
// restores the frame ambient. Only peds are affected. No shaders, no RenderWare/world/timecyc edits.
// v0.5.0 adds a READ-ONLY, one-time log of the game's own GLSL shader sources (hook on the game's
// glShaderSource import; the original is always called with the unchanged source), so the PED
// skinning shader can be identified from the owner's own game instead of guessed.
// v0.6.0 patches the game's own PED vertex shaders (the 16 lit, skinned variants seen in the owner's
// shader log) before they are compiled: a soft toon ramp on the main directional light, a rim light,
// and a tighter specular highlight. Only shaders that contain the exact anchor lines are touched.
// Safety net: if the GPU driver rejects a patched shader, the ORIGINAL source is restored and recompiled.
// v0.7.0 adds a READ-ONLY, one-time log of which vertex shader is linked with which fragment shader
// (hooks on the game's glAttachShader / glLinkProgram imports; originals always called unchanged).
// It is stage 1 of per-pixel PED shading: it tells us which fragment shaders PED programs use.
// Everything below describes the earlier instrumentation, which is still active:
// What this build does:
//   * hooks CPed::Render through AML (aml->Hook on the exported symbol), calls the ORIGINAL
//     function unchanged every time, and only counts calls;
//   * writes status text files so progress can be checked with a file manager;
//   * once per install, READS the dynamic symbol table of the loaded libGTASA.so and writes the
//     symbol names/offsets to text files (read-only; used to pick a safe lighting/material hook).
// What it does NOT do: no shaders, no RenderWare/render-state changes, no game-memory writes,
// no timecyc/colorcycle changes, no screen filter. The picture must look identical to vanilla.
// Emergency switch: create an empty file named sa_ped_endfield_disable.txt in the game's
// Android/data/<package>/files folder (or the AML config folder) and the hook is not installed.
//
// Structure derived from the main.cpp of gtasa-android-plugins-base (MIT, 0xavion).

#include <atomic>
#include <map>
#include <string>
#include <vector>
#include <cmath>
#include <elf.h>
#include <link.h>
#include <mod/amlmod.h>
#include <mod/logger.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#if !defined(__aarch64__)
#error "SA-PED-ENDFIELD is ARM64-only (arm64-v8a). Do not build for other ABIs."
#endif
static_assert(sizeof(void *) == 8, "ARM64 (64-bit) build required");

MYMOD(sa_ped_endfield, SAPedEndfield, 0.7.0, SAPedEndfieldProject)

#define SAPE_VERSION "0.7.0"
#define SAPE_LOADED_FILE "sa_ped_endfield_loaded.txt"
#define SAPE_STATUS_FILE "sa_ped_endfield_status.txt"
#define SAPE_DISABLE_FILE "sa_ped_endfield_disable.txt"
#define SAPE_CFG_FILE "sa_ped_endfield.cfg"
#define SAPE_SYM_ALL_FILE "sa_ped_endfield_symbols_all.txt"
#define SAPE_SYM_FILTERED_FILE "sa_ped_endfield_symbols_filtered.txt"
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


// ---- Read-only dump of libGTASA.so's exported symbols -----------------------------------------

struct PhdrCtx {
    uintptr_t base;
    const ElfW(Phdr) *phdr;
    int phnum;
    bool found;
};

static int PhdrCb(struct dl_phdr_info *info, size_t, void *data) {
    PhdrCtx *c = (PhdrCtx *)data;
    if (info->dlpi_name != NULL && strstr(info->dlpi_name, "libGTASA.so") != NULL) {
        c->base = (uintptr_t)info->dlpi_addr;
        c->phdr = info->dlpi_phdr;
        c->phnum = info->dlpi_phnum;
        c->found = true;
        return 1;
    }
    return 0;
}

static uintptr_t FixPtr(uintptr_t p, uintptr_t base) { return p < base ? p + base : p; }

static char Lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

// Case-insensitive substring test (own implementation: no dependency on libc extensions).
static bool ContainsNoCase(const char *hay, const char *needle) {
    size_t nl = strlen(needle);
    for (; *hay != '\0'; ++hay) {
        size_t i = 0;
        while (i < nl && hay[i] != '\0' && Lower(hay[i]) == Lower(needle[i]))
            ++i;
        if (i == nl)
            return true;
    }
    return false;
}

// Keywords that may point at lighting / material / ped rendering code.
static const char *const kKeywords[] = {"Light",     "Ambient",   "Directional", "RwRenderState", "RwIm",
                                        "RpMaterial", "RpAtomic", "RpClump",     "RpGeometry",    "RpSkin",
                                        "Skin",       "Shader",   "RwTexture",   "RwFrame",       "RwCamera",
                                        "CPed",       "CTimeCycle", "CVisibilityPlugins", "ColourSet"};

static bool MatchesKeyword(const char *name) {
    for (size_t i = 0; i < sizeof(kKeywords) / sizeof(kKeywords[0]); ++i)
        if (ContainsNoCase(name, kKeywords[i]))
            return true;
    return false;
}

static const char *DumpSymbols() {
    if (g_dirCount == 0)
        return "skipped (no writable folder)";
    char allPath[512];
    snprintf(allPath, sizeof(allPath), "%s/%s", g_dirs[0], SAPE_SYM_ALL_FILE);
    if (access(allPath, F_OK) == 0)
        return "skipped (already dumped; delete sa_ped_endfield_symbols_all.txt to redo)";

    PhdrCtx ctx = {0, NULL, 0, false};
    dl_iterate_phdr(PhdrCb, &ctx);
    if (!ctx.found)
        return "failed (libGTASA.so not found by dl_iterate_phdr)";

    const ElfW(Dyn) *dyn = NULL;
    for (int i = 0; i < ctx.phnum; ++i)
        if (ctx.phdr[i].p_type == PT_DYNAMIC)
            dyn = (const ElfW(Dyn) *)(ctx.base + ctx.phdr[i].p_vaddr);
    if (dyn == NULL)
        return "failed (no PT_DYNAMIC)";

    uintptr_t symtab = 0, strtab = 0, hash = 0, gnuHash = 0;
    size_t strsz = 0;
    for (const ElfW(Dyn) *d = dyn; d->d_tag != DT_NULL; ++d) {
        switch (d->d_tag) {
        case DT_SYMTAB: symtab = FixPtr(d->d_un.d_ptr, ctx.base); break;
        case DT_STRTAB: strtab = FixPtr(d->d_un.d_ptr, ctx.base); break;
        case DT_STRSZ: strsz = d->d_un.d_val; break;
        case DT_HASH: hash = FixPtr(d->d_un.d_ptr, ctx.base); break;
        case DT_GNU_HASH: gnuHash = FixPtr(d->d_un.d_ptr, ctx.base); break;
        default: break;
        }
    }
    if (symtab == 0 || strtab == 0 || strsz == 0)
        return "failed (dynamic section incomplete)";

    size_t count = 0;
    if (hash != 0) {
        count = ((const uint32_t *)hash)[1]; // nchain == number of symbols
    } else if (gnuHash != 0) {
        const uint32_t *g = (const uint32_t *)gnuHash;
        uint32_t nbuckets = g[0], symoffset = g[1], bloomSize = g[2];
        const uint32_t *buckets = (const uint32_t *)((const ElfW(Addr) *)(g + 4) + bloomSize);
        const uint32_t *chain = buckets + nbuckets;
        uint32_t maxIdx = 0;
        for (uint32_t b = 0; b < nbuckets; ++b)
            if (buckets[b] > maxIdx)
                maxIdx = buckets[b];
        if (maxIdx < symoffset) {
            count = symoffset;
        } else {
            uint32_t idx = maxIdx;
            while (idx - symoffset < 400000u && !(chain[idx - symoffset] & 1u))
                ++idx;
            count = (size_t)idx + 1;
        }
    } else if (strtab > symtab) {
        count = (strtab - symtab) / sizeof(ElfW(Sym));
    }
    if (count == 0 || count > 400000)
        return "failed (implausible symbol count)";

    FILE *fAll = fopen(allPath, "w");
    FILE *fFilt[3] = {NULL, NULL, NULL};
    for (int i = 0; i < g_dirCount; ++i) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", g_dirs[i], SAPE_SYM_FILTERED_FILE);
        fFilt[i] = fopen(path, "w");
    }
    if (fAll == NULL)
        return "failed (cannot open output file)";

    fprintf(fAll, "# libGTASA.so exported symbols: <offset from base> <name>\n# base=0x%llx count=%zu\n",
            (unsigned long long)ctx.base, count);
    size_t written = 0, filtered = 0;
    const ElfW(Sym) *syms = (const ElfW(Sym) *)symtab;
    for (size_t i = 0; i < count; ++i) {
        const ElfW(Sym) &sy = syms[i];
        if (sy.st_name == 0 || sy.st_name >= strsz || sy.st_shndx == SHN_UNDEF)
            continue;
        const char *name = (const char *)(strtab + sy.st_name);
        fprintf(fAll, "%llx %s\n", (unsigned long long)sy.st_value, name);
        ++written;
        if (filtered < 4000 && MatchesKeyword(name)) {
            for (int k = 0; k < g_dirCount; ++k)
                if (fFilt[k] != NULL)
                    fprintf(fFilt[k], "%llx %s\n", (unsigned long long)sy.st_value, name);
            ++filtered;
        }
    }
    fclose(fAll);
    for (int k = 0; k < g_dirCount; ++k)
        if (fFilt[k] != NULL)
            fclose(fFilt[k]);
    logger->Info("symbol dump: %zu symbols, %zu in filtered file", written, filtered);
    return "done";
}


// ---- PED-only ambient light (the one visual change of v0.4.0) ---------------------------------

struct RwRGBAReal {
    float red, green, blue, alpha;
};

struct PedLightConfig {
    bool enabled = true;
    float ambientScale = 1.30f;
    float tintR = 1.0f, tintG = 1.0f, tintB = 1.0f;
    bool logShaders = true;
    bool logPrograms = true; // one-time vertex/fragment pairing log (v0.7.0)
    // PED shader patch (v0.6.0)
    bool pedShader = true;
    float toon = 0.65f;       // 0 = original N.L, 1 = full soft ramp
    float rimStrength = 0.35f;
    float rimPower = 3.0f;
    float rimR = 0.70f, rimG = 0.88f, rimB = 1.00f;
    float specPower = 12.0f;  // original game value: 4.0
    float specAmount = 0.22f; // original game value: 0.125
};
static PedLightConfig g_cfg;
static char g_cfgSource[560] = "defaults (no config file)";

static float ClampF(float v, float lo, float hi, float fallback) {
    if (!std::isfinite(v))
        return fallback;
    return v < lo ? lo : (v > hi ? hi : v);
}

static void ParseConfigText(const char *text) {
    char line[160];
    const char *p = text;
    while (*p != '\0') {
        size_t n = 0;
        while (*p != '\0' && *p != '\n' && n < sizeof(line) - 1)
            line[n++] = *p++;
        while (*p != '\0' && *p != '\n')
            ++p;
        if (*p == '\n')
            ++p;
        line[n] = '\0';
        if (line[0] == '#' || line[0] == ';')
            continue;
        char *eq = strchr(line, '=');
        if (eq == NULL)
            continue;
        *eq = '\0';
        const char *key = line;
        float v = (float)atof(eq + 1);
        if (strcmp(key, "enabled") == 0)
            g_cfg.enabled = v != 0.0f;
        else if (strcmp(key, "ambient_scale") == 0)
            g_cfg.ambientScale = ClampF(v, 0.0f, 4.0f, 1.30f);
        else if (strcmp(key, "tint_r") == 0)
            g_cfg.tintR = ClampF(v, 0.0f, 4.0f, 1.0f);
        else if (strcmp(key, "tint_g") == 0)
            g_cfg.tintG = ClampF(v, 0.0f, 4.0f, 1.0f);
        else if (strcmp(key, "tint_b") == 0)
            g_cfg.tintB = ClampF(v, 0.0f, 4.0f, 1.0f);
        else if (strcmp(key, "log_shaders") == 0)
            g_cfg.logShaders = v != 0.0f;
        else if (strcmp(key, "log_programs") == 0)
            g_cfg.logPrograms = v != 0.0f;
        else if (strcmp(key, "ped_shader") == 0)
            g_cfg.pedShader = v != 0.0f;
        else if (strcmp(key, "toon") == 0)
            g_cfg.toon = ClampF(v, 0.0f, 1.0f, 0.65f);
        else if (strcmp(key, "rim_strength") == 0)
            g_cfg.rimStrength = ClampF(v, 0.0f, 2.0f, 0.35f);
        else if (strcmp(key, "rim_power") == 0)
            g_cfg.rimPower = ClampF(v, 0.5f, 8.0f, 3.0f);
        else if (strcmp(key, "rim_r") == 0)
            g_cfg.rimR = ClampF(v, 0.0f, 2.0f, 0.70f);
        else if (strcmp(key, "rim_g") == 0)
            g_cfg.rimG = ClampF(v, 0.0f, 2.0f, 0.88f);
        else if (strcmp(key, "rim_b") == 0)
            g_cfg.rimB = ClampF(v, 0.0f, 2.0f, 1.00f);
        else if (strcmp(key, "spec_power") == 0)
            g_cfg.specPower = ClampF(v, 1.0f, 64.0f, 12.0f);
        else if (strcmp(key, "spec_amount") == 0)
            g_cfg.specAmount = ClampF(v, 0.0f, 2.0f, 0.22f);
    }
}

static void LoadConfig() {
    static const char kDefault[] =
        "# SA-PED-ENDFIELD config (read once at game start; restart the game after editing)\n"
        "# enabled=0 turns the ped lighting change off.\n"
        "# Final ped ambient = game ambient * ambient_scale * tint (each channel). 1.0 = unchanged.\n"
        "enabled=1\n"
        "ambient_scale=1.30\n"
        "tint_r=1.00\n"
        "tint_g=1.00\n"
        "tint_b=1.00\n"
        "# log_shaders=1 writes the game's shader sources once (then stays off until the log files are deleted).\n"
        "log_shaders=1\n"
        "# log_programs=1 writes which vertex/fragment shaders are linked together (once, then off).\n"
        "log_programs=1\n"
        "# PED shader look (v0.6.0). ped_shader=0 keeps the game's original PED shaders.\n"
        "ped_shader=1\n"
        "toon=0.65\n"
        "rim_strength=0.35\n"
        "rim_power=3.0\n"
        "rim_r=0.70\n"
        "rim_g=0.88\n"
        "rim_b=1.00\n"
        "spec_power=12.0\n"
        "spec_amount=0.22\n";
    for (int i = 0; i < g_dirCount; ++i) {
        char path[512];
        int n = snprintf(path, sizeof(path), "%s/%s", g_dirs[i], SAPE_CFG_FILE);
        if (n <= 0 || n >= (int)sizeof(path))
            continue;
        FILE *f = fopen(path, "r");
        if (f == NULL)
            continue;
        char buf[2048];
        size_t got = fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
        buf[got] = '\0';
        ParseConfigText(buf);
        snprintf(g_cfgSource, sizeof(g_cfgSource), "%s", path);
        return;
    }
    // No config yet: create a default one in the first folder so it can be edited with a file manager.
    if (g_dirCount > 0) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", g_dirs[0], SAPE_CFG_FILE);
        FILE *f = fopen(path, "w");
        if (f != NULL) {
            fputs(kDefault, f);
            fclose(f);
            snprintf(g_cfgSource, sizeof(g_cfgSource), "defaults, written to %s", path);
        }
    }
}

static void (*g_origSetupLighting)(void *) = NULL;
static void (*g_origRemoveLighting)(void *, bool) = NULL;
static void (*g_setAmbientRGBA)(RwRGBAReal *) = NULL; // _Z17SetAmbientColoursP10RwRGBAReal
static void (*g_setAmbientFrame)() = NULL;            // _Z17SetAmbientColoursv (frame ambient)
static const RwRGBAReal *g_pedAmbientVar = NULL;      // AmbientLightColourForFrame_PedsCarsAndObjects
static bool g_pedLightModified = false;
static std::atomic<uint64_t> g_lightMods{0};
static RwRGBAReal g_lastOrig = {0, 0, 0, 0}, g_lastNew = {0, 0, 0, 0};
static const char *g_lightState = "not attempted";

static bool PlausibleColour(const RwRGBAReal &c) {
    return std::isfinite(c.red) && std::isfinite(c.green) && std::isfinite(c.blue) && c.red >= 0.0f &&
           c.green >= 0.0f && c.blue >= 0.0f && c.red <= 8.0f && c.green <= 8.0f && c.blue <= 8.0f;
}

// Original first, then adjust ONLY the ambient colour for this ped.
static void Hook_PedSetupLighting(void *ped) {
    g_origSetupLighting(ped);
    if (!g_cfg.enabled || g_pedAmbientVar == NULL || g_setAmbientRGBA == NULL)
        return;
    RwRGBAReal o = *g_pedAmbientVar;
    if (!PlausibleColour(o))
        return;
    RwRGBAReal n = {ClampF(o.red * g_cfg.ambientScale * g_cfg.tintR, 0.0f, 3.0f, o.red),
                    ClampF(o.green * g_cfg.ambientScale * g_cfg.tintG, 0.0f, 3.0f, o.green),
                    ClampF(o.blue * g_cfg.ambientScale * g_cfg.tintB, 0.0f, 3.0f, o.blue), o.alpha};
    g_setAmbientRGBA(&n);
    g_pedLightModified = true;
    g_lastOrig = o;
    g_lastNew = n;
    g_lightMods.fetch_add(1, std::memory_order_relaxed);
}

// Original first, then put the frame ambient back if (and only if) we changed it for this ped.
static void Hook_PedRemoveLighting(void *ped, bool flag) {
    g_origRemoveLighting(ped, flag);
    if (g_pedLightModified) {
        g_pedLightModified = false;
        if (g_setAmbientFrame != NULL)
            g_setAmbientFrame();
    }
}


// ---- One-time, read-only log of the game's GLSL shader sources --------------------------------

#define SAPE_SHADER_INDEX_FILE "sa_ped_endfield_shaders_index.txt"
#define SAPE_SHADER_PED_FILE "sa_ped_endfield_shaders_ped.txt"
#define SAPE_SHADER_ALL_FILE "sa_ped_endfield_shaders_all.txt"
#define SAPE_GL_IMPORTS_FILE "sa_ped_endfield_gl_imports.txt"

static const char *g_shaderState = "not attempted";
static const char *g_programState = "not attempted";
static uint64_t g_seenShaders[512];
static int g_seenShaderCount = 0;
static int g_pedLikeShaders = 0;
static size_t g_allBytes = 0, g_pedBytes = 0;

struct DynInfo {
    bool ok;
    uintptr_t base, symtab, strtab, jmprel, rela;
    size_t strsz, pltrelsz, relasz;
};

static DynInfo GetDynInfo(const char *libName) {
    DynInfo d = {false, 0, 0, 0, 0, 0, 0, 0, 0};
    struct Ctx {
        const char *name;
        uintptr_t base;
        const ElfW(Phdr) * phdr;
        int phnum;
        bool found;
    } ctx = {libName, 0, NULL, 0, false};
    dl_iterate_phdr(
        [](struct dl_phdr_info *info, size_t, void *data) -> int {
            Ctx *c = (Ctx *)data;
            if (info->dlpi_name != NULL && strstr(info->dlpi_name, c->name) != NULL) {
                c->base = (uintptr_t)info->dlpi_addr;
                c->phdr = info->dlpi_phdr;
                c->phnum = info->dlpi_phnum;
                c->found = true;
                return 1;
            }
            return 0;
        },
        &ctx);
    if (!ctx.found)
        return d;
    const ElfW(Dyn) *dyn = NULL;
    for (int i = 0; i < ctx.phnum; ++i)
        if (ctx.phdr[i].p_type == PT_DYNAMIC)
            dyn = (const ElfW(Dyn) *)(ctx.base + ctx.phdr[i].p_vaddr);
    if (dyn == NULL)
        return d;
    d.base = ctx.base;
    for (const ElfW(Dyn) *x = dyn; x->d_tag != DT_NULL; ++x) {
        switch (x->d_tag) {
        case DT_SYMTAB: d.symtab = FixPtr(x->d_un.d_ptr, ctx.base); break;
        case DT_STRTAB: d.strtab = FixPtr(x->d_un.d_ptr, ctx.base); break;
        case DT_STRSZ: d.strsz = x->d_un.d_val; break;
        case DT_JMPREL: d.jmprel = FixPtr(x->d_un.d_ptr, ctx.base); break;
        case DT_PLTRELSZ: d.pltrelsz = x->d_un.d_val; break;
        case DT_RELA: d.rela = FixPtr(x->d_un.d_ptr, ctx.base); break;
        case DT_RELASZ: d.relasz = x->d_un.d_val; break;
        default: break;
        }
    }
    d.ok = d.symtab != 0 && d.strtab != 0 && d.strsz != 0;
    return d;
}

#if defined(__aarch64__)
#define SAPE_R_JUMP_SLOT 1026u
#define SAPE_R_GLOB_DAT 1025u
#else // host-side tests only (x86_64)
#define SAPE_R_JUMP_SLOT 7u
#define SAPE_R_GLOB_DAT 6u
#endif

// Walks the import relocations of the library. Returns the GOT slot address of import `want`
// (0 if absent). If `list` is given, writes every gl*/egl* import with its slot offset.
static uintptr_t FindImportSlot(const DynInfo &d, const char *want, FILE *list) {
    uintptr_t found = 0;
    const struct {
        uintptr_t tab;
        size_t size;
    } tabs[2] = {{d.jmprel, d.pltrelsz}, {d.rela, d.relasz}};
    for (int t = 0; t < 2; ++t) {
        if (tabs[t].tab == 0 || tabs[t].size == 0 || tabs[t].size > (64u << 20))
            continue;
        size_t n = tabs[t].size / sizeof(ElfW(Rela));
        const ElfW(Rela) *r = (const ElfW(Rela) *)tabs[t].tab;
        for (size_t i = 0; i < n; ++i) {
            uint32_t type = (uint32_t)(r[i].r_info & 0xffffffffu);
            uint32_t symIdx = (uint32_t)(r[i].r_info >> 32);
            if ((type != SAPE_R_JUMP_SLOT && type != SAPE_R_GLOB_DAT) || symIdx == 0)
                continue;
            const ElfW(Sym) *sy = (const ElfW(Sym) *)d.symtab + symIdx;
            if (sy->st_name == 0 || sy->st_name >= d.strsz)
                continue;
            const char *name = (const char *)(d.strtab + sy->st_name);
            if (list != NULL && (strncmp(name, "gl", 2) == 0 || strncmp(name, "egl", 3) == 0))
                fprintf(list, "%llx %s\n", (unsigned long long)r[i].r_offset, name);
            if (found == 0 && strcmp(name, want) == 0)
                found = d.base + r[i].r_offset;
        }
    }
    return found;
}

static uint64_t Fnv1a(const char *s, size_t n, uint64_t h) {
    for (size_t i = 0; i < n; ++i) {
        h ^= (unsigned char)s[i];
        h *= 1099511628211ull;
    }
    return h;
}

static void AppendFile(const char *name, const char *a, size_t an, const char *b, size_t bn) {
    if (g_dirCount == 0)
        return;
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", g_dirs[0], name);
    FILE *f = fopen(path, "a");
    if (f == NULL)
        return;
    if (a != NULL)
        fwrite(a, 1, an, f);
    if (b != NULL)
        fwrite(b, 1, bn, f);
    fclose(f);
}

// Logs each distinct (original) shader once. Runs while the game compiles shaders, never per frame.
static bool g_logActive = false;

static void LogShaderText(unsigned id, int count, const std::string &text) {
    uint64_t h = Fnv1a(text.data(), text.size(), 1469598103934665603ull);
    for (int i = 0; i < g_seenShaderCount; ++i)
        if (g_seenShaders[i] == h)
            return;
    if (g_seenShaderCount >= 512)
        return;
    g_seenShaders[g_seenShaderCount++] = h;

    bool pedLike = text.find("Bone") != std::string::npos;
    bool vertex = text.find("gl_Position") != std::string::npos;
    if (pedLike)
        ++g_pedLikeShaders;

    char head[200];
    int hn = snprintf(head, sizeof(head), "==== shader id=%u pieces=%d bytes=%zu hash=%016llx %s%s ====\n", id, count,
                      text.size(), (unsigned long long)h, vertex ? "vertex-like" : "fragment-like",
                      pedLike ? " PED-LIKE(Bone)" : "");
    if (hn <= 0)
        return;
    AppendFile(SAPE_SHADER_INDEX_FILE, head, (size_t)hn, NULL, 0);
    if (g_allBytes + text.size() < 900000) {
        AppendFile(SAPE_SHADER_ALL_FILE, head, (size_t)hn, text.data(), text.size());
        AppendFile(SAPE_SHADER_ALL_FILE, "\n", 1, NULL, 0);
        g_allBytes += text.size();
    }
    if (pedLike && g_pedBytes + text.size() < 300000) {
        AppendFile(SAPE_SHADER_PED_FILE, head, (size_t)hn, text.data(), text.size());
        AppendFile(SAPE_SHADER_PED_FILE, "\n", 1, NULL, 0);
        g_pedBytes += text.size();
    }
}

// ---- PED shader patch (v0.6.0) -------------------------------------------------------------

static bool ReplaceOnce(std::string &s, const std::string &from, const std::string &to) {
    size_t pos = s.find(from);
    if (pos == std::string::npos || s.find(from, pos + 1) != std::string::npos)
        return false; // missing or ambiguous: do not patch
    s.replace(pos, from.size(), to);
    return true;
}

static std::string F(float v) {
    char b[32];
    snprintf(b, sizeof(b), "%.3f", (double)v);
    return b;
}

// Returns true and fills `out` only when every anchor line is present exactly once.
static bool PatchPedShaderText(const std::string &in, const PedLightConfig &c, std::string &out) {
    if (in.find("BoneWeight") == std::string::npos || in.find("uniform highp vec4 Bones[") == std::string::npos)
        return false;
    static const char kAmbient[] =
        "Out_LightingColor = AmbientLightColor * MaterialAmbient.xyz + MaterialEmissive.xyz;";
    static const char kDiffuse[] =
        "Out_LightingColor += max(dot(DirLightDirection, WorldNormal), 0.0) * DirLightDiffuseColor;";
    static const char kSpec[] = "float specAmt = max(pow(dot(reflVector, DirLightDirection), 4.0), 0.0) * 0.125;";
    static const char kMain[] = "void main()";
    if (in.find(kAmbient) == std::string::npos || in.find("vec3 WorldNormal =") == std::string::npos ||
        in.find("uniform vec3 CameraPosition;") == std::string::npos)
        return false;

    out = in;
    std::string ramp = "float sapeRamp(float d){ float t = smoothstep(0.28, 0.46, d) * 0.62 + smoothstep(0.72, 0.90, d) * 0.38;"
                       " return mix(d, t, " + F(c.toon) + "); }\n";
    if (!ReplaceOnce(out, kMain, ramp + kMain))
        return false;
    std::string diffuse =
        "Out_LightingColor += sapeRamp(max(dot(DirLightDirection, WorldNormal), 0.0)) * DirLightDiffuseColor;"
        "{ vec3 sapeN = normalize(WorldNormal); vec3 sapeV = normalize(CameraPosition - WorldPos.xyz);"
        " float sapeRim = pow(1.0 - clamp(dot(sapeV, sapeN), 0.0, 1.0), " + F(c.rimPower) + ");"
        " Out_LightingColor += sapeRim * " + F(c.rimStrength) + " * vec3(" + F(c.rimR) + ", " + F(c.rimG) + ", " +
        F(c.rimB) + ") * (AmbientLightColor + DirLightDiffuseColor); }";
    if (!ReplaceOnce(out, kDiffuse, diffuse))
        return false;
    std::string spec = "float specAmt = max(pow(max(dot(reflVector, DirLightDirection), 0.0), " + F(c.specPower) +
                       "), 0.0) * " + F(c.specAmount) + ";";
    if (!ReplaceOnce(out, kSpec, spec))
        return false;
    return true;
}

typedef void (*ShaderSourceFn)(unsigned, int, const char *const *, const int *);
typedef void (*CompileShaderFn)(unsigned);
typedef void (*GetShaderivFn)(unsigned, unsigned, int *);
typedef void (*GetShaderInfoLogFn)(unsigned, int, int *, char *);
static ShaderSourceFn g_origShaderSource = NULL;
static CompileShaderFn g_origCompileShader = NULL;
static GetShaderivFn g_glGetShaderiv = NULL;
static GetShaderInfoLogFn g_glGetShaderInfoLog = NULL;
static std::map<unsigned, std::string> g_originalOfPatched; // shader id -> original source (patched shaders only)
static int g_patchedShaders = 0, g_patchFailed = 0;
static const char *g_patchState = "not attempted";

// ---- Program pairing log (v0.7.0, read-only) ------------------------------------------------

#define SAPE_PROGRAMS_FILE "sa_ped_endfield_programs.txt"
#define SAPE_PED_FRAG_FILE "sa_ped_endfield_ped_fragments.txt"

struct ShaderInfo {
    uint64_t hash;
    bool vertex;
    bool ped;
    std::string fragText; // kept for fragment shaders only
};
typedef void (*AttachShaderFn)(unsigned, unsigned);
typedef void (*LinkProgramFn)(unsigned);
static AttachShaderFn g_origAttachShader = NULL;
static LinkProgramFn g_origLinkProgram = NULL;
static bool g_progLogActive = false;
static std::map<unsigned, ShaderInfo> g_shaderInfo;
static std::map<unsigned, std::vector<unsigned>> g_programShaders;
static uint64_t g_seenPedFrags[64];
static int g_seenPedFragCount = 0;
static int g_programsLogged = 0, g_pedPrograms = 0;

static void RecordShaderInfo(unsigned shader, const std::string &text) {
    ShaderInfo si;
    si.hash = Fnv1a(text.data(), text.size(), 1469598103934665603ull);
    si.vertex = text.find("gl_Position") != std::string::npos;
    si.ped = text.find("Bone") != std::string::npos;
    if (!si.vertex)
        si.fragText = text;
    g_shaderInfo[shader] = si;
}

static void LogProgram(unsigned program) {
    auto it = g_programShaders.find(program);
    if (it == g_programShaders.end())
        return;
    const ShaderInfo *vs = NULL, *fs = NULL;
    for (size_t i = 0; i < it->second.size(); ++i) {
        auto si = g_shaderInfo.find(it->second[i]);
        if (si == g_shaderInfo.end())
            continue;
        if (si->second.vertex)
            vs = &si->second;
        else
            fs = &si->second;
    }
    if (vs != NULL && fs != NULL && g_programsLogged < 600) {
        char line[160];
        int n = snprintf(line, sizeof(line), "program=%u vs=%016llx fs=%016llx ped=%d\n", program,
                         (unsigned long long)vs->hash, (unsigned long long)fs->hash, vs->ped ? 1 : 0);
        if (n > 0)
            AppendFile(SAPE_PROGRAMS_FILE, line, (size_t)n, NULL, 0);
        ++g_programsLogged;
        if (vs->ped) {
            ++g_pedPrograms;
            bool seen = false;
            for (int i = 0; i < g_seenPedFragCount; ++i)
                if (g_seenPedFrags[i] == fs->hash)
                    seen = true;
            if (!seen && g_seenPedFragCount < 64) {
                g_seenPedFrags[g_seenPedFragCount++] = fs->hash;
                char head[120];
                int hn = snprintf(head, sizeof(head), "==== PED fragment shader hash=%016llx (paired with vs=%016llx) ====\n",
                                  (unsigned long long)fs->hash, (unsigned long long)vs->hash);
                if (hn > 0)
                    AppendFile(SAPE_PED_FRAG_FILE, head, (size_t)hn, fs->fragText.data(), fs->fragText.size());
                AppendFile(SAPE_PED_FRAG_FILE, "\n", 1, NULL, 0);
            }
        }
    }
    g_programShaders.erase(it);
}

static void Hook_AttachShader(unsigned program, unsigned shader) {
    g_origAttachShader(program, shader);
    if (g_programShaders[program].size() < 8)
        g_programShaders[program].push_back(shader);
}

static void Hook_LinkProgram(unsigned program) {
    g_origLinkProgram(program);
    LogProgram(program);
}

// Hook: log (optional), patch (optional), then call the original glShaderSource.
static void Hook_ShaderSource(unsigned shader, int count, const char *const *str, const int *len) {
    g_originalOfPatched.erase(shader);
    g_shaderInfo.erase(shader);
    if ((g_logActive || g_cfg.pedShader || g_progLogActive) && str != NULL && count > 0 && count <= 64) {
        std::string text;
        bool tooBig = false;
        for (int i = 0; i < count; ++i) {
            if (str[i] == NULL)
                continue;
            size_t l = (len != NULL && len[i] >= 0) ? (size_t)len[i] : strlen(str[i]);
            if (text.size() + l > 120000) {
                tooBig = true;
                break;
            }
            text.append(str[i], l);
        }
        if (!tooBig) {
            if (g_progLogActive)
                RecordShaderInfo(shader, text);
            if (g_logActive)
                LogShaderText(shader, count, text);
            std::string patched;
            if (g_cfg.pedShader && g_patchFailed < 3 && g_origCompileShader != NULL &&
                PatchPedShaderText(text, g_cfg, patched)) {
                g_originalOfPatched[shader] = text;
                const char *p = patched.c_str();
                int pl = (int)patched.size();
                g_origShaderSource(shader, 1, &p, &pl);
                ++g_patchedShaders;
                return;
            }
        }
    }
    g_origShaderSource(shader, count, str, len);
}

// Safety net: if a patched shader does not compile, restore the original source and recompile.
static void Hook_CompileShader(unsigned shader) {
    g_origCompileShader(shader);
    auto it = g_originalOfPatched.find(shader);
    if (it == g_originalOfPatched.end())
        return;
    int ok = 1;
    if (g_glGetShaderiv != NULL)
        g_glGetShaderiv(shader, 0x8B81 /* GL_COMPILE_STATUS */, &ok);
    if (!ok) {
        char logBuf[600] = {0};
        int n = 0;
        if (g_glGetShaderInfoLog != NULL)
            g_glGetShaderInfoLog(shader, (int)sizeof(logBuf) - 1, &n, logBuf);
        char head[96];
        int hn = snprintf(head, sizeof(head), "patched shader id=%u FAILED to compile; original restored. GL log:\n", shader);
        AppendFile("sa_ped_endfield_shader_patch_log.txt", head, (size_t)hn, logBuf, strlen(logBuf));
        AppendFile("sa_ped_endfield_shader_patch_log.txt", "\n", 1, NULL, 0);
        const char *p = it->second.c_str();
        int pl = (int)it->second.size();
        g_origShaderSource(shader, 1, &p, &pl);
        g_origCompileShader(shader);
        ++g_patchFailed;
        --g_patchedShaders;
    }
    g_originalOfPatched.erase(shader);
}

static void InstallShaderHooks() {
    bool wantLog = g_cfg.logShaders;
    if (!wantLog && !g_cfg.pedShader && !g_cfg.logPrograms) {
        g_shaderState = "off (log_shaders=0, log_programs=0 and ped_shader=0)";
        g_patchState = "off";
        return;
    }
    if (g_dirCount == 0) {
        g_shaderState = "NOT installed (no writable folder)";
        return;
    }
    if (wantLog) {
        char idx[512];
        snprintf(idx, sizeof(idx), "%s/%s", g_dirs[0], SAPE_SHADER_INDEX_FILE);
        if (access(idx, F_OK) == 0) {
            wantLog = false; // already logged on an earlier run
            g_shaderState = "log off (already logged; delete sa_ped_endfield_shaders_index.txt to redo)";
        }
    } else {
        g_shaderState = "log off (log_shaders=0)";
    }
    g_logActive = wantLog;

    bool wantProg = g_cfg.logPrograms;
    if (wantProg) {
        char pp[512];
        snprintf(pp, sizeof(pp), "%s/%s", g_dirs[0], SAPE_PROGRAMS_FILE);
        if (access(pp, F_OK) == 0) {
            wantProg = false; // already logged on an earlier run
            g_programState = "off (already logged; delete sa_ped_endfield_programs.txt to redo)";
        }
    } else {
        g_programState = "off (log_programs=0)";
    }

    DynInfo d = GetDynInfo("libGTASA.so");
    if (!d.ok) {
        g_shaderState = "NOT installed (cannot read libGTASA.so dynamic info)";
        g_logActive = false;
        return;
    }
    FILE *imp = NULL;
    if (g_logActive) {
        char impPath[512];
        snprintf(impPath, sizeof(impPath), "%s/%s", g_dirs[0], SAPE_GL_IMPORTS_FILE);
        imp = fopen(impPath, "w");
        if (imp != NULL)
            fprintf(imp, "# gl*/egl* imports of libGTASA.so: <GOT slot offset> <name>\n");
    }
    uintptr_t slotSrc = FindImportSlot(d, "glShaderSource", imp);
    if (imp != NULL)
        fclose(imp);
    uintptr_t slotCompile = FindImportSlot(d, "glCompileShader", NULL);
    uintptr_t slotGetiv = FindImportSlot(d, "glGetShaderiv", NULL);
    uintptr_t slotInfoLog = FindImportSlot(d, "glGetShaderInfoLog", NULL);
    if (slotSrc == 0) {
        g_shaderState = "NOT installed (glShaderSource import not found)";
        g_patchState = "NOT installed";
        g_logActive = false;
        return;
    }
    if (wantProg) {
        uintptr_t slotAttach = FindImportSlot(d, "glAttachShader", NULL);
        uintptr_t slotLink = FindImportSlot(d, "glLinkProgram", NULL);
        if (slotAttach != 0 && slotLink != 0 &&
            aml->HookPLT((void *)slotAttach, (void *)&Hook_AttachShader, (void **)&g_origAttachShader) &&
            g_origAttachShader != NULL &&
            aml->HookPLT((void *)slotLink, (void *)&Hook_LinkProgram, (void **)&g_origLinkProgram) &&
            g_origLinkProgram != NULL) {
            g_progLogActive = true;
            g_programState = "logging (original always called)";
        } else {
            g_programState = "NOT installed (glAttachShader/glLinkProgram hook failed)";
            if (g_origAttachShader != NULL && g_origLinkProgram == NULL)
                g_programState = "PARTIAL: attach hooked, link not (pass-through, no log)";
        }
    }
    if (slotGetiv != 0)
        g_glGetShaderiv = *(GetShaderivFn *)slotGetiv;
    if (slotInfoLog != 0)
        g_glGetShaderInfoLog = *(GetShaderInfoLogFn *)slotInfoLog;

    // The compile hook (safety net) goes first; patching only happens if it is in place.
    bool compileHooked = false;
    if (g_cfg.pedShader && slotCompile != 0 && g_glGetShaderiv != NULL)
        compileHooked = aml->HookPLT((void *)slotCompile, (void *)&Hook_CompileShader, (void **)&g_origCompileShader) &&
                        g_origCompileShader != NULL;
    if (g_cfg.pedShader && !compileHooked) {
        g_cfg.pedShader = false;
        g_patchState = "NOT active (safety-net hook on glCompileShader unavailable)";
    }
    if (aml->HookPLT((void *)slotSrc, (void *)&Hook_ShaderSource, (void **)&g_origShaderSource) &&
        g_origShaderSource != NULL) {
        if (g_logActive)
            g_shaderState = "log installed (original always called)";
        g_patchState = g_cfg.pedShader ? "active (patches PED vertex shaders; failures restore the original)" : g_patchState;
        logger->Info("glShaderSource hook installed (log=%d patch=%d)", g_logActive ? 1 : 0, g_cfg.pedShader ? 1 : 0);
    } else {
        g_origShaderSource = NULL;
        g_cfg.pedShader = false;
        g_logActive = false;
        g_shaderState = "NOT installed (aml->HookPLT failed)";
        g_patchState = "NOT installed";
    }
}

// ---- CPed::Render instrumentation (log only) --------------------------------------------------

static void (*g_origPedRender)(void *) = NULL;
static std::atomic<uint64_t> g_renderCalls{0};
static uint64_t g_firstCallNs = 0;
static const char *g_hookState = "not attempted";
static const char *g_dumpState = "not attempted";

static void WriteStatus(uint64_t calls, void *lastPed) {
    double secs = (double)(NowNs() - g_firstCallNs) / 1e9;
    char body[2400];
    snprintf(body, sizeof(body),
             "SA-PED-ENDFIELD v" SAPE_VERSION " status\n"
             "Hook CPed::Render: %s\n"
             "CPed::Render calls so far: %llu\n"
             "Seconds since first call: %.1f\n"
             "Average calls per second: %.1f\n"
             "Last CPed pointer: %p\n"
             "Symbol dump: %s\n"
             "Ped lighting hooks: %s\n"
             "Shader log: %s (unique shaders %d, PED-like %d)\n"
             "PED shader patch: %s; patched %d, failed %d (failed ones fell back to original)\n"
             "Program log: %s (programs %d, PED programs %d, distinct PED fragment shaders %d)\n"
             "Config: enabled=%d ambient_scale=%.2f tint=%.2f/%.2f/%.2f (%s)\n"
             "Ped ambient changed: %llu times; last %.3f,%.3f,%.3f -> %.3f,%.3f,%.3f\n"
             "Visual change: PED-only ambient light (see config); nothing else\n",
             g_hookState, (unsigned long long)calls, secs, secs > 0.0 ? (double)calls / secs : 0.0, lastPed, g_dumpState,
             g_lightState, g_shaderState, g_seenShaderCount, g_pedLikeShaders, g_patchState, g_patchedShaders, g_patchFailed, g_programState, g_programsLogged, g_pedPrograms, g_seenPedFragCount, g_cfg.enabled ? 1 : 0, g_cfg.ambientScale, g_cfg.tintR, g_cfg.tintG, g_cfg.tintB, g_cfgSource,
             (unsigned long long)g_lightMods.load(std::memory_order_relaxed), g_lastOrig.red, g_lastOrig.green,
             g_lastOrig.blue, g_lastNew.red, g_lastNew.green, g_lastNew.blue);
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
    // ---- PED-only ambient light hooks (v0.4.0) ----
    LoadConfig();
    if (!g_cfg.enabled) {
        g_lightState = "NOT installed (enabled=0 in config)";
    } else {
        g_lightState = "installing (if this stays, the game crashed during install)";
        WriteStatus(0, NULL);
        uintptr_t symSetup = aml->GetSym(lib, "_ZN4CPed13SetupLightingEv");
        uintptr_t symRemove = aml->GetSym(lib, "_ZN4CPed14RemoveLightingEb");
        uintptr_t symAmbRGBA = aml->GetSym(lib, "_Z17SetAmbientColoursP10RwRGBAReal");
        uintptr_t symAmbFrame = aml->GetSym(lib, "_Z17SetAmbientColoursv");
        uintptr_t symVar = aml->GetSym(lib, "AmbientLightColourForFrame_PedsCarsAndObjects");
        if (symSetup == 0 || symRemove == 0 || symAmbRGBA == 0 || symAmbFrame == 0 || symVar == 0) {
            g_lightState = "NOT installed (a required symbol was not found)";
            logger->Error("%s", g_lightState);
        } else {
            g_setAmbientRGBA = (void (*)(RwRGBAReal *))symAmbRGBA;
            g_setAmbientFrame = (void (*)())symAmbFrame;
            g_pedAmbientVar = (const RwRGBAReal *)symVar;
            bool ok1 = aml->Hook((void *)symSetup, (void *)&Hook_PedSetupLighting, (void **)&g_origSetupLighting) &&
                       g_origSetupLighting != NULL;
            bool ok2 = ok1 && aml->Hook((void *)symRemove, (void *)&Hook_PedRemoveLighting,
                                        (void **)&g_origRemoveLighting) &&
                       g_origRemoveLighting != NULL;
            if (ok1 && ok2) {
                g_lightState = "installed";
                logger->Info("ped lighting hooks installed (scale=%.2f)", g_cfg.ambientScale);
            } else if (ok1) {
                // Setup hooked but Remove not: never leave a modified ambient behind. Pass-through only.
                g_cfg.enabled = false;
                g_lightState = "PARTIAL: RemoveLighting hook failed; change disabled (pass-through)";
                logger->Error("%s", g_lightState);
            } else {
                g_lightState = "NOT installed (aml->Hook failed)";
                logger->Error("%s", g_lightState);
            }
        }
    }
    WriteStatus(0, NULL);

    // ---- shader source log (v0.5.0) + PED shader patch (v0.6.0) ----
    g_shaderState = "installing (if this stays, the game crashed during install)";
    WriteStatus(0, NULL);
    InstallShaderHooks();
    WriteStatus(0, NULL);

    // Breadcrumb first: if the dump ever crashed the game, the status file would still say "running".
    g_dumpState = "running (if this stays, the game crashed during the dump)";
    WriteStatus(0, NULL);
    g_dumpState = DumpSymbols();
    logger->Info("symbol dump: %s", g_dumpState);
    WriteStatus(0, NULL);
}
