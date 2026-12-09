#include "fx_lua_engine.h"

FxLuaEngine::FxLuaEngine() {
    lua.open_libraries(sol::lib::base, sol::lib::math, sol::lib::string, sol::lib::table);
}

FxLuaEngine::~FxLuaEngine() = default;

bool FxLuaEngine::loadScript(const std::string& luaSource, std::string& err) {
    // 重建状态，清空上次脚本的全局定义
    lua = sol::state();
    lua.open_libraries(sol::lib::base, sol::lib::math, sol::lib::string, sol::lib::table);

    // 用 protected_function 安全执行脚本
    auto result = lua.safe_script(luaSource, sol::script_pass_on_error);
    if (!result.valid()) {
        sol::error e = result;
        err = e.what();
        return false;
    }
    return true;
}

bool FxLuaEngine::hasOnClick() const {
    sol::state& s = const_cast<sol::state&>(lua);
    sol::object fn = s["on_click"];
    return fn.is<sol::protected_function>();
}

bool FxLuaEngine::fireClick(float x, float y, FxCommandBuffer& buf, std::string& err) {
    sol::protected_function fn = lua["on_click"];
    if (!fn.valid()) {
        err = "script has no on_click function";
        return false;
    }

    // 把 emit_* 绑定到当前缓冲区
    FxCommandBuffer* pbuf = &buf;
    lua["emit_pulse"] = [pbuf](float x, float y, float r0, float r1, float dur,
                               int r, int g, int b, int a) {
        pbuf->pushPulse(x, y, r0, r1, dur, r, g, b, a);
    };
    lua["emit_particle"] = [pbuf](float x, float y, float angle, float speed,
                                  float gravity, float size, int r, int g, int b, int a) {
        pbuf->pushParticle(x, y, angle, speed, gravity, size, r, g, b, a);
    };
    lua["emit_trail"] = [pbuf](float x, float y, float len, float dur,
                               int r, int g, int b, int a) {
        pbuf->pushTrail(x, y, len, dur, r, g, b, a);
    };
    lua["emit_glow"] = [pbuf](float x, float y, float size, float dur,
                              int r, int g, int b, int a) {
        pbuf->pushGlow(x, y, size, dur, r, g, b, a);
    };
    lua["emit_petal"] = [pbuf](float x, float y, float size, float dur,
                               float angle, float spin, float driftX, float driftY,
                               int r, int g, int b, int a) {
        pbuf->pushPetal(x, y, size, dur, angle, spin, driftX, driftY, r, g, b, a);
    };
    lua["emit_ring"] = [pbuf](float x, float y, float r0, float r1, float dur,
                              float arcStart, float arcSweep, float angularVel,
                              int r, int g, int b, int a) {
        pbuf->pushRing(x, y, r0, r1, dur, arcStart, arcSweep, angularVel, r, g, b, a);
    };
    lua["emit_text"] = [pbuf](float x, float y, const std::string& s, float fontSize, float dur,
                              float rotDeg, int r, int g, int b, int a) {
        pbuf->pushText(x, y, s, fontSize, dur, rotDeg, r, g, b, a);
    };

    auto result = fn(x, y);
    if (!result.valid()) {
        sol::error e = result;
        err = e.what();
        return false;
    }
    return true;
}

void FxLuaEngine::reset() {
    lua = sol::state();
    lua.open_libraries(sol::lib::base, sol::lib::math, sol::lib::string, sol::lib::table);
}
