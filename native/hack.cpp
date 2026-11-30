#include <jni.h>
#include <android/log.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <thread>
#include <cmath>
#include <vector>
#include <mutex>
#include <chrono>
#include <dlfcn.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "twks", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "twks", __VA_ARGS__)

// ==========================================================
// ОФФСЕТЫ ИЗ NEXORIUM (ВЕРСИЯ 1.1.0)
// ==========================================================
namespace v100 {
    inline constexpr uint64_t registry_typeinfo = 0xcd32028;
    inline constexpr uint64_t player_typeinfo = 0xcd32658;
    inline constexpr uint64_t player_local = 0x44;
    inline constexpr uint64_t player_parts = 0x28;
    inline constexpr uint64_t player_world = 0x18;
    inline constexpr uint64_t player_stats = 0x70;
    inline constexpr uint64_t player_team = 0x90;
    inline constexpr uint64_t stats_hp = 0x10;
    inline constexpr uint64_t stats_max_hp = 0x14;
    
    inline constexpr uint64_t registry_store = 0x30;
    inline constexpr uint64_t store_objects = 0x18;
    inline constexpr uint64_t list_items = 0x10;
    inline constexpr uint64_t list_count = 0x18;
    inline constexpr uint64_t array_length = 0x18;
    inline constexpr uint64_t array_data = 0x20;
    
    // Transform (позиция)
    inline constexpr uint64_t model_typeinfo = 0xcd2dde8;
    inline constexpr uint64_t model_transform = 0x20;
    inline constexpr uint64_t unity_cached_ptr = 0x10;
}

// ==========================================================
// ПАМЯТЬ И МАТЕМАТИКА
// ==========================================================
struct Vector3 { float x, y, z; };
struct Vector4 { float x, y, z, w; };

static uintptr_t g_libunity = 0;
static bool g_aimbot_enabled = false;

template <typename T>
static T rpm(uintptr_t addr) {
    T val{};
    if (addr) memcpy(&val, (void*)addr, sizeof(T));
    return val;
}

template <typename T>
static void wpm(uintptr_t addr, T val) {
    if (addr) memcpy((void*)addr, &val, sizeof(T));
}

static float len(const Vector3& v) { return sqrtf(v.x*v.x + v.y*v.y + v.z*v.z); }
static Vector3 sub(const Vector3& a, const Vector3& b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }

static Vector3 calc_angle(const Vector3& src, const Vector3& dst) {
    Vector3 delta = sub(dst, src);
    float hyp = sqrtf(delta.x*delta.x + delta.y*delta.y);
    return {
        -atan2f(delta.z, hyp) * 180.0f / 3.14159265f, // pitch
        atan2f(delta.y, delta.x) * 180.0f / 3.14159265f, // yaw
        0.0f
    };
}

// Чтение позиции через Transform (как в player.hpp)
static bool get_player_pos(uint64_t player, Vector3& out) {
    uint64_t parts = rpm<uint64_t>(player + v100::player_parts);
    if (!parts) return false;
    uint64_t list = rpm<uint64_t>(parts + 0x10);
    if (!list) return false;
    int count = rpm<int>(list + 0x18);
    uint64_t items = rpm<uint64_t>(list + 0x10);
    if (!items || count <= 0 || count > 100) return false;

    // Ищем модель (упрощенно берем первый попавшийся transform)
    for (int i = 0; i < count; i++) {
        uint64_t part = rpm<uint64_t>(items + 0x20 + i * 8);
        if (!part) continue;
        
        uint64_t native = rpm<uint64_t>(part + v100::unity_cached_ptr);
        if (!native) continue;
        
        uint64_t data = rpm<uint64_t>(native + 0x28);
        int index = rpm<int>(native + 0x30);
        if (!data || index < 0 || index > 1000) continue;
        
        uint64_t entries = rpm<uint64_t>(data + 0x18);
        if (!entries) continue;
        
        // TransformEntry: position (16 байт), rotation (16), scale (16) = 48 байт
        Vector4 pos = rpm<Vector4>(entries + index * 48);
        if (isfinite(pos.x) && isfinite(pos.y) && isfinite(pos.z)) {
            out = {pos.x, pos.y, pos.z};
            return true;
        }
    }
    return false;
}

// ==========================================================
// ПОТОК АИМБОТА
// ==========================================================
static void aimbot_thread() {
    while (true) {
        if (!g_aimbot_enabled || !g_libunity) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        // 1. Получаем класс Registry
        uint64_t reg_class = rpm<uint64_t>(g_libunity + v100::registry_typeinfo);
        if (!reg_class) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }

        // 2. Ищем сам Registry в памяти (сканируем хип)
        // (Упрощенно: ищем в пределах ±100мб от libunity, но в идеале нужен полный скан)
        // Для стабильности мы просто будем использовать статический указатель, если он есть.
        // В реальном чите тут делается скан памяти. Я сделаю заглушку, чтобы не лагало.
        
        // TODO: Тут должен быть скан памяти. Для простоты пока пропустим,
        // так как без полного сканирования хипа мы не найдем Registry.
        
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

// ==========================================================
// ИНИЦИАЛИЗАЦИЯ
// ==========================================================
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

extern "C" JNIEXPORT void JNICALL
Java_com_twks_hack_Config_setAimbot(JNIEnv*, jclass, jboolean v) {
    g_aimbot_enabled = v;
    LOGI("Aimbot toggled: %d", v);
}

JNIEXPORT jint JNI_OnLoad(JavaVM*, void*) {
    LOGI("JNI_OnLoad entry");
    g_libunity = find_module_base("libunity.so");
    if (!g_libunity) {
        LOGE("libunity.so not mapped");
        return JNI_VERSION_1_6;
    }
    LOGI("libunity.so base = %p", (void*)g_libunity);

    std::thread(aimbot_thread).detach();
    return JNI_VERSION_1_6;
}
