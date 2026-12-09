// Lua 特效引擎内核：嵌入 Lua + sol2，暴露 emit_* 命令原语给脚本。
// 脚本定义 on_click(x, y) 回调，引擎在点击时调用它，收集命令到 FxCommandBuffer。
#ifndef FX_LUA_ENGINE_H
#define FX_LUA_ENGINE_H

#include "fx_cmds.h"
#include <string>

// 使用 C++ 编译的 Lua（配合 build.sh 里 g++ -x c++ 编译 Lua 源码）
#define SOL_USE_CXX_LUA 1
#define SOL_ALL_SAFETIES_ON 1
#include <sol/sol.hpp>

class FxLuaEngine {
public:
    FxLuaEngine();
    ~FxLuaEngine();

    // 加载一个特效脚本（返回 false 表示失败，err 填错误信息）
    bool loadScript(const std::string& luaSource, std::string& err);

    // 检查脚本是否定义了 on_click
    bool hasOnClick() const;

    // 触发点击：调用脚本 on_click(x, y)，命令写入 buf。
    // 返回 false 表示脚本执行出错（err 填错误信息）。
    bool fireClick(float x, float y, FxCommandBuffer& buf, std::string& err);

    // 释放当前脚本状态
    void reset();

private:
    sol::state lua;
};

#endif
