// 应用全局状态声明（main.cpp 与 render.h 共享）
// 定义放在 main.cpp，这里只做 extern 声明，供渲染模块访问。
#ifndef APP_STATE_H
#define APP_STATE_H

#include <windows.h>
#include <mutex>
#include <vector>
#include <string>
#include <cstdint>

#include "click_core.h"
#include "fx_cmds.h"
#include "fx_package.h"
#include "fx_lua_engine.h"

// 活跃命令（Lua 脚本产出，带出生时刻）
struct ActiveCmd {
    FxCmd        cmd;
    ULONGLONG    bornTick;   // 出生时刻(ms)
};

// 星芒闪光事件：每次点击无条件叠加一次，与粒子/光环解耦
struct Sparkle {
    int         x, y;         // 点击坐标
    ULONGLONG   bornTick;     // 出生时刻(ms)
};

// 星芒时长（毫秒）
inline constexpr int kSparkleDurationMs = 320;

// ---- 全局状态（定义在 main.cpp）----
extern Config            g_config;
extern volatile bool     g_enabled;
extern volatile bool     g_paused;
extern volatile bool     g_running;
extern HWND              g_hwnd;
extern DWORD             g_hookThreadId;
extern HHOOK             g_mouseHook;

extern FxLuaEngine       g_luaEngine;
extern volatile bool     g_luaAvailable;
extern std::mutex        g_fxMutex;
extern std::vector<ActiveCmd> g_fxCmds;

extern std::mutex        g_sparkleMutex;
extern std::vector<Sparkle> g_sparkles;
extern volatile bool     g_sparkleEnabled;   // 星芒闪光开关（false=不显示白色星芒）

extern std::vector<EffectPackage> g_packages;
extern int              g_activePackageIdx;
extern std::string      g_activePackageId;
extern std::mutex       g_packageMutex;

extern FileStamp        g_activeFileStamp;
extern FileStamp        g_configStamp;

extern volatile ULONGLONG g_pauseStartMs;
extern volatile ULONGLONG g_pauseAccumMs;

// 虚拟桌面原点（SM_XVIRTUALSCREEN / SM_YVIRTUALSCREEN）。分层窗口覆盖整个虚拟桌面，
// 窗口内坐标 = 虚拟桌面坐标 - 原点。切换显示器（WM_DISPLAYCHANGE）时同步更新。
extern volatile int  g_screenOriginX;
extern volatile int  g_screenOriginY;
extern volatile int  g_screenW;
extern volatile int  g_screenH;

// ---- 时间工具（定义在 main.cpp）----
ULONGLONG now_ms();
ULONGLONG fxTime();          // 特效时钟：扣除累计暂停时长
void      togglePause();     // 切换暂停状态，维护暂停时钟

#endif
