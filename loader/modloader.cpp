// libmodloader.so - loaded via System.loadLibrary("modloader") AFTER libminecraftpe.so
// The constructor below runs the moment the lib is loaded.
#include "../include/mod_api.h"
#include <dlfcn.h>
#include <link.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>

static std::string g_pkg, g_filesDir, g_modsDir, g_cacheDir, g_logPath;
typedef int (*android_log_fn)(int, const char*, const char*, ...);
static android_log_fn g_alog = nullptr;

// ---------- logging (logcat + file, since you're on-device without adb) ----------
static void api_log(const char* fmt, ...) {
    char buf[1024];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (g_alog) g_alog(4 /*ANDROID_LOG_INFO*/, "ModLoader", "%s", buf);
    if (!g_logPath.empty()) {
        if (FILE* f = fopen(g_logPath.c_str(), "a")) { fprintf(f, "%s\n", buf); fclose(f); }
    }
}

// ---------- API impl ----------
struct FindCtx { const char* name; void* base; };
static int phdr_cb(dl_phdr_info* info, size_t, void* data) {
    auto* c = (FindCtx*)data;
    if (info->dlpi_name && strstr(info->dlpi_name, c->name)) {
        c->base = (void*)info->dlpi_addr;
        return 1;
    }
    return 0;
}
static void* api_get_lib_base(const char* name) {
    FindCtx c{name, nullptr};
    dl_iterate_phdr(phdr_cb, &c);
    return c.base;
}
static void* api_resolve_symbol(const char* lib, const char* sym) {
    void* h = dlopen(lib, RTLD_NOW | RTLD_NOLOAD);
    if (!h) return nullptr;
    void* p = dlsym(h, sym);
    dlclose(h);
    return p;
}
static int api_hook(void*, void*, void**) {
    api_log("hook() called but no hook backend is wired yet");
    return -1;
}

// ---------- helpers ----------
static void mkdir_p(const std::string& path) {
    std::string cur;
    for (size_t i = 0; i < path.size(); i++) {
        cur += path[i];
        if (path[i] == '/' || i + 1 == path.size()) mkdir(cur.c_str(), 0777);
    }
}
static std::string read_pkg() {
    char buf[256] = {0};
    if (FILE* f = fopen("/proc/self/cmdline", "r")) { fread(buf, 1, sizeof buf - 1, f); fclose(f); }
    std::string s(buf);
    size_t colon = s.find(':');
    return colon == std::string::npos ? s : s.substr(0, colon);
}
static bool copy_file(const std::string& src, const std::string& dst) {
    FILE* in = fopen(src.c_str(), "rb");
    if (!in) return false;
    unlink(dst.c_str());
    FILE* out = fopen(dst.c_str(), "wb");
    if (!out) { fclose(in); return false; }
    char buf[65536]; size_t n;
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out);
    fclose(in); fclose(out);
    return true;
}
static bool ends_with(const std::string& s, const char* suf) {
    size_t n = strlen(suf);
    return s.size() >= n && s.compare(s.size() - n, n, suf) == 0;
}

// ---------- entry ----------
__attribute__((constructor)) static void modloader_main() {
    if (void* lh = dlopen("liblog.so", RTLD_NOW)) g_alog = (android_log_fn)dlsym(lh, "__android_log_print");

    g_pkg      = read_pkg();
    g_filesDir = "/storage/emulated/0/Android/data/" + g_pkg + "/files";
    g_modsDir  = g_filesDir + "/mods";
    g_cacheDir = "/data/data/" + g_pkg + "/code_cache/mods";
    mkdir_p(g_modsDir);
    mkdir_p(g_cacheDir);
    g_logPath  = g_filesDir + "/modloader.log";
    unlink(g_logPath.c_str()); // fresh log every launch

    api_log("=== ModLoader v%d starting, pkg=%s ===", MODAPI_VERSION, g_pkg.c_str());
    api_log("mods dir: %s", g_modsDir.c_str());

    static ModAPI api;
    api.version        = MODAPI_VERSION;
    api.package_name   = g_pkg.c_str();
    api.mods_dir       = g_modsDir.c_str();
    api.log            = api_log;
    api.get_lib_base   = api_get_lib_base;
    api.resolve_symbol = api_resolve_symbol;
    api.hook           = api_hook;

    std::vector<std::string> mods;
    if (DIR* d = opendir(g_modsDir.c_str())) {
        while (dirent* e = readdir(d)) if (ends_with(e->d_name, ".so")) mods.push_back(e->d_name);
        closedir(d);
    } else {
        api_log("cannot open mods dir");
    }
    std::sort(mods.begin(), mods.end());
    api_log("found %zu mod(s)", mods.size());

    for (auto& name : mods) {
        // external storage is noexec on many phones, so copy to app-private dir first
        std::string src = g_modsDir + "/" + name, dst = g_cacheDir + "/" + name;
        if (!copy_file(src, dst)) { api_log("[%s] copy failed", name.c_str()); continue; }
        chmod(dst.c_str(), 0500); // read-only, Android 14+ refuses writable code files

        void* h = dlopen(dst.c_str(), RTLD_NOW);
        if (!h) { api_log("[%s] dlopen failed: %s", name.c_str(), dlerror()); continue; }
        auto init = (ModInitFn)dlsym(h, "mod_init");
        if (!init) { api_log("[%s] no mod_init export", name.c_str()); continue; }
        api_log("[%s] calling mod_init", name.c_str());
        init(&api);
    }
    api_log("=== ModLoader done ===");
}
