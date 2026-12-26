# Subway Surfers 2.38.0 — Mod Menu (native source)

Native mod menu source for **Subway Surfers 2.38.0** (`com.kiloo.subwaysurf`, versionCode `35915`)
built on top of the [LGLTeam/Android-Mod-Menu](https://github.com/LGLTeam/Android-Mod-Menu) template
(Dobby + KittyMemory + xDL + ImGui menu).

| | |
|---|---|
| Game | Subway Surfers 2.38.0 (international), `com.kiloo.subwaysurf` / versionCode 35915 |
| Engine | Unity 2020.3.30f1, IL2CPP, arm64-v8a + armeabi-v7a |
| Target library | `libil2cpp.so` |
| Scope | Local / offline only — nothing is sent to or modified on any server |

## Features & status

| # | Feature | Status | How it works |
|---|---------|--------|--------------|
| 0 | God mode (no collision damage) | Implemented | Hooks `CharacterStumble.Stumble` / `Kill` (returns early) and `CharacterCollision.OnControllerColliderHit` (clears the impact frame, then briefly disables the `CharacterController` collider for 15 frames so the runner passes through obstacles). |
| 1 | Coin magnet / "pass-through coins" (auto-vacuum) | ❌ **KNOWN BUG — NO EFFECT** | Hooks `Magnetizer.OnEnable` / `OnDisable` / `MagnetizerDisabled` and force-calls `Magnetizer.MagnetizerEnabled()`. The toggle state is stored and the hooks do fire, but coins are **not** attracted in game. See below. |
| 2 | Game speed (0.01x – 10.0x) | Implemented | Hooks `UnityEngine.Time.set_timeScale`; the value the game requests is multiplied by the configured multiplier (`hook_SetTimeScale`). |
| 3 | Speed multiplier input (0.01 – 10.0) | Implemented | `InputText` field, clamped to `[0.01, 10.0]`. |
| 4 | Max currency (2147483647) | Implemented | Hooks `WalletModel.GetCurrency`; coins (`type == 1`) and keys (`type == 2`) return `int.MaxValue`. |

### Known bug: coin magnet (feature #1) has no effect

The coin-magnet feature **does not work** in the current source. What it tries to do:

1. `hook_Magnetizer_OnEnable` remembers the player's `Magnetizer` instance and, while the toggle is on, calls
   `Magnetizer.MagnetizerEnabled(self, nullptr)`.
2. `hook_Magnetizer_Disabled` swallows the game's attempt to turn the magnetizer off while the toggle is on.
3. `applyMagnet()` calls `MagnetizerEnabled` / `MagnetizerDisabled` when the toggle changes.

Despite that, coins are still not pulled toward the runner. It is most likely that `MagnetizerEnabled()` only
flips a trigger/flag used by the game's own pickup power-up, while the actual attraction loop lives somewhere
else (e.g. `Magnetizer.OnTriggerStay` / `Update`, a separate pickup-radius component, or a power-up state
check). **No fix has been verified yet — treat feature #1 as broken.** Pull requests are welcome.

### Crash fix that is already included

Early builds crashed immediately at launch with a native crash while the menu was being built:

```
signal 11 (SIGSEGV), code 1 (SEGV_MAPERR), fault addr 0x30
Cause: null pointer dereference
  #00 0x947734  libil2cpp.so
  #04 0x12e1f50 libil2cpp.so   (UnityEngine.Time.get_timeScale wrapper)
  #05 0x70774   libsubwaymenu.so
```

Why: `applySpeed()` called `UnityEngine.Time.get_timeScale()` directly. In 2.38.0 that icall is **not
registered** in `libil2cpp.so`; the first call makes il2cpp run its `MissingMethodException` construction
path, which dereferences a null pointer and kills the process (it fired as soon as the menu read the saved
state of the speed toggle).

What this source does instead:

* `get_timeScale` is never called.
* `applySpeed()` only pushes a new `timeScale` if the game has already resolved the `set_timeScale` icall
  itself (the per-ABI icall cache slot is non-null); otherwise it does nothing and the new multiplier is
  applied the next time the game calls `Time.set_timeScale` (`hook_SetTimeScale`).
* The same guard is applied to `CharacterController.set_detectCollisions`, another lazily-resolved icall used
  by the god-mode pass-through logic.

## Offsets (RVA in `libil2cpp.so`)

| Symbol | arm64-v8a | armeabi-v7a |
|---|---|---|
| `CharacterStumble::Stumble` | `0xCCE10C` | `0x890CE4` |
| `CharacterStumble::Kill` | `0xCCE224` | `0x890E70` |
| `CharacterCollision::OnControllerColliderHit` | `0xD0A3BC` | `0x8DB4DC` |
| `CharacterCollision::ClearImpactFrame` | `0xD0A358` | `0x8DB468` |
| `CharacterMotor::UpdateMovement` | `0xF3E3B0` | `0xB753F4` |
| `CharacterController::set_detectCollisions` | `0x209EDD8` | `0x20283F0` |
| `UnityEngine.Time::set_timeScale` | `0x12E1F64` | `0xFBE938` |
| `WalletModel::GetCurrency` | `0xCF1FE0` | `0x8BDB68` |
| `Magnetizer::OnEnable` | `0xC4A1E4` | `0x7EA43C` |
| `Magnetizer::OnDisable` | `0xC4A2EC` | `0x7EA56C` |
| `Magnetizer::MagnetizerEnabled` | `0xC4A620` | `0x7EA940` |
| `Magnetizer::MagnetizerDisabled` | `0xC4A640` | `0x7EA96C` |
| icall slot: `Time.set_timeScale` | `0x2DB7428` | `0x2769834` |
| icall slot: `CharacterController.set_detectCollisions` | `0x2DC0530` | `0x2770AE8` |

Field offsets: `CharacterCollision._controller` = `0x28` (arm64) / `0x14` (armv7);
`CharacterMotor._controller` = `0x38` / `0x1C`; `ControllerColliderHit.m_Normal.y` = `0x30` / `0x20`.

> Offsets are specific to **2.38.0 (35915)** only.

## Repository layout

```
jni/Main.cpp       # all mod logic: hooks, offsets, feature list, Changes()
jni/Android.mk     # ndk-build module (libsubwaymenu.so)
jni/Application.mk # ABI / STL settings
java/com/android/support/Main.java  # JNI entry + System.loadLibrary("subwaymenu")
```

The rest of the template (ImGui menu `Menu.cpp`, `Menu.java`, `Jni.cpp`, Dobby, KittyMemory, xDL) is
unmodified upstream code from [LGLTeam/Android-Mod-Menu](https://github.com/LGLTeam/Android-Mod-Menu) —
drop the files above into a checkout of that template.

## Building

1. Clone the LGL Android-Mod-Menu template and put this repo's `jni/*` files in place (`Main.cpp`,
   `Android.mk`, `Application.mk`), and `Main.java` under `com/android/support/`.
2. Build the native library with the Android NDK (tested with NDK r25):

   ```sh
   cd app/src/main/jni
   ndk-build
   ```

3. Build the Java helper dex (the template's `Main`, `Menu`, `Preferences`, `CrashHandler`, ... classes) and
   inject `Lcom/android/support/Main;->Start(Landroid/content/Context;)V` right after `super.onCreate()`
   of the game's launcher activity (`com.sybogames.chili.multidex.ChiliMultidexSupportActivity`), add
   `SYSTEM_ALERT_WINDOW` + the `com.android.support.Launcher` service, rebuild and re-sign the APK.

## Disclaimer

* For **educational purposes only** — learning how IL2CPP hooking, Dobby and mod menus work.
* Single-player / offline local modification only. No online services, servers, leaderboards or other
  players are touched, and no game files are redistributed here.
* Not affiliated with, endorsed by, or sponsored by SYBO Games / Kiloo.
* Modifying a game client may violate its Terms of Service and can get your account banned — use at your
  own risk. Do not sell or redistribute patched APKs.

## Credits & license

* [LGLTeam/Android-Mod-Menu](https://github.com/LGLTeam/Android-Mod-Menu) — menu template
* [Dobby](https://github.com/jmpews/Dobby) — inline hooking
* KittyMemory, xDL, Il2CppDumper — tooling

Released under the MIT License (see `LICENSE`).
