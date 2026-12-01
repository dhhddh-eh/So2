#include <jni.h>
#include <dlfcn.h>
#include <android/log.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "twks", __VA_ARGS__)

JNIEXPORT jint JNI_OnLoad(JavaVM* vm, void* reserved) {
    LOGI("libmain.so hijacked!");

    // Грузим наш чит (RTLD_GLOBAL, чтобы игра видела его функции)
    void* hack = dlopen("libhack.so", RTLD_LAZY | RTLD_GLOBAL);
    if (hack) {
        LOGI("libhack.so loaded");
        typedef jint (*JNI_OnLoad_t)(JavaVM*, void*);
        JNI_OnLoad_t hack_onload = (JNI_OnLoad_t)dlsym(hack, "JNI_OnLoad");
        if (hack_onload) hack_onload(vm, reserved);
    } else {
        LOGI("Failed to load libhack.so: %s", dlerror());
    }

    // Грузим оригинальный движок игры
    void* orig = dlopen("libmain_orig.so", RTLD_LAZY | RTLD_GLOBAL);
    if (orig) {
        typedef jint (*JNI_OnLoad_t)(JavaVM*, void*);
        JNI_OnLoad_t orig_onload = (JNI_OnLoad_t)dlsym(orig, "JNI_OnLoad");
        if (orig_onload) {
            LOGI("Calling original JNI_OnLoad");
            return orig_onload(vm, reserved);
        }
    } else {
        LOGI("Failed to load libmain_orig.so: %s", dlerror());
    }

    return JNI_VERSION_1_6;
}
