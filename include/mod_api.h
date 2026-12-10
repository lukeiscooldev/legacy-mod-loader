#pragma once
// Shared between the loader and every mod. Keep this stable, bump MODAPI_VERSION on changes.
#ifdef __cplusplus
extern "C" {
#endif

#define MODAPI_VERSION 1
#define MOD_EXPORT __attribute__((visibility("default")))

typedef struct ModAPI {
    int version;
    const char* package_name;   // e.g. com.mojang.minecraftpe
    const char* mods_dir;       // where users drop .so mods
    // printf-style, goes to logcat (tag "ModLoader") AND <files>/modloader.log
    void (*log)(const char* fmt, ...);
    // base address of an already-loaded lib, or NULL
    void* (*get_lib_base)(const char* lib_name);
    // dlsym on an already-loaded lib, or NULL (only works for exported symbols)
    void* (*resolve_symbol)(const char* lib_name, const char* symbol);
    // inline hook. returns 0 on success. NOT WIRED YET, returns -1 until a backend (Dobby/ShadowHook) is added
    int (*hook)(void* target, void* replacement, void** original);
} ModAPI;

// every mod exports this:  extern "C" MOD_EXPORT void mod_init(const ModAPI* api)
typedef void (*ModInitFn)(const ModAPI* api);

#ifdef __cplusplus
}
#endif
