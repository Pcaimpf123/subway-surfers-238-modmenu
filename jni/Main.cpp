#include <list>
#include <vector>
#include <cstring>
#include <pthread.h>
#include <thread>
#include <string>
#include <jni.h>
#include <unistd.h>
#include <fstream>
#include <iostream>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <dlfcn.h>
#include "Includes/Logger.h"
#include "Includes/obfuscate.h"
#include "Includes/Utils.hpp"
#include "Menu/Menu.hpp"
#include "Menu/Jni.hpp"
#include "Includes/Macros.h"
#include "dobby.h"

// ============================================================================
//  地铁跑酷 (Subway Surfers) 2.38.0 (com.kiloo.subwaysurf, versionCode 35915)
//  本地单机修改菜单  ——  LGL Android-Mod-Menu
//
//  功能:
//    0  角色无敌（碰撞无伤害：屏蔽 Stumble/Kill，正面撞击时短暂关闭碰撞穿透障碍）
//    1  穿透金币（自动吸取：强制开启角色 Magnetizer 磁铁触发器）
//    2  游戏变速 开关（自定义倍率 0.01 ~ 10.0 倍，通过 Time.timeScale 实现）
//    3  倍速数值输入框 (InputText)
//    4  货币最大（金币/钥匙 显示与结算 = 2147483647，即 32 位有符号整数上限）
// ============================================================================

// ------------------------- 目标库 -------------------------
#define targetLibName OBFUSCATE("libil2cpp.so")

// ------------------------- 偏移表（RVA, 来自 Il2CppDumper） -------------------------
#if defined(__aarch64__)
static constexpr uintptr_t RVA_Stumble              = 0xCCE10C;  // CharacterStumble::Stumble(DeathCause)
static constexpr uintptr_t RVA_Kill                 = 0xCCE224;  // CharacterStumble::Kill(DeathCause)
static constexpr uintptr_t RVA_OnControllerHit      = 0xD0A3BC;  // CharacterCollision::OnControllerColliderHit(ControllerColliderHit)
static constexpr uintptr_t RVA_ClearImpactFrame     = 0xD0A358;  // CharacterCollision::ClearImpactFrame()
static constexpr uintptr_t RVA_UpdateMovement       = 0xF3E3B0;  // CharacterMotor::UpdateMovement()
static constexpr uintptr_t RVA_SetDetectCollisions  = 0x209EDD8; // CharacterController::set_detectCollisions(bool)
static constexpr uintptr_t RVA_SetTimeScale         = 0x12E1F64; // UnityEngine.Time::set_timeScale(float)
static constexpr uintptr_t RVA_GetTimeScale         = 0x12E1F30; // UnityEngine.Time::get_timeScale()
static constexpr uintptr_t RVA_GetCurrency          = 0xCF1FE0;  // WalletModel::GetCurrency(CurrencyType)
static constexpr uintptr_t RVA_Magnetizer_OnEnable  = 0xC4A1E4;  // Magnetizer::OnEnable()
static constexpr uintptr_t RVA_Magnetizer_OnDisable = 0xC4A2EC;  // Magnetizer::OnDisable()
static constexpr uintptr_t RVA_Magnetizer_Enabled   = 0xC4A620;  // Magnetizer::MagnetizerEnabled()
static constexpr uintptr_t RVA_Magnetizer_Disabled  = 0xC4A640;  // Magnetizer::MagnetizerDisabled()
#elif defined(__arm__)
static constexpr uintptr_t RVA_Stumble              = 0x890CE4;
static constexpr uintptr_t RVA_Kill                 = 0x890E70;
static constexpr uintptr_t RVA_OnControllerHit      = 0x8DB4DC;
static constexpr uintptr_t RVA_ClearImpactFrame     = 0x8DB468;
static constexpr uintptr_t RVA_UpdateMovement       = 0xB753F4;
static constexpr uintptr_t RVA_SetDetectCollisions  = 0x20283F0;
static constexpr uintptr_t RVA_SetTimeScale         = 0xFBE938;
static constexpr uintptr_t RVA_GetTimeScale         = 0xFBE8F0;
static constexpr uintptr_t RVA_GetCurrency          = 0x8BDB68;
static constexpr uintptr_t RVA_Magnetizer_OnEnable  = 0x7EA43C;
static constexpr uintptr_t RVA_Magnetizer_OnDisable = 0x7EA56C;
static constexpr uintptr_t RVA_Magnetizer_Enabled   = 0x7EA940;
static constexpr uintptr_t RVA_Magnetizer_Disabled  = 0x7EA96C;
#else
#error "unsupported ABI"
#endif

// 以下字段偏移在 64 位/32 位 il2cpp 对象布局下不同 (对象头 16 vs 8 字节)
#if defined(__aarch64__)
// CharacterCollision._controller
#define OFF_COLLISION_CONTROLLER 0x28
// CharacterMotor._controller
#define OFF_MOTOR_CONTROLLER 0x38
// ControllerColliderHit.m_Normal (Vector3) 的 y/z 分量偏移 (m_Normal @0x2C)
#define OFF_HIT_NORMAL_Y 0x30
#define OFF_HIT_NORMAL_Z 0x34
#elif defined(__arm__)
// CharacterCollision._controller
#define OFF_COLLISION_CONTROLLER 0x14
// CharacterMotor._controller
#define OFF_MOTOR_CONTROLLER 0x1C
// ControllerColliderHit.m_Normal (Vector3) 的 y/z 分量偏移 (m_Normal @0x1C)
#define OFF_HIT_NORMAL_Y 0x20
#define OFF_HIT_NORMAL_Z 0x24
#endif
// 穿透障碍的持续帧数 (60fps 下约 0.25 秒；若 15 帧后仍撞到障碍会再次触发穿透)
#define GOD_PASS_FRAMES 15
// 32 位有符号整数上限
#define MAX_CURRENCY 2147483647

// ---------------------------------------------------------------------------
//  il2cpp icall 缓存槽（libil2cpp.so 静态数据里的 per-ABI 地址）
//  Time.set_timeScale / CharacterController.set_detectCollisions 都是"icall 包装器"：
//  第一次被调用时才按名字去向 il2cpp 的 icall 表解析。但实测本包(2.38.0)里
//  UnityEngine.Time::get_timeScale() 不在表里，主动调用它会导致 il2cpp 走
//  MissingMethodException 构造路径并空指针崩溃（2026-12-26 堆栈：#00 0x947734
//  SIGSEGV fault addr 0x30，调用点 libsubwaymenu.so 0x70774）。
//  所以 mod 侧绝不能主动触发解析：只有确认槽位已经被游戏自己填好（非空），
//  才可以直接调包装器；否则等游戏自己调用时由 hook 按倍率生效。
// ---------------------------------------------------------------------------
#if defined(__aarch64__)
static constexpr uintptr_t RVA_SLOT_SetTimeScaleIcall  = 0x2DB7428; // Time.set_timeScale 解析结果缓存
static constexpr uintptr_t RVA_SLOT_SetDetectCollIcall = 0x2DC0530; // CharacterController.set_detectCollisions 缓存
#elif defined(__arm__)
static constexpr uintptr_t RVA_SLOT_SetTimeScaleIcall  = 0x2769834;
static constexpr uintptr_t RVA_SLOT_SetDetectCollIcall = 0x2770AE8;
#endif

// ------------------------- 开关状态 -------------------------
static std::atomic<bool>  g_godMode{false};          // 角色无敌
static std::atomic<bool>  g_coinMagnet{false};       // 穿透金币
static std::atomic<bool>  g_speedHack{false};        // 变速开关
static std::atomic<float> g_speedMul{1.0f};          // 变速倍率 (0.01 ~ 10.0)
static std::atomic<bool>  g_maxCurrency{false};      // 货币最大

static std::atomic<int>   g_godFrames{0};            // 无敌穿透剩余帧数
static std::atomic<void*> g_magnetizer{nullptr};     // Magnetizer 实例
static std::atomic<void*> g_wallet{nullptr};         // WalletModel 实例
static std::atomic<float> g_baseTimeScale{1.0f};     // 游戏自己请求的 timeScale

static uintptr_t g_base = 0;

// ------------------------- 原始函数指针 -------------------------
static void (*old_Stumble)(void*, void*, const void*) = nullptr;
static void (*old_Kill)(void*, void*, const void*) = nullptr;
static void (*old_OnControllerHit)(void*, void*, const void*) = nullptr;
static void (*old_UpdateMovement)(void*, const void*) = nullptr;
static void (*old_SetTimeScale)(float, const void*) = nullptr;
static int  (*old_GetCurrency)(void*, int, const void*) = nullptr;
static void (*old_Magnetizer_OnEnable)(void*, const void*) = nullptr;
static void (*old_Magnetizer_OnDisable)(void*, const void*) = nullptr;
static void (*old_Magnetizer_Disabled)(void*, const void*) = nullptr;

// 直接调用（不经过 hook）的游戏函数
static void  (*fn_ClearImpactFrame)(void*, const void*) = nullptr;
static void  (*fn_SetDetectCollisions)(void*, bool, const void*) = nullptr;
static void  (*fn_MagnetizerEnabled)(void*, const void*) = nullptr;
static void  (*fn_MagnetizerDisabled)(void*, const void*) = nullptr;

// 某个 icall 包装器的缓存槽是否已被解析过（= 可以安全调用）
static inline bool icallSlotReady(uintptr_t slotRva) {
    return g_base != 0 && *(void *const *)(g_base + slotRva) != nullptr;
}

static inline float clampSpeed(float v) {
    if (!(v >= 0.01f)) v = 0.01f;
    if (v > 10.0f) v = 10.0f;
    return v;
}

// ============================================================================
//  1. 角色无敌（碰撞无伤害）
//     - Stumble / Kill 直接返回：任何碰撞、边界、跌落都不会触发受伤或死亡
//     - OnControllerColliderHit：撞到障碍物(法线非朝上)时，清空撞击帧并临时关闭
//       CharacterController 的碰撞检测 15 帧，让角色直接穿过障碍物而不是卡住
// ============================================================================
static void hook_Stumble(void* self, void* cause, const void* method) {
    if (g_godMode.load()) return; // 无伤：不进入踉跄/受伤状态
    old_Stumble(self, cause, method);
}

static void hook_Kill(void* self, void* cause, const void* method) {
    if (g_godMode.load()) return; // 无敌：不死亡
    old_Kill(self, cause, method);
}

static void hook_OnControllerHit(void* self, void* hit, const void* method) {
    if (g_godMode.load() && hit != nullptr) {
        // 法线 y < 0.5 视为撞到障碍物/火车/围栏（法线朝上的为地面接触，交给游戏原逻辑）
        float normalY = *(float*)((char*)hit + OFF_HIT_NORMAL_Y);
        if (normalY < 0.5f) {
            // 不记录撞击(不会触发 Stumble/Kill)，并临时关闭碰撞检测穿透障碍物
            g_godFrames.store(GOD_PASS_FRAMES);
            if (fn_ClearImpactFrame) fn_ClearImpactFrame(self, nullptr);
            void* ctrl = *(void**)((char*)self + OFF_COLLISION_CONTROLLER);
            // 只有该 icall 已被游戏解析过才调用，避免触发首次解析崩溃
            if (ctrl && fn_SetDetectCollisions && icallSlotReady(RVA_SLOT_SetDetectCollIcall))
                fn_SetDetectCollisions(ctrl, false, nullptr);
            return;
        }
    }
    old_OnControllerHit(self, hit, method);
}

// 每帧调用 (RunStatePlaying.OnStateUpdate -> CharacterMotor.UpdateMovement)
static void hook_UpdateMovement(void* self, const void* method) {
    old_UpdateMovement(self, method);
    if (g_godFrames.load() > 0) {
        if (g_godFrames.fetch_sub(1) == 1) {
            void* ctrl = *(void**)((char*)self + OFF_MOTOR_CONTROLLER);
            if (ctrl && fn_SetDetectCollisions && icallSlotReady(RVA_SLOT_SetDetectCollIcall))
                fn_SetDetectCollisions(ctrl, true, nullptr);
        }
    }
}

// ============================================================================
//  2. 穿透金币（自动吸取）
//     强制开启角色身上的 Magnetizer 触发器：进入范围内的金币/道具会被吸向角色并拾取
//     [KNOWN BUG] 该功能目前无效：钩子与开关状态均正常，但游戏内金币不会被吸过来。
//     尚未定位真正原因（可能 MagnetizerEnabled 只改了触发器状态，实际吸附逻辑在别处）。
// ============================================================================
static void hook_Magnetizer_OnEnable(void* self, const void* method) {
    old_Magnetizer_OnEnable(self, method);
    g_magnetizer.store(self);
    if (g_coinMagnet.load() && fn_MagnetizerEnabled) fn_MagnetizerEnabled(self, nullptr);
}

static void hook_Magnetizer_OnDisable(void* self, const void* method) {
    if (g_magnetizer.load() == self) g_magnetizer.store(nullptr);
    old_Magnetizer_OnDisable(self, method);
}

static void hook_Magnetizer_Disabled(void* self, const void* method) {
    if (g_coinMagnet.load()) return; // 磁铁开关开启时，禁止游戏关闭触发器
    old_Magnetizer_Disabled(self, method);
}

static void applyMagnet() {
    void* m = g_magnetizer.load();
    if (!m) return;
    if (g_coinMagnet.load()) {
        if (fn_MagnetizerEnabled) fn_MagnetizerEnabled(m, nullptr);
    } else {
        if (fn_MagnetizerDisabled) fn_MagnetizerDisabled(m, nullptr);
    }
}

// ============================================================================
//  3. 游戏变速
//     hook Time.set_timeScale：游戏请求 value 时，实际设置为 value * 倍率
// ============================================================================
static void hook_SetTimeScale(float value, const void* method) {
    g_baseTimeScale.store(value);
    if (g_speedHack.load() && value > 0.001f) {
        float v = value * g_speedMul.load();
        if (v < 0.01f) v = 0.01f;
        if (v > 20.0f) v = 20.0f;
        old_SetTimeScale(v, method);
    } else {
        old_SetTimeScale(value, method);
    }
}

// 开关切换 / 倍率修改后立刻生效
// 注意：这里不再调用 Time.get_timeScale（该 icall 在本包不存在，首次调用会让
// il2cpp 走 MissingMethodException 路径空指针崩溃）。改为：
//   - 若游戏的 set_timeScale icall 槽已解析（游戏自己调过），才主动下发新倍率；
//   - 否则什么都不做，等游戏下次调 Time.set_timeScale 时由 hook_SetTimeScale 按倍率生效。
static void applySpeed() {
    if (!old_SetTimeScale || g_base == 0) return;
    if (!icallSlotReady(RVA_SLOT_SetTimeScaleIcall)) return;
    float base = g_baseTimeScale.load();
    if (!(base > 0.001f)) base = 1.0f;
    float target = g_speedHack.load() ? (base * g_speedMul.load()) : base;
    if (target < 0.01f) target = 0.01f;
    if (target > 20.0f) target = 20.0f;
    old_SetTimeScale(target, nullptr);
}

// ============================================================================
//  4. 货币最大（32 位上限 2147483647）
//     hook WalletModel.GetCurrency：开关开启时，金币(1)/钥匙(2) 一律返回 int.MaxValue
// ============================================================================
static int hook_GetCurrency(void* self, int type, const void* method) {
    if (self) g_wallet.store(self);
    if (g_maxCurrency.load() && (type == 1 || type == 2)) return MAX_CURRENCY;
    return old_GetCurrency(self, type, method);
}

// ============================================================================
//  JNI: 功能列表
// ============================================================================
jobjectArray GetFeatureList(JNIEnv *env, jobject context) {
    jobjectArray ret;

    const char *features[] = {
            OBFUSCATE("Category_地铁跑酷 2.38.0 辅助菜单"),
            OBFUSCATE("0_Toggle_角色无敌（碰撞无伤害）"),
            OBFUSCATE("1_Toggle_穿透金币（自动吸取）"),
            OBFUSCATE("2_Toggle_游戏变速"),
            OBFUSCATE("3_InputText_倍速数值（0.01 - 10.0）"),
            OBFUSCATE("4_Toggle_货币最大（2147483647）"),
    };

    int Total_Feature = (sizeof features / sizeof features[0]);
    ret = (jobjectArray)
            env->NewObjectArray(Total_Feature, env->FindClass(OBFUSCATE("java/lang/String")),
                                env->NewStringUTF(""));

    for (int i = 0; i < Total_Feature; i++)
        env->SetObjectArrayElement(ret, i, env->NewStringUTF(features[i]));

    return (ret);
}

// ============================================================================
//  JNI: 菜单回调
// ============================================================================
void Changes(JNIEnv *env, jclass clazz, jobject obj, jint featNum, jstring featName,
             jint value, jlong Lvalue, jboolean boolean, jstring text) {
    switch (featNum) {
        case 0: // 角色无敌
            g_godMode.store(boolean == JNI_TRUE);
            LOGI(OBFUSCATE("god mode = %d"), (int) g_godMode.load());
            break;

        case 1: // 穿透金币
            g_coinMagnet.store(boolean == JNI_TRUE);
            applyMagnet();
            LOGI(OBFUSCATE("coin magnet = %d"), (int) g_coinMagnet.load());
            break;

        case 2: // 变速开关
            g_speedHack.store(boolean == JNI_TRUE);
            applySpeed();
            LOGI(OBFUSCATE("speed hack = %d, mul = %.2f"), (int) g_speedHack.load(), g_speedMul.load());
            break;

        case 3: // 倍速数值 (InputText)
            if (text != nullptr) {
                const char *s = env->GetStringUTFChars(text, nullptr);
                if (s != nullptr) {
                    char *end = nullptr;
                    float v = strtof(s, &end);
                    bool ok = (end != s) && isfinite(v);
                    env->ReleaseStringUTFChars(text, s);
                    if (ok) g_speedMul.store(clampSpeed(v));
                }
                applySpeed();
                LOGI(OBFUSCATE("speed multiplier = %.2f"), g_speedMul.load());
            }
            break;

        case 4: // 货币最大
            g_maxCurrency.store(boolean == JNI_TRUE);
            LOGI(OBFUSCATE("max currency = %d"), (int) g_maxCurrency.load());
            break;

        default:
            break;
    }
}

// ============================================================================
//  安装 hook
// ============================================================================
static void installHook(uintptr_t rva, void *hookFn, void **orig, const char *name) {
    void *addr = (void *) (g_base + rva);
    int res = DobbyHook(addr, (dobby_dummy_func_t) hookFn, (dobby_dummy_func_t *) orig);
    if (res == 0) {
        LOGI(OBFUSCATE("hook ok: %s @ %p"), name, addr);
    } else {
        LOGE(OBFUSCATE("hook FAILED: %s @ %p (%d)"), name, addr, res);
    }
}

void hack_thread() {
    while (!isLibraryLoaded(targetLibName)) {
        sleep(1);
    }
    g_base = getLibraryAddress(targetLibName);
    LOGI(OBFUSCATE("libil2cpp base = %p"), (void *) g_base);

    // 直接函数指针（用于在 hook 内调用原函数 / 主动触发）
    fn_ClearImpactFrame = (void (*)(void *, const void *)) (g_base + RVA_ClearImpactFrame);
    fn_SetDetectCollisions = (void (*)(void *, bool, const void *)) (g_base + RVA_SetDetectCollisions);
    fn_MagnetizerEnabled = (void (*)(void *, const void *)) (g_base + RVA_Magnetizer_Enabled);
    fn_MagnetizerDisabled = (void (*)(void *, const void *)) (g_base + RVA_Magnetizer_Disabled);

    installHook(RVA_Stumble, (void *) hook_Stumble, (void **) &old_Stumble, "CharacterStumble::Stumble");
    installHook(RVA_Kill, (void *) hook_Kill, (void **) &old_Kill, "CharacterStumble::Kill");
    installHook(RVA_OnControllerHit, (void *) hook_OnControllerHit, (void **) &old_OnControllerHit,
                "CharacterCollision::OnControllerColliderHit");
    installHook(RVA_UpdateMovement, (void *) hook_UpdateMovement, (void **) &old_UpdateMovement,
                "CharacterMotor::UpdateMovement");
    installHook(RVA_SetTimeScale, (void *) hook_SetTimeScale, (void **) &old_SetTimeScale,
                "UnityEngine.Time::set_timeScale");
    installHook(RVA_GetCurrency, (void *) hook_GetCurrency, (void **) &old_GetCurrency,
                "WalletModel::GetCurrency");
    installHook(RVA_Magnetizer_OnEnable, (void *) hook_Magnetizer_OnEnable, (void **) &old_Magnetizer_OnEnable,
                "Magnetizer::OnEnable");
    installHook(RVA_Magnetizer_OnDisable, (void *) hook_Magnetizer_OnDisable, (void **) &old_Magnetizer_OnDisable,
                "Magnetizer::OnDisable");
    installHook(RVA_Magnetizer_Disabled, (void *) hook_Magnetizer_Disabled, (void **) &old_Magnetizer_Disabled,
                "Magnetizer::MagnetizerDisabled");

    LOGI(OBFUSCATE("all hooks installed"));
}

// 库被 System.loadLibrary 加载时立即执行
__attribute__((constructor))
void lib_main() {
    std::thread(hack_thread).detach();
}
