// First native mod: proves the loader works and that we can see inside libminecraftpe.so.
#include "../include/mod_api.h"

extern "C" MOD_EXPORT void mod_init(const ModAPI* api) {
    api->log("[HelloMod] hi from inside %s", api->package_name);

    void* base = api->get_lib_base("libminecraftpe.so");
    api->log("[HelloMod] libminecraftpe.so base = %p", base);

    void* sym = api->resolve_symbol("libminecraftpe.so", "JNI_OnLoad");
    api->log("[HelloMod] JNI_OnLoad = %p (null just means not exported)", sym);
}
