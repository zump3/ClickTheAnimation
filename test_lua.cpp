// Lua 引擎内核测试：验证「加载脚本 → 触发点击 → 产出绘图命令」链路。
#include "fx_lua_engine.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <windows.h>

static int g_fail = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  [FAIL] %s\n", msg); ++g_fail; } \
    else { printf("  [ok]   %s\n", msg); } \
} while (0)

static std::string readFile(const std::string& path) {
    std::ifstream f(path);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// 列出 effects/ 下所有含 effect.lua 的子目录 id
static std::vector<std::string> listEffectPackages() {
    std::vector<std::string> ids;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(L"effects\\*", &fd);
    if (h == INVALID_HANDLE_VALUE) return ids;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        std::string id(name.begin(), name.end());
        std::string luaPath = "effects/" + id + "/effect.lua";
        DWORD attr = GetFileAttributesA(luaPath.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY))
            ids.push_back(id);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return ids;
}

int main() {
    printf("=== FxLuaEngine tests ===\n");

    FxLuaEngine eng;
    std::string err;

    // 1. 加载演示脚本
    std::string src = readFile("effects/demo/effect.lua");
    CHECK(eng.loadScript(src, err), "load demo script");
    if (!err.empty()) printf("  err: %s\n", err.c_str());

    // 2. 脚本有 on_click
    CHECK(eng.hasOnClick(), "script defines on_click");

    // 3. 触发点击，产出命令
    FxCommandBuffer buf;
    CHECK(eng.fireClick(100.0f, 200.0f, buf, err), "fire click executes script");
    if (!err.empty()) printf("  err: %s\n", err.c_str());

    // 4. 命令数量应为 1 pulse + 18 particles + 1 glow = 20
    CHECK(buf.commands.size() == 20, "produced 20 commands (1 pulse + 18 particles + 1 glow)");
    printf("  command count = %zu\n", buf.commands.size());

    // 5. 检查命令类型分布
    int pulses = 0, particles = 0, glows = 0;
    for (auto& c : buf.commands) {
        if (c.type == CmdType::Pulse) ++pulses;
        else if (c.type == CmdType::Particle) ++particles;
        else if (c.type == CmdType::Glow) ++glows;
    }
    CHECK(pulses == 1, "1 pulse command");
    CHECK(particles == 18, "18 particle commands");
    CHECK(glows == 1, "1 glow command");

    // 6. 命令携带正确坐标
    CHECK(buf.commands[0].x == 100.0f && buf.commands[0].y == 200.0f,
          "command carries click coordinates");

    // 7. 命令携带正确颜色（波纹是 150,235,255）
    bool foundPulse = false;
    for (auto& c : buf.commands) {
        if (c.type == CmdType::Pulse) {
            foundPulse = (c.r == 150 && c.g == 235 && c.b == 255);
        }
    }
    CHECK(foundPulse, "pulse color preserved (150,235,255)");

    // 8. 错误脚本应被拒绝，不崩溃
    FxLuaEngine eng2;
    std::string err2;
    bool bad = eng2.loadScript("function on_click(x,y) this is not lua !!", err2);
    CHECK(!bad, "invalid script rejected");
    CHECK(!err2.empty(), "error message provided for invalid script");

    // 9. emit_petal：樱花花瓣命令能正确产出（验证新图元绑定）
    {
        FxLuaEngine eng3;
        std::string err3;
        bool ok = eng3.loadScript(
            "function on_click(x,y) "
            "  emit_petal(x, y, 14, 1.2, 45, 5, -20, -30, 250, 180, 200, 235) "
            "end", err3);
        CHECK(ok, "load script with emit_petal");
        FxCommandBuffer buf3;
        CHECK(eng3.fireClick(50.0f, 60.0f, buf3, err3), "fire click with petal");
        CHECK(buf3.commands.size() == 1, "produced 1 petal command");
        if (!buf3.commands.empty()) {
            const FxCmd& c = buf3.commands[0];
            CHECK(c.type == CmdType::Petal, "command type is Petal");
            CHECK(c.x == 50.0f && c.y == 60.0f, "petal carries click coordinates");
            CHECK(c.size == 14.0f, "petal size preserved");
            CHECK(c.r == 250 && c.g == 180 && c.b == 200 && c.alpha == 235,
                  "petal color preserved (250,180,200,235)");
            // rot0 应已从 45° 转成弧度 ≈ 0.7854
            CHECK(c.rot0 > 0.78f && c.rot0 < 0.79f, "petal angle converted to radians");
            CHECK(c.spin == 5.0f, "petal spin preserved");
            CHECK(c.driftX == -20.0f && c.driftY == -30.0f, "petal drift preserved");
        }
    }

    // 10. emit_ring：旋转光环命令能正确产出（验证新图元绑定）
    {
        FxLuaEngine eng4;
        std::string err4;
        bool ok = eng4.loadScript(
            "function on_click(x,y) "
            "  emit_ring(x, y, 12, 60, 0.7, 0, 90, 180, 250, 200, 100, 230) "
            "end", err4);
        CHECK(ok, "load script with emit_ring");
        FxCommandBuffer buf4;
        CHECK(eng4.fireClick(30.0f, 40.0f, buf4, err4), "fire click with ring");
        CHECK(buf4.commands.size() == 1, "produced 1 ring command");
        if (!buf4.commands.empty()) {
            const FxCmd& c = buf4.commands[0];
            CHECK(c.type == CmdType::Ring, "command type is Ring");
            CHECK(c.x == 30.0f && c.y == 40.0f, "ring carries click coordinates");
            CHECK(c.radius == 12.0f && c.endRadius == 60.0f, "ring radius range preserved");
            CHECK(c.duration == 0.7f, "ring duration preserved");
            CHECK(c.arcStart == 0.0f && c.arcSweep == 90.0f, "ring arc angles preserved");
            CHECK(c.angularVel == 180.0f, "ring angular velocity preserved");
            CHECK(c.r == 250 && c.g == 200 && c.b == 100 && c.alpha == 230,
                  "ring color preserved (250,200,100,230)");
        }
    }

    // 11. 命令预算上限：脚本发射大量命令时，缓冲按 budget 截断、push 返回 false，不越界
    //     （对应「大量粒子同时运行」的引擎保护：防止脚本刷爆引擎）
    {
        FxCommandBuffer buf;
        CHECK(buf.budget == 4096, "默认命令预算 4096");
        // 逐条 push 直到超预算，验证 push 在满时返回 false 且不再增长
        int pushed = 0;
        bool allOk = true;
        FxCmd c; c.type = CmdType::Glow; c.x = 0; c.y = 0; c.size = 10; c.duration = 0.5f;
        for (int i = 0; i < buf.budget + 100; ++i) {
            if (!buf.push(c)) { allOk = false; break; }
            ++pushed;
        }
        CHECK(pushed == buf.budget, "预算内 push 满 4096 条");
        CHECK(!allOk, "超预算的 push 返回 false");
        CHECK((int)buf.commands.size() == buf.budget, "缓冲大小恰为预算上限，不越界");

        // reset 后可重新使用
        buf.reset();
        CHECK(buf.commands.empty(), "reset 清空缓冲");
        CHECK(buf.push(c), "reset 后可重新 push");
    }

    // 13. emit_text：文字命令能正确产出（验证新图元绑定，含 UTF-8 中文字符）
    {
        FxLuaEngine eng5;
        std::string err5;
        bool ok = eng5.loadScript(
            "function on_click(x,y) "
            "  emit_text(x, y, '五万', 24, 0.8, 0, 40, 120, 60, 255) "
            "end", err5);
        CHECK(ok, "load script with emit_text");
        FxCommandBuffer buf5;
        CHECK(eng5.fireClick(70.0f, 80.0f, buf5, err5), "fire click with text");
        CHECK(buf5.commands.size() == 1, "produced 1 text command");
        if (!buf5.commands.empty()) {
            const FxCmd& c = buf5.commands[0];
            CHECK(c.type == CmdType::Text, "command type is Text");
            CHECK(c.x == 70.0f && c.y == 80.0f, "text carries click coordinates");
            CHECK(c.text == "五万", "text content preserved (UTF-8)");
            CHECK(c.fontSize == 24.0f, "text font size preserved");
            CHECK(c.duration == 0.8f, "text duration preserved");
            CHECK(c.rot == 0.0f, "text rotation preserved");
            CHECK(c.r == 40 && c.g == 120 && c.b == 60 && c.alpha == 255,
                  "text color preserved (40,120,60,255)");
        }
    }

    // 12. 批量验证所有特效包：遍历 effects/ 下每个包，加载 + fireClick 确认语法正确且产出命令。
    //     （守住「新增/修改特效包不写坏 Lua」——脚本里用 math.random 直接传给 int 参数等错误会在此暴露）
    {
        auto ids = listEffectPackages();
        CHECK(!ids.empty(), "发现至少一个特效包");
        for (auto& id : ids) {
            std::string src = readFile("effects/" + id + "/effect.lua");
            if (src.empty()) { CHECK(false, ("包 " + id + " 的 effect.lua 为空或不可读").c_str()); continue; }
            FxLuaEngine pe;
            std::string perr;
            if (!pe.loadScript(src, perr)) { CHECK(false, ("包 " + id + " 语法错误: " + perr).c_str()); continue; }
            if (!pe.hasOnClick()) { CHECK(false, ("包 " + id + " 缺少 on_click").c_str()); continue; }
            FxCommandBuffer pbuf;
            if (!pe.fireClick(400.0f, 250.0f, pbuf, perr)) { CHECK(false, ("包 " + id + " fireClick 失败: " + perr).c_str()); continue; }
            CHECK(!pbuf.commands.empty(), ("包 " + id + " 产出命令").c_str());
        }
    }

    printf("\n=== %s (%d failure(s)) ===\n", g_fail == 0 ? "ALL PASSED" : "FAILED", g_fail);
    return g_fail == 0 ? 0 : 1;
}
