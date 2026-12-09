// 集成验证：启动后检查窗口可见性 + 模拟点击验证钩子捕获
// 用法: verify.exe <程序路径>
#include <windows.h>
#include <cstdio>
#include <string.h>

int main(int argc, char** argv) {
    const char* exe = argc > 1 ? argv[1] : "ClickTheAnimation.exe";
    printf("验证目标: %s\n", exe);
    int fails = 0;

    // 1. 启动程序
    STARTUPINFOA si = {}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(exe, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        printf("[FAIL] 启动失败, err=%lu\n", GetLastError());
        return 1;
    }
    printf("[ok] 程序已启动 (PID=%lu)\n", pi.dwProcessId);
    Sleep(1500);

    // 2. 找到程序窗口（类名 ClickTheAnimationLayer）
    HWND hwnd = FindWindowA("ClickTheAnimationLayer", nullptr);
    if (!hwnd) {
        printf("[FAIL] 找不到特效窗口\n");
        TerminateProcess(pi.hProcess, 0);
        return 1;
    }
    printf("[ok] 找到特效窗口 (hwnd=%p)\n", (void*)hwnd);

    // 3. 检查窗口是否可见（这是本次修复的核心：ShowWindow）
    BOOL visible = IsWindowVisible(hwnd);
    printf("%s 窗口可见性=%d\n", visible ? "[ok]" : "[FAIL]", (int)visible);
    if (!visible) {
        printf("[FAIL] 窗口不可见，特效无法显示\n");
        TerminateProcess(pi.hProcess, 0);
        return 1;
    }

    // 4. 检查分层窗口标志
    LONG ex = GetWindowLongPtrA(hwnd, GWL_EXSTYLE);
    BOOL layered = (ex & WS_EX_LAYERED) != 0;
    BOOL transparent = (ex & WS_EX_TRANSPARENT) != 0;
    BOOL topmost = (ex & WS_EX_TOPMOST) != 0;
    printf("%s WS_EX_LAYERED=%d WS_EX_TRANSPARENT=%d WS_EX_TOPMOST=%d\n",
        (layered && transparent && topmost) ? "[ok]" : "[FAIL]",
        (int)layered, (int)transparent, (int)topmost);

    // 5. 检查 Lua 脚本是否加载成功（读主程序写的 effects/lua_load.log，路径基于目标 exe 目录）
    {
        char exedir[MAX_PATH];
        snprintf(exedir, MAX_PATH, "%s", exe);
        char* slash = strrchr(exedir, '\\');
        if (!slash) slash = strrchr(exedir, '/');
        if (slash) slash[1] = '\0'; else exedir[0] = '\0';
        char logpath[MAX_PATH];
        snprintf(logpath, MAX_PATH, "%seffects\\lua_load.log", exedir);
        FILE* lf = fopen(logpath, "r");
        if (!lf) {
            printf("[WARN] 未找到 lua_load.log（脚本可能未加载，回退内置特效）\n");
        } else {
            // 逐行扫描，找 loaded= 和 has_on_click=，对日志行顺序不敏感
            int loaded = -1, hasClick = -1;
            char line[256];
            while (fgets(line, sizeof(line), lf)) {
                if (strncmp(line, "loaded=", 7) == 0) loaded = atoi(line + 7);
                else if (strncmp(line, "has_on_click=", 13) == 0) hasClick = atoi(line + 13);
            }
            fclose(lf);
            int okBoth = (loaded == 1 && hasClick == 1);
            printf("%s Lua 脚本 loaded=%d has_on_click=%d%s\n",
                okBoth ? "[ok]" : "[FAIL]",
                loaded, hasClick, okBoth ? "" : " (脚本未生效)");
            if (!okBoth) fails = 1;
        }
    }

    // 6. 模拟一次鼠标点击，触发钩子（无法直接验证涟漪入队，但验证钩子不崩溃、程序仍存活）
    INPUT in[2] = {};
    in[0].type = INPUT_MOUSE;
    in[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    in[1].type = INPUT_MOUSE;
    in[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, in, sizeof(INPUT));
    Sleep(500);

    DWORD exitCode = 0;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    BOOL alive = (exitCode == STILL_ACTIVE);
    printf("%s 模拟点击后程序仍存活 (exitCode=%lu)\n", alive ? "[ok]" : "[FAIL]", exitCode);

    // 清理
    PostMessageA(hwnd, WM_CLOSE, 0, 0);
    Sleep(500);
    TerminateProcess(pi.hProcess, 0);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    if (!hwnd || !visible || !(layered && transparent && topmost) || !alive) fails = 1;
    printf("\n=== %s ===\n", fails == 0 ? "验证通过" : "验证失败");
    return fails;
}
