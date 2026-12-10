// Test mod: proves a native mod can reach Android's Java UI layer.
// Shows a Toast from inside the game process. Not a real overlay menu yet.
// Uses JNI_GetCreatedJavaVMs from libart (no loader change or APK re-patch needed).
#include "../include/mod_api.h"
#include <jni.h>
#include <dlfcn.h>

typedef jint (*GetVMs_fn)(JavaVM**, jsize, jsize*);

static bool check_exc(JNIEnv* env, const ModAPI* api, const char* where) {
    if (env->ExceptionCheck()) {
        api->log("[TestMenu] exception in %s", where);
        env->ExceptionDescribe();
        env->ExceptionClear();
        return true;
    }
    return false;
}

extern "C" MOD_EXPORT void mod_init(const ModAPI* api) {
    api->log("[TestMenu] init");

    GetVMs_fn getVMs = (GetVMs_fn)dlsym(RTLD_DEFAULT, "JNI_GetCreatedJavaVMs");
    if (!getVMs) { api->log("[TestMenu] JNI_GetCreatedJavaVMs not found"); return; }

    JavaVM* vm = nullptr; jsize n = 0;
    if (getVMs(&vm, 1, &n) != JNI_OK || !vm) { api->log("[TestMenu] no JavaVM"); return; }

    JNIEnv* env = nullptr;
    if (vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK) {
        vm->AttachCurrentThread(&env, nullptr);
    }
    if (!env) { api->log("[TestMenu] no JNIEnv"); return; }

    // 1. get the Application context (hidden API, may be blocked on some Android versions)
    jclass at = env->FindClass("android/app/ActivityThread");
    if (!at || check_exc(env, api, "FindClass ActivityThread")) return;
    jmethodID curApp = env->GetStaticMethodID(at, "currentApplication", "()Landroid/app/Application;");
    if (!curApp || check_exc(env, api, "GetStaticMethodID currentApplication")) return;
    jobject app = env->CallStaticObjectMethod(at, curApp);
    if (!app || check_exc(env, api, "currentApplication()")) {
        api->log("[TestMenu] no Application context");
        return;
    }

    // 2. Toast.makeText(ctx, "msg", LENGTH_LONG).show()
    jclass toast = env->FindClass("android/widget/Toast");
    if (!toast || check_exc(env, api, "FindClass Toast")) return;
    jmethodID make = env->GetStaticMethodID(toast, "makeText",
        "(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;");
    jmethodID show = env->GetMethodID(toast, "show", "()V");
    if (!make || !show || check_exc(env, api, "Toast methods")) return;

    jstring msg = env->NewStringUTF("TestMenu: native mod is running");
    jobject t = env->CallStaticObjectMethod(toast, make, app, msg, 1);
    if (!t || check_exc(env, api, "makeText")) return;
    env->CallVoidMethod(t, show);
    check_exc(env, api, "show");

    api->log("[TestMenu] toast shown");
}
