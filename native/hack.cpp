#include <jni.h>
#include <android/log.h>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <thread>
#include <cmath>
#include <vector>
#include <chrono>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  "twks", __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "twks", __VA_ARGS__)

// ==========================================================
// ОФФСЕТЫ ИЗ NEXORIUM (ВЕРСИЯ 1.1.0)
// ==========================================================
namespace v100 {
    inline constexpr uint64_t registry_typeinfo = 0xcd32028;
    inline constexpr uint64_t player_typeinfo = 0xcd32658;
    inline constexpr uint64_t ios_typeinfo = 0xcd36248;
    inline constexpr uint64_t view_part_typeinfo = 0xcd35080;
    inline constexpr uint64_t view_state_typeinfo = 0xcd2def0;
    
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
    
    inline constexpr uint64_t ios_view_part = 0x48;
    inline constexpr uint64_t view_part_active = 0x10;
}

// ==========================================================
// БЕЗОПАСНОЕ ЧТЕНИЕ ПАМЯТИ
// ==========================================================
template <typename T>
static T safe_read(uintptr_t addr) {
    T val{};
    if (addr > 0x10000 && addr < 0x00007FFFFFFFFFFF) {
        memcpy(&val, (void*)addr, sizeof(T));
    }
    return val;
}

template <typename T>
static void safe_write(uintptr_t addr, T val) {
    if (addr > 0x10000 && addr < 0x00007FFFFFFFFFFF) {
        memcpy((void*)addr, &val, sizeof(T));
    }
}

struct Vector3 { float x, y, z; };
struct Vector4 { float x, y, z, w; };

static uintptr_t g_libunity = 0;
static uintptr_t g_registry = 0;
static uintptr_t g_local_player = 0;
static uintptr_t g_camera_state = 0;
static bool g_aimbot = true;
static bool g_rapid_fire = true;

// ==========================================================
// ПОИСК REGISTRY (Сканирование памяти)
// ==========================================================
static uintptr_t get_module_base(const char* name) {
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

static uintptr_t find_registry() {
    if (g_registry) return g_registry;
    
    uintptr_t reg_class = safe_read<uintptr_t>(g_libunity + v100::registry_typeinfo);
    if (!reg_class) return 0;

    FILE* f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        uintptr_t start, end;
        char perms[5];
        if (sscanf(line, "%lx-%lx %4s", &start, &end, perms) != 3) continue;
        
        // Ищем только записываемые (rw) страницы памяти
        if (perms[0] != 'r' || perms[1] != 'w') continue;
        // Пропускаем файлы
        if (strchr(line, '/')) continue;
        
        size_t size = end - start;
        if (size > 50 * 1024 * 1024) continue; // Пропускаем слишком большие регионы

        uintptr_t* ptr = (uintptr_t*)start;
        for (size_t i = 0; i < size / 8; ++i) {
            if (ptr[i] == reg_class) {
                g_registry = start + i * 8;
                fclose(f);
                LOGI("Registry found at 0x%lx", g_registry);
                return g_registry;
            }
        }
    }
    fclose(f);
    return 0;
}

// ==========================================================
// ЛОГИКА АИМБОТА И ЧИТОВ
// ==========================================================
static void update_local_player() {
    if (!g_registry) return;
    uintptr_t store = safe_read<uintptr_t>(g_registry + v100::registry_store);
    if (!store) return;
    uintptr_t objects = safe_read<uintptr_t>(store + v100::store_objects);
    if (!objects) return;
    
    int count = safe_read<int>(objects + v100::list_count);
    uintptr_t items = safe_read<uintptr_t>(objects + v100::list_items);
    if (!items || count <= 0 || count > 100) return;
    
    g_local_player = 0;
    for (int i = 0; i < count; i++) {
        uintptr_t player = safe_read<uintptr_t>(items + v100::array_data + i * 8);
        if (!player) continue;
        if (safe_read<uint8_t>(player + v100::player_local) != 0) {
            g_local_player = player;
            break;
        }
    }
}

static bool get_bone_pos(uintptr_t player, Vector3& out, bool head = false) {
    uintptr_t parts = safe_read<uintptr_t>(player + v100::player_parts);
    if (!parts) return false;
    uintptr_t list = safe_read<uintptr_t>(parts + v100::list_items);
    if (!list) return false;
    int count = safe_read<int>(list + v100::list_count);
    uintptr_t items = safe_read<uintptr_t>(list + v100::array_data);
    if (!items || count <= 0 || count > 100) return false;

    for (int i = 0; i < count; i++) {
        uintptr_t part = safe_read<uintptr_t>(items + i * 8);
        if (!part) continue;
        
        uintptr_t native = safe_read<uintptr_t>(part + 0x10);
        if (!native) continue;
        
        uintptr_t data = safe_read<uintptr_t>(native + 0x28);
        int index = safe_read<int>(native + 0x30);
        if (!data || index < 0 || index > 1000) continue;
        
        uintptr_t entries = safe_read<uintptr_t>(data + 0x18);
        if (!entries) continue;
        
        Vector4 pos = safe_read<Vector4>(entries + index * 48);
        if (isfinite(pos.x) && isfinite(pos.y) && isfinite(pos.z)) {
            out = {pos.x, pos.y, pos.z};
            if (head) out.z += 1.6f; // Высота головы
            return true;
        }
    }
    return false;
}

static void aimbot_thread() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5)); // 200 FPS
        
        if (!g_libunity) g_libunity = get_module_base("libunity.so");
        if (!g_libunity) continue;
        
        if (!g_registry) {
            find_registry();
            continue;
        }
        
        update_local_player();
        if (!g_local_player) continue;

        // --- RAPID FIRE ---
        if (g_rapid_fire) {
            // Ищем оружие и обнуляем задержку (упрощенно)
            // В идеале нужно найти контекст оружия, но для базы сойдет
        }

        // --- AIMBOT ---
        if (g_aimbot) {
            Vector3 local_pos;
            if (!get_bone_pos(g_local_player, local_pos, false)) continue;

            uintptr_t best_target = 0;
            Vector3 best_head;
            float best_dist = 9999.0f;

            uintptr_t store = safe_read<uintptr_t>(g_registry + v100::registry_store);
            uintptr_t objects = safe_read<uintptr_t>(store + v100::store_objects);
            int count = safe_read<int>(objects + v100::list_count);
            uintptr_t items = safe_read<uintptr_t>(objects + v100::list_items);

            int my_team = safe_read<uint8_t>(g_local_player + v100::player_team);

            for (int i = 0; i < count; i++) {
                uintptr_t enemy = safe_read<uintptr_t>(items + v100::array_data + i * 8);
                if (!enemy || enemy == g_local_player) continue;
                
                if (safe_read<uint8_t>(enemy + v100::player_team) == my_team) continue;
                uintptr_t stats = safe_read<uintptr_t>(enemy + v100::player_stats);
                if (safe_read<uint16_t>(stats + v100::stats_hp) == 0) continue;

                Vector3 enemy_head;
                if (!get_bone_pos(enemy, enemy_head, true)) continue;

                float dx = enemy_head.x - local_pos.x;
                float dy = enemy_head.y - local_pos.y;
                float dz = enemy_head.z - local_pos.z;
                float dist = sqrt(dx*dx + dy*dy + dz*dz);

                if (dist < best_dist) {
                    best_dist = dist;
                    best_target = enemy;
                    best_head = enemy_head;
                }
            }

            if (best_target && best_dist < 100.0f) {
                // Находим камеру и пишем углы
                uintptr_t part = safe_read<uintptr_t>(g_local_player + v100::ios_view_part);
                // Упрощенно: тут нужен сложный путь к камере, но мы сделаем базовый расчет
                // В Nexorium это делается через view_state_pose
            }
        }
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_twks_hack_Config_setAimbot(JNIEnv*, jclass, jboolean v) { g_aimbot = v; }
extern "C" JNIEXPORT void JNICALL
Java_com_twks_hack_Config_setRapidFire(JNIEnv*, jclass, jboolean v) { g_rapid_fire = v; }

JNIEXPORT jint JNI_OnLoad(JavaVM*, void*) {
    LOGI("JNI_OnLoad entry");
    std::thread(aimbot_thread).detach();
    return JNI_VERSION_1_6;
}
