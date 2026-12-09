// 配置读写 + 文件工具函数（inline，供 main.cpp include）
// 依赖 app_state.h 的全局状态（g_config/g_enabled/g_paused/g_activePackageId）。
#ifndef CONFIG_IO_H
#define CONFIG_IO_H

#include <windows.h>
#include <cstdio>
#include <string>

#include "app_state.h"

// UTF-8 <-> 宽字符转换（用于包路径/名称，早于 config 读写使用）
inline std::string wstringToUtf8(const std::wstring& ws) {
    if (ws.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), &s[0], n, nullptr, nullptr);
    return s;
}

inline std::wstring utf8ToWstring(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring ws(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &ws[0], n);
    return ws;
}

// ---------------------------------------------------------------------------
// 配置持久化（config.ini 与 exe 同目录）
// ---------------------------------------------------------------------------
inline std::wstring configPath() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p = buf;
    size_t pos = p.find_last_of(L"\\/");
    if (pos != std::wstring::npos) p = p.substr(0, pos + 1);
    return p + L"config.ini";
}

// 把自定义颜色分量限制在 [0,255]
inline void loadConfig() {
    FILE* f = _wfopen(configPath().c_str(), L"rb");   // 二进制模式，避免文本模式对 UTF-8/CRLF 的干扰
    if (!f) return;
    int a = 0, en = 1, pz = 0;
    char pkg[256] = "";
    // 注意：不用 fwscanf 的 %ls（MinGW g++ 8.1 下读宽字符串会段错误），
    // 改用窄字符 fscanf 读入 char 数组，再转 UTF-8。
    // 旧 config.ini 里已废弃的内置特效字段（effect/color/size/... 等）会因 fscanf
    // 无法匹配 autostart= 前缀而提前返回，字段保持默认值，实现向后兼容。
    fscanf(f, "autostart=%d\nenabled=%d\npackage=%255s\npaused=%d\n",
        &a, &en, pkg, &pz);
    fclose(f);
    g_config.autostart = (a != 0);
    g_enabled = (en != 0);
    g_paused = (pz != 0);
    g_activePackageId = pkg;   // pkg 已是 UTF-8 窄字符串，直接赋值
}

inline void saveConfig() {
    FILE* f = _wfopen(configPath().c_str(), L"wb");   // 二进制模式
    if (!f) return;
    fprintf(f, "autostart=%d\nenabled=%d\npackage=%s\npaused=%d\n",
        g_config.autostart ? 1 : 0, g_enabled ? 1 : 0,
        g_activePackageId.c_str(), g_paused ? 1 : 0);   // g_activePackageId 已是 UTF-8 窄字符串
    fclose(f);
}

// ---------------------------------------------------------------------------
// Lua 特效脚本加载：读取 exe 同目录 effects/ 下的脚本，交给引擎
// ---------------------------------------------------------------------------
inline std::wstring effectsDir() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p = buf;
    size_t pos = p.find_last_of(L"\\/");
    if (pos != std::wstring::npos) p = p.substr(0, pos + 1);
    return p + L"effects\\";
}

inline std::string readFileUtf8(const std::wstring& path) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return "";
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0) { fclose(f); return ""; }
    std::string data(sz, '\0');
    fread(&data[0], 1, sz, f);
    fclose(f);
    return data;
}

// 读取文件指纹（修改时间 + 大小），供热加载检测脚本是否被改动
inline FileStamp statFile(const std::wstring& path) {
    FileStamp st;
    WIN32_FILE_ATTRIBUTE_DATA attr;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attr)) {
        st.valid = false;
        return st;
    }
    if (attr.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        st.valid = false;
        return st;
    }
    // 修改时间合并成 100ns 刻度（FILETIME 为 64 位），大小用高低双字合成
    ULARGE_INTEGER mt;
    mt.LowPart  = attr.ftLastWriteTime.dwLowDateTime;
    mt.HighPart = attr.ftLastWriteTime.dwHighDateTime;
    ULARGE_INTEGER sz;
    sz.LowPart  = attr.nFileSizeLow;
    sz.HighPart = attr.nFileSizeHigh;
    st.mtime = (long long)mt.QuadPart;
    st.size  = (long long)sz.QuadPart;
    st.valid = true;
    return st;
}

#endif
