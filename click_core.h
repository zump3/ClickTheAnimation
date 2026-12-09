// ClickTheAnimation 核心逻辑（纯逻辑层，供 main.cpp 和测试共用）
// 职责：配置载体 + 托盘菜单命令映射，不含任何 Win32/GDI+ 依赖，可独立单测。
//
// 注意：本项目特效来源是 Lua 特效包（effects/<id>/effect.lua），不再有内置特效。
// 本文件只保留 config.ini 的配置载体与托盘菜单命令 ID，其余逻辑都在 Lua 引擎/渲染层。
#ifndef CLICK_CORE_H
#define CLICK_CORE_H

// ---------------------------------------------------------------------------
// 配置（config.ini 的载体，与 exe 同目录）
// 说明：特效选择走 g_activePackageId（见 app_state.h），此处只保留全局开关。
// ---------------------------------------------------------------------------
struct Config {
    bool autostart = false;   // 开机自启
};

// ---------------------------------------------------------------------------
// 托盘菜单命令 ID
// ---------------------------------------------------------------------------
enum {
    CMD_TOGGLE      = 1001,
    CMD_AUTOSTART   = 1002,
    CMD_EXIT        = 1003,
    CMD_RELOAD      = 1004,   // 重新加载特效（重新扫描 effects/ 并重载当前包）
    CMD_PAUSE       = 1005,   // 暂停/继续特效
};

// 处理一个菜单命令，返回动作：0=无操作,1=切换开关,2=切换自启,3=退出
inline int applyCommand(Config& cfg, bool& enabled, int id) {
    if (id == CMD_TOGGLE) { enabled = !enabled; return 1; }
    if (id == CMD_AUTOSTART) { cfg.autostart = !cfg.autostart; return 2; }
    if (id == CMD_EXIT) return 3;
    return 0;
}

#endif
