// 开机自启：写/删 HKCU Run 注册表项。
// 纯 Win32 注册表逻辑，独立、无耦合，从 main.cpp 抽出以控制文件大小。
#ifndef AUTOSTART_H
#define AUTOSTART_H

#include <windows.h>
#include <string>

// 设置或取消开机自启。键名固定 "ClickTheAnimation"（test_contract 会断言此键名）。
inline void setAutostart(bool on) {
    HKEY key;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    if (on) {
        wchar_t buf[MAX_PATH];
        GetModuleFileNameW(nullptr, buf, MAX_PATH);
        std::wstring cmd = L"\"" + std::wstring(buf) + L"\"";
        RegSetValueExW(key, L"ClickTheAnimation", 0, REG_SZ,
                       (const BYTE*)cmd.c_str(), (DWORD)((cmd.size() + 1) * sizeof(wchar_t)));
    } else {
        RegDeleteValueW(key, L"ClickTheAnimation");
    }
    RegCloseKey(key);
}

#endif
