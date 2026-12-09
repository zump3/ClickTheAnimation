// 屏幕几何与 DPI 感知：把「虚拟桌面覆盖 + per-monitor DPI」逻辑从 main.cpp 拆出，
// 用于控制 main.cpp 大小（提交钩子限 20KB）。
// 核心问题：切换显示器后点击位置与特效位置错位，根源有三——
//   1) 窗口只覆盖主屏（SM_CXSCREEN），副屏在主屏左侧时坐标为负、分辨率不同时越界；
//   2) 鼠标钩子给的是虚拟桌面坐标，渲染却当成窗口内坐标用；
//   3) DPI 缩放导致物理像素与逻辑像素比例错位。
// 本文件提供：声明 DPI 感知 + 重算虚拟桌面尺寸/原点。
#ifndef SCREEN_GEOMETRY_H
#define SCREEN_GEOMETRY_H

#include <windows.h>
#include "app_state.h"

// 声明 per-monitor DPI 感知：让鼠标钩子坐标与渲染画布都使用物理像素，
// 消除显示器缩放（尤其切换显示器后）导致的坐标错位。
// 优先用 V2（Win10 1703+），失败回退 V1，再回退系统级感知。
// 说明：_WIN32_WINNT 设为 0x0601（Win7），SDK 头不声明 V2 常量，这里内联其值：
//   PER_MONITOR_AWARE_V2 = (HANDLE)-4，PER_MONITOR_AWARE = (HANDLE)-3。
#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((HANDLE)-4)
#endif
#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE ((HANDLE)-3)
#endif
inline void enablePerMonitorDpi() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    typedef BOOL (WINAPI *SetProcessDpiAwarenessContextFn)(HANDLE);
    typedef HRESULT (WINAPI *SetProcessDpiAwarenessFn)(int);
    if (user32) {
        auto pCtx = (SetProcessDpiAwarenessContextFn)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (pCtx && pCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return;
        if (pCtx && pCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE)) return;
        auto pAware = (SetProcessDpiAwarenessFn)GetProcAddress(user32, "SetProcessDpiAwareness");
        if (pAware) { pAware(/*PROCESS_PER_MONITOR_DPI_AWARE*/2); return; }
    }
    SetProcessDPIAware();
}

// 计算虚拟桌面尺寸与原点（覆盖所有显示器，含副屏在主屏左侧的负坐标情况）。
// 更新全局 g_screenW/g_screenH/g_screenOriginX/g_screenOriginY。
inline void recomputeVirtualScreen() {
    g_screenOriginX = GetSystemMetrics(SM_XVIRTUALSCREEN);
    g_screenOriginY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    g_screenW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    g_screenH = GetSystemMetrics(SM_CYVIRTUALSCREEN);
}

#endif
