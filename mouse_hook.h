// 全局鼠标钩子线程：WH_MOUSE_LL 捕获左键点击，把虚拟桌面坐标归一化为窗口内坐标后，
// 产出星芒事件与 Lua 特效命令。从 main.cpp 拆出以控制其大小（提交钩子限 20KB）。
// 依赖 app_state.h 的全局状态（g_*），以及 main.cpp 里定义的 fxTime()。
#ifndef MOUSE_HOOK_H
#define MOUSE_HOOK_H

#include <windows.h>
#include <algorithm>
#include <string>
#include <mutex>
#include <vector>
#include "app_state.h"

// 钩子线程入口：安装低级鼠标钩子 + 消息循环 + 定期清理过期命令/星芒。
inline DWORD WINAPI HookThreadProc(LPVOID) {
    MSG msg;
    PeekMessage(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

    g_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, [](int code, WPARAM wp, LPARAM lp) -> LRESULT {
        if (code >= 0 && g_enabled && !g_paused && wp == WM_LBUTTONDOWN) {
            auto* info = reinterpret_cast<MSLLHOOKSTRUCT*>(lp);
            // 钩子给的是虚拟桌面坐标（副屏在主屏左侧时为负值）。
            // 分层窗口覆盖整个虚拟桌面且窗口原点即虚拟屏原点，故窗口内坐标 = 坐标 - 原点。
            int cx = info->pt.x - g_screenOriginX;
            int cy = info->pt.y - g_screenOriginY;

            // 星芒闪光：开关打开时才叠加一次（无论走 Lua 还是内置特效路径）
            if (g_sparkleEnabled) {
                Sparkle s; s.x = cx; s.y = cy; s.bornTick = fxTime();
                std::lock_guard<std::mutex> lk(g_sparkleMutex);
                g_sparkles.push_back(s);
            }

            // 若 Lua 特效可用，走脚本命令路径
            if (g_luaAvailable) {
                FxCommandBuffer buf;
                std::string err;
                if (g_luaEngine.fireClick((float)cx, (float)cy, buf, err)) {
                    ULONGLONG born = fxTime();
                    std::lock_guard<std::mutex> lk(g_fxMutex);
                    for (const auto& c : buf.commands) {
                        ActiveCmd ac; ac.cmd = c; ac.bornTick = born;
                        g_fxCmds.push_back(ac);
                    }
                }
                // 脚本出错时静默忽略（内置特效已移除，无回退）
            }
        }
        return CallNextHookEx(nullptr, code, wp, lp);
    }, nullptr, 0);

    while (g_running) {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) goto done;
            TranslateMessage(&msg); DispatchMessage(&msg);
        }
        ULONGLONG tNow = fxTime();
        {   // 清理过期的 Lua 命令
            std::lock_guard<std::mutex> lk(g_fxMutex);
            g_fxCmds.erase(std::remove_if(g_fxCmds.begin(), g_fxCmds.end(),
                [tNow](const ActiveCmd& ac){
                    float durMs = ac.cmd.duration * 1000.0f;
                    if (durMs <= 0.0f) durMs = 400.0f;
                    return (long long)tNow - (long long)ac.bornTick > (long long)durMs;
                }), g_fxCmds.end());
        }
        {   // 清理过期的星芒事件
            std::lock_guard<std::mutex> lk(g_sparkleMutex);
            g_sparkles.erase(std::remove_if(g_sparkles.begin(), g_sparkles.end(),
                [tNow](const Sparkle& s){
                    return (long long)tNow - (long long)s.bornTick > (long long)kSparkleDurationMs;
                }), g_sparkles.end());
        }
        WaitMessage();
    }
done:
    if (g_mouseHook) UnhookWindowsHookEx(g_mouseHook);
    return 0;
}

#endif
