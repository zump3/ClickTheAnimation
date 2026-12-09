// ClickTheAnimation - 全局鼠标点击特效（第二版）
// 支持：波纹 / 粒子爆裂 / 光点拖尾，颜色与大小可调，配置持久化，开机自启。
// 纯视觉、轻量、不拦截任何点击。
// 编译: g++ -O2 -mwindows -std=c++17 main.cpp -o ClickTheAnimation.exe -lgdiplus -lgdi32 -luser32 -lshell32

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601

#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <mutex>
#include <vector>
#include <cmath>
#include <cstdint>

typedef unsigned long PROPID;
#include <gdiplus.h>

#include "click_core.h"
#include "fx_lua_engine.h"
#include "fx_render_math.h"
#include "fx_package.h"
#include "app_state.h"   // 共享全局状态声明 + ActiveCmd + 时间工具
#include "config_io.h"   // 配置读写 + 文件工具（loadConfig/saveConfig/statFile 等）
#include "autostart.h"   // 开机自启（setAutostart，注册表逻辑）
#include "render.h"      // 渲染层（RenderFxCommands/RenderFrame/UpdateLayered）
#include "sparkle.h"     // 星芒闪光层（烘焙位图 + 渲染）
#include "screen_geometry.h"  // DPI 感知 + 虚拟桌面尺寸/原点（enablePerMonitorDpi/recomputeVirtualScreen）
#include "mouse_hook.h"  // 全局鼠标钩子线程（HookThreadProc，坐标归一化 + 命令/星芒产出）

// 注意：不用 using namespace Gdiplus，避免与 click_core.h 里的 Effect/Config 冲突
namespace GDIP = Gdiplus;

// ---------------------------------------------------------------------------
// 全局状态（定义在此，声明见 app_state.h）
// ---------------------------------------------------------------------------
Config                  g_config;
volatile bool           g_enabled = true;
volatile bool           g_paused = false;     // 暂停：冻结特效播放（不处理新点击、不推进渲染）
// 暂停时钟：暂停时记录起始，继续时把暂停时长累加进来，特效用 fxTime() 取"扣除暂停"的时钟，
// 实现"原地冻结"而非"恢复后跳变"。
volatile ULONGLONG      g_pauseStartMs = 0;
volatile ULONGLONG      g_pauseAccumMs = 0;
volatile int            g_screenOriginX = 0;   // 虚拟桌面原点（副屏在主屏左侧时为负）
volatile int            g_screenOriginY = 0;
volatile int            g_screenW = 0;          // 虚拟桌面宽高（覆盖所有显示器）
volatile int            g_screenH = 0;
volatile bool           g_running = true;
HWND                    g_hwnd = nullptr;
DWORD                   g_hookThreadId = 0;
HHOOK                   g_mouseHook = nullptr;
constexpr UINT          WM_TRAYICON = WM_APP + 1;

// ---------------------------------------------------------------------------
// Lua 特效引擎状态（脚本 → 命令 → 屏幕渲染）
// ---------------------------------------------------------------------------
FxLuaEngine             g_luaEngine;                 // 全局唯一的 Lua 引擎实例
volatile bool           g_luaAvailable = false;       // 是否有可用的自定义特效脚本
std::mutex              g_fxMutex;                    // 保护 g_fxCmds（hook 线程写、渲染线程读）
std::vector<ActiveCmd>  g_fxCmds;

// 星芒闪光：每次点击无条件叠加一次，独立于粒子/光环
std::mutex              g_sparkleMutex;
std::vector<Sparkle>    g_sparkles;
SparkleTex              g_sparkleTex;                  // 星芒位图缓存（惰性烘焙）
volatile bool           g_sparkleEnabled = false;      // 星芒闪光开关（默认关闭）

// 特效包列表：扫描 effects/ 目录得到，当前选中包索引用 g_activePackageIdx
std::vector<EffectPackage> g_packages;
int                       g_activePackageIdx = -1;   // -1 = 无（回退内置特效）
std::string               g_activePackageId;          // 当前包 id（用于持久化）
std::mutex                g_packageMutex;              // 保护 g_packages/g_activePackageIdx

// 热加载：当前激活包 effect.lua 的文件指纹（上次加载时的基线）
FileStamp                g_activeFileStamp;

// 配置热加载：config.ini 的文件指纹（上次加载时的基线），供轮询检测变化
FileStamp                g_configStamp;

// 菜单命令 ID 已在 click_core.h 定义（CMD_*），这里直接引用
// 声明 per-monitor DPI 感知与虚拟桌面尺寸计算已移到 screen_geometry.h
// （enablePerMonitorDpi / recomputeVirtualScreen），控制 main.cpp 大小。

ULONGLONG now_ms() { return GetTickCount64(); }

// 特效时钟：墙钟扣除累计暂停时长。暂停期间特效保持冻结，恢复后无缝续播。
ULONGLONG fxTime() {
    ULONGLONG t = now_ms();
    if (g_paused) {
        // 暂停中：冻结在暂停起始时刻
        ULONGLONG start = g_pauseStartMs;
        return start - g_pauseAccumMs;
    }
    return t - g_pauseAccumMs;
}

// 切换暂停状态，维护暂停时钟累加。供托盘菜单和配置热加载共用。
void togglePause() {
    if (!g_paused) {
        g_pauseStartMs = now_ms();
        g_paused = true;
    } else {
        g_pauseAccumMs += (now_ms() - g_pauseStartMs);
        g_paused = false;
    }
}

// 特效包菜单项 ID 分区
constexpr int CMD_PACKAGE_BASE = 5000;

// 扫描 effects/ 目录下所有特效包（含 manifest.json 和 effect.lua 的子目录）
static void scanEffectPackages() {
    std::vector<EffectPackage> found;
    WIN32_FIND_DATAW fd;
    HANDLE hFind = FindFirstFileW((effectsDir() + L"*").c_str(), &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        std::lock_guard<std::mutex> lk(g_packageMutex);
        g_packages = found;
        return;
    }
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (fd.cFileName[0] == L'.') continue;   // 跳过 . 和 ..
        std::wstring dirName(fd.cFileName);
        std::wstring base = effectsDir() + dirName + L"\\";

        // 读取 manifest.json（UTF-8）
        std::string manifest = readFileUtf8(base + L"manifest.json");
        // effect.lua 是否存在
        std::string luaPath = wstringToUtf8(base + L"effect.lua");
        std::string luaSrc = readFileUtf8(base + L"effect.lua");
        bool hasLua = !luaSrc.empty();

        EffectPackage p = makePackage(wstringToUtf8(dirName), manifest, luaPath, hasLua);
        if (p.valid()) found.push_back(p);
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);

    std::lock_guard<std::mutex> lk(g_packageMutex);
    g_packages = found;
}

// 加载并激活指定索引的包；返回是否成功
static bool activatePackage(int idx) {
    std::vector<EffectPackage> snapshot;
    { std::lock_guard<std::mutex> lk(g_packageMutex); snapshot = g_packages; }
    if (idx < 0 || idx >= (int)snapshot.size()) {
        g_luaAvailable = false;
        return false;
    }
    std::string src = readFileUtf8(utf8ToWstring(snapshot[idx].luaPath));
    if (src.empty()) { g_luaAvailable = false; return false; }

    std::string err;
    bool ok = g_luaEngine.loadScript(src, err);
    g_luaAvailable = ok && g_luaEngine.hasOnClick();
    g_activePackageId = snapshot[idx].id;

    // 记录脚本文件指纹，供热加载检测后续改动
    g_activeFileStamp = statFile(utf8ToWstring(snapshot[idx].luaPath));

    // 写加载结果日志（供 verify 和调试确认）
    FILE* lf = _wfopen((effectsDir() + L"lua_load.log").c_str(), L"w");
    if (lf) {
        fwprintf(lf, L"package=%hs\nloaded=%d\nhas_on_click=%d\nerr=%hs\n",
            snapshot[idx].id.c_str(), ok ? 1 : 0, g_luaAvailable ? 1 : 0, err.c_str());
        fclose(lf);
    }
    return g_luaAvailable;
}

// 启动时：扫描所有包，优先恢复上次选中的包，否则激活第一个
static void loadLuaEffects() {
    scanEffectPackages();

    // 在锁内确定要激活的包索引，释放锁后再调用 activatePackage（避免持锁重入死锁）
    int target = -1;
    {
        std::lock_guard<std::mutex> lk(g_packageMutex);
        if (g_packages.empty()) return;
        target = 0;
        if (!g_activePackageId.empty()) {
            for (int i = 0; i < (int)g_packages.size(); ++i) {
                if (g_packages[i].id == g_activePackageId) { target = i; break; }
            }
        }
        g_activePackageIdx = target;
        g_activePackageId = g_packages[target].id;
    }
    activatePackage(target);
    // 无包则 g_luaAvailable 保持 false，回退内置特效
}

// 重新扫描 effects/ 目录并重载当前包（供「重新加载特效」菜单与自动检测共用）。
// 保留当前选中包 id 偏好；若该包已不存在则回退到第一个包或内置特效。
static void reloadEffects() {
    std::string prevId = g_activePackageId;
    scanEffectPackages();

    int target = -1;
    {
        std::lock_guard<std::mutex> lk(g_packageMutex);
        if (g_packages.empty()) {
            g_activePackageIdx = -1;
            g_activePackageId.clear();
            g_luaAvailable = false;
            g_activeFileStamp = FileStamp{};
            return;
        }
        target = 0;
        if (!prevId.empty()) {
            for (int i = 0; i < (int)g_packages.size(); ++i) {
                if (g_packages[i].id == prevId) { target = i; break; }
            }
        }
        g_activePackageIdx = target;
        g_activePackageId = g_packages[target].id;
    }
    activatePackage(target);
}

// 自动热加载检测：若当前激活包的脚本文件被改动，则重载。
// 由 WM_TIMER 周期调用（节流，避免每帧都读磁盘）。
static void checkAutoReload() {
    // 仅当有激活包时才检测（无包时回退内置特效，无需检测）
    std::string luaPath;
    {
        std::lock_guard<std::mutex> lk(g_packageMutex);
        if (g_activePackageIdx < 0 || g_activePackageIdx >= (int)g_packages.size())
            return;
        luaPath = g_packages[g_activePackageIdx].luaPath;
    }
    if (luaPath.empty()) return;

    FileStamp cur = statFile(utf8ToWstring(luaPath));
    if (shouldReload(g_activeFileStamp, cur)) {
        // 脚本变化：重载当前包。activatePackage 会重新记录指纹。
        int idx = -1;
        {
            std::lock_guard<std::mutex> lk(g_packageMutex);
            idx = g_activePackageIdx;
        }
        if (idx >= 0) activatePackage(idx);
    }
}

// 配置热加载：检测 config.ini 是否被外部（设置器）改动，改了则重新加载并应用。
// 由 WM_TIMER 周期调用（与 checkAutoReload 共用节流）。

static void checkConfigReload() {
    FileStamp cur = statFile(configPath());
    if (!shouldReload(g_configStamp, cur)) return;
    g_configStamp = cur;   // 先更新基线，避免重入

    // 记录变化前的关键值，用于判断是否需要额外动作
    bool oldAutostart = g_config.autostart;
    bool oldPaused = g_paused;
    std::string oldPackage = g_activePackageId;

    loadConfig();   // 重新读 config.ini，更新 g_config / g_enabled / g_activePackageId / g_paused

    // 自启状态变化 → 同步注册表
    if (g_config.autostart != oldAutostart) {
        setAutostart(g_config.autostart);
    }

    // 暂停状态变化（设置器改了 config.ini 的 paused）→ 维护暂停时钟
    if (g_paused != oldPaused) {
        togglePause();
    }

    // 选中的特效包变化 → 重新扫描并激活对应包
    if (g_activePackageId != oldPackage) {
        loadLuaEffects();
    }
}

// ---------------------------------------------------------------------------
// 开机自启（注册表 HKCU\...\Run）
// ---------------------------------------------------------------------------
// setAutostart 已移到 autostart.h（控制 main.cpp 大小）

// ---------------------------------------------------------------------------
// 托盘菜单
// ---------------------------------------------------------------------------
static NOTIFYICONDATA g_nid = {};

static void AddTrayIcon(HWND hwnd) {
    g_nid.cbSize = sizeof(NOTIFYICONDATA);
    g_nid.hWnd = hwnd; g_nid.uID = 1;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    lstrcpyA(g_nid.szTip, "点击特效");
    Shell_NotifyIcon(NIM_ADD, &g_nid);
}

static void ShowTrayMenu(HWND hwnd);

static void ShowTrayMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    // 托盘菜单极简：暂停/继续 + 退出，其余设置项已迁移到「特效设置器」。
    AppendMenuW(menu, MF_STRING, CMD_PAUSE, g_paused ? L"继续" : L"暂停");
    AppendMenuW(menu, MF_STRING, CMD_EXIT, L"退出");

    POINT pt; GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

// ---------------------------------------------------------------------------
// 窗口过程
// ---------------------------------------------------------------------------
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_DESTROY:
            g_running = false; PostQuitMessage(0); return 0;

        case WM_DISPLAYCHANGE:
            // 显示器切换/分辨率变化：重算虚拟屏范围，调整分层窗口覆盖整个桌面。
            // 注意：副屏在主屏左侧时原点为负，窗口须移到 (g_screenOriginX, g_screenOriginY)。
            recomputeVirtualScreen();
            SetWindowPos(hwnd, nullptr,
                         g_screenOriginX, g_screenOriginY, g_screenW, g_screenH,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;

        case WM_TIMER:
            if (wp == 1) {
                // 自动热加载检测（节流：约每 500ms 一次，避免每帧读磁盘）
                static ULONGLONG lastReloadCheck = 0;
                ULONGLONG t = now_ms();
                if (t - lastReloadCheck >= 500) {
                    lastReloadCheck = t;
                    checkAutoReload();
                    checkConfigReload();
                }

                int w = g_screenW;
                int h = g_screenH;
                HDC hdc = GetDC(nullptr);
                UpdateLayered(hwnd, hdc, w, h);
                ReleaseDC(nullptr, hdc);
            }
            return 0;

        case WM_TRAYICON:
            if (LOWORD(lp) == WM_RBUTTONUP) ShowTrayMenu(hwnd);
            return 0;

        case WM_COMMAND: {
            int id = LOWORD(wp);
            // 托盘菜单极简化：暂停/继续 + 退出，其余设置均通过设置器改 config.ini + 引擎轮询生效。
            if (id == CMD_EXIT) {
                DestroyWindow(hwnd);
                return 0;
            }
            if (id == CMD_PAUSE) {
                togglePause();
                saveConfig();   // 持久化暂停状态，供下次启动恢复
                return 0;
            }
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// 全局鼠标钩子
// ---------------------------------------------------------------------------
// HookThreadProc 已移到 mouse_hook.h（控制 main.cpp 大小），此处直接使用。

// ---------------------------------------------------------------------------
// 主函数
// ---------------------------------------------------------------------------
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int) {
    // 单实例保护：命名互斥量，防止多开导致全局钩子重复、多个分层窗口叠加、
    // 特效重复播放与 config.ini 轮询冲突。句柄保留至进程退出（OS 自动释放）。
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"ClickTheAnimation_SingleInstance");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(hMutex);
        return 0;   // 已有实例在运行，静默退出
    }

    enablePerMonitorDpi();   // 先声明 DPI 感知，再取屏幕尺寸与坐标
    loadConfig();
    g_configStamp = statFile(configPath());   // 记录 config 基线，供轮询检测变化
    loadLuaEffects();   // 尝试加载自定义 Lua 特效脚本

    GDIP::GdiplusStartupInput gpsi; ULONG_PTR tok = 0;
    GDIP::GdiplusStartup(&tok, &gpsi, nullptr);

    // 烘焙星芒贴图（惰性缓存，进程内复用，不依赖外部 PNG）
    bakeSparkleTexture(g_sparkleTex, 96);

    const wchar_t* cls = L"ClickTheAnimationLayer";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc; wc.hInstance = hInst; wc.lpszClassName = cls;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    // 窗口覆盖整个虚拟桌面（所有显示器），原点即虚拟屏原点。
    // 这样副屏在主屏左侧（原点为负）或分辨率不同时，点击坐标仍能正确映射到窗口内。
    recomputeVirtualScreen();
    g_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        cls, L"ClickTheAnimation", WS_POPUP,
        g_screenOriginX, g_screenOriginY, g_screenW, g_screenH,
        nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) { GDIP::GdiplusShutdown(tok); return 1; }

    ShowWindow(g_hwnd, SW_SHOWNA);  // 必须显示，否则特效画不出来

    HANDLE ht = CreateThread(nullptr, 0, HookThreadProc, nullptr, 0, &g_hookThreadId);
    AddTrayIcon(g_hwnd);

    SetTimer(g_hwnd, 1, 16, nullptr);
    MSG msg;
    while (g_running && GetMessage(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg); DispatchMessage(&msg);
    }

    g_running = false;
    KillTimer(g_hwnd, 1);
    Shell_NotifyIcon(NIM_DELETE, &g_nid);
    PostThreadMessage(g_hookThreadId, WM_QUIT, 0, 0);
    WaitForSingleObject(ht, 1000);
    CloseHandle(ht);
    GDIP::GdiplusShutdown(tok);
    return 0;
}
