#include <jni.h>
#include <android/log.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <mutex>

#include "And64InlineHook.hpp"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "twks", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "twks", __VA_ARGS__)

// Твои оффсеты. Потом заменишь 0x0 на нужные RVA из дампа
namespace rva {
    constexpr uintptr_t Weapon_get_Spread   = 0x0; 
    constexpr uintptr_t Weapon_apply_Recoil = 0x0; 
}

static uintptr_t find_module_base(const char* name) {
    FILE* f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[1024];
    uintptr_t base = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, name)) {
            base = (uintptr_t)strtoull(line, nullptr, 16);
            break;
        }
    }
    fclose(f);
    return base;
}

static uintptr_t g_base = 0;

struct FeatureFlags {
    bool noSpread = true;
    bool noRecoil = true;
};
static FeatureFlags g_flags;
static std::mutex  g_mtx;

using spread_fn = float(*)(void*);
static spread_fn orig_spread = nullptr;
static float hook_spread(void* self) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (g_flags.noSpread) return 0.0f;
    return orig_spread ? orig_spread(self) : 0.0f;
}

using recoil_fn = void(*)(void*, void*);
static recoil_fn orig_recoil = nullptr;
static void hook_recoil(void* self, void* args) {
    std::lock_guard<std::mutex> lk(g_mtx);
    if (g_flags.noRecoil) return;
    if (orig_recoil) orig_recoil(self, args);
}

extern "C" JNIEXPORT void JNICALL
Java_com_twks_hack_Config_setNoSpread(JNIEnv*, jclass, jboolean v) {
    std::lock_guard<std::mutex> lk(g_mtx);
    g_flags.noSpread = v;
}

extern "C" JNIEXPORT void JNICALL
Java_com_twks_hack_Config_setNoRecoil(JNIEnv*, jclass, jboolean v) {
    std::lock_guard<std::mutex> lk(g_mtx);
    g_flags.noRecoil = v;
}

static void install_hooks() {
    if (!g_base) { LOGE("base not resolved"); return; }

    #define HOOK(rva, detour, orig) do {                                       \
        if (rva != 0) {                                                        \
            A64HookFunction((void*)(g_base + rva), (void*)(detour), (void**)(&orig)); \
            LOGI(#rva " @ %p -> hooked", (void*)(g_base + rva));               \
        } else {                                                               \
            LOGI(#rva " skipped: RVA not set");                                \
        }                                                                      \
    } while (0)

    HOOK(rva::Weapon_get_Spread,   hook_spread, orig_spread);
    HOOK(rva::Weapon_apply_Recoil, hook_recoil, orig_recoil);

    #undef HOOK
}

JNIEXPORT jint JNI_OnLoad(JavaVM*, void*) {
    LOGI("JNI_OnLoad entry");
    g_base = find_module_base("libil2cpp.so");
    if (!g_base) { LOGE("libil2cpp.so not mapped"); return JNI_VERSION_1_6; }
    LOGI("libil2cpp.so base = %p", (void*)g_base);
    install_hooks();
    return JNI_VERSION_1_6;
}
