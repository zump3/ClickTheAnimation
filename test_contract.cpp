// 源码结构契约测试（test_contract）
// 守住 AGENTS.md 里「代码约定、无自动检查」的关键行为，防止后续改动悄悄破坏。
// 这些行为本质是代码结构约定，无法靠运行期安全断言（真写注册表/真弹托盘菜单有副作用），
// 因此改用「读源码文本 + 编译期枚举」双重校验，把约定固化成可回归的测试。
#include "click_core.h"
#include <cstdio>
#include <cstring>
#include <string>

static int g_fail = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  [FAIL] %s\n", msg); ++g_fail; } \
    else { printf("  [ok]   %s\n", msg); } \
} while (0)

// 读整个文件到 string，失败返回空。
static std::string readFile(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return "";
    std::string s;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n);
    fclose(f);
    return s;
}

// 统计子串出现次数。
static int countOccur(const std::string& s, const std::string& sub) {
    int c = 0;
    size_t pos = 0;
    while ((pos = s.find(sub, pos)) != std::string::npos) { ++c; pos += sub.size(); }
    return c;
}

int main(int argc, char** argv) {
    printf("=== ClickTheAnimation contract tests ===\n");

    // 源码路径：默认相对当前工作目录（项目根目录），可用 argv[1] 覆盖。
    std::string mainCpp = (argc > 1 ? argv[1] : "main.cpp");

    std::string src = readFile(mainCpp.c_str());
    CHECK(!src.empty(), "能读到 main.cpp 源码");

    // 拆分后，渲染层在 render.h、配置读写与自启在 config_io.h / autostart.h。
    // 分层窗口约定（UpdateLayeredWindow）在 render.h，这里一并读取检查。
    // 从 main.cpp 路径推导同目录下的 render.h / config_io.h / autostart.h。
    std::string dir;
    {
        size_t slash = mainCpp.find_last_of("\\/");
        dir = (slash == std::string::npos) ? "" : mainCpp.substr(0, slash + 1);
    }
    std::string renderH = readFile((dir + "render.h").c_str());
    std::string configIoH = readFile((dir + "config_io.h").c_str());
    std::string autostartH = readFile((dir + "autostart.h").c_str());
    CHECK(!renderH.empty(), "能读到 render.h 源码（拆分后渲染层所在文件）");
    CHECK(!autostartH.empty(), "能读到 autostart.h 源码（拆分后自启逻辑所在文件）");

    // ------------------------------------------------------------------
    // 1. 托盘菜单只保留「暂停/继续」+「退出」两项（AGENTS.md 关键约束）
    //    依据：ShowTrayMenu 里只应出现两次 AppendMenuW：CMD_PAUSE 和 CMD_EXIT。
    // ------------------------------------------------------------------
    {
        int appendCount = countOccur(src, "AppendMenuW");
        CHECK(appendCount == 2, "托盘菜单只调用两次 AppendMenuW（暂停/继续 + 退出）");

        // 两项分别是 CMD_PAUSE（暂停/继续）和 CMD_EXIT（退出）
        size_t posPause = src.find("CMD_PAUSE");
        size_t posExit = src.find("CMD_EXIT");
        CHECK(posPause != std::string::npos, "托盘菜单含 CMD_PAUSE（暂停/继续）项");
        CHECK(posExit != std::string::npos, "托盘菜单含 CMD_EXIT（退出）项");
        // 退出项文案是「退出」
        std::string exitLine = src.substr(posExit, src.find('\n', posExit) - posExit);
        CHECK(exitLine.find("退出") != std::string::npos, "退出项文案是「退出」");
    }

    // ------------------------------------------------------------------
    // 2. 托盘菜单绝不使用 TPM_RETURNCMD（本项目踩过的坑）
    // ------------------------------------------------------------------
    {
        CHECK(src.find("TPM_RETURNCMD") == std::string::npos, "托盘菜单未使用 TPM_RETURNCMD");
        // 同时确认用了 TPM_NONOTIFY / TPM_RIGHTBUTTON 这类正确风格
        CHECK(src.find("TPM_") != std::string::npos, "TrackPopupMenu 使用了 TPM_ 标志");
    }

    // ------------------------------------------------------------------
    // 3. 开机自启注册表键名固定为 ClickTheAnimation，写入 HKCU\...\Run
    //    （逻辑已拆分到 autostart.h，检查该文件）
    // ------------------------------------------------------------------
    {
        CHECK(autostartH.find("RegSetValueExW") != std::string::npos, "自启用 RegSetValueExW 写入");
        CHECK(autostartH.find("RegDeleteValueW") != std::string::npos, "关闭自启用 RegDeleteValueW 删除");
        CHECK(autostartH.find("Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Run") != std::string::npos
              || autostartH.find("CurrentVersion\\Run") != std::string::npos
              || autostartH.find("CurrentVersion\\\\Run") != std::string::npos,
              "自启写入 HKCU\\...\\CurrentVersion\\Run");
        CHECK(autostartH.find("L\"ClickTheAnimation\"") != std::string::npos, "注册表值名固定为 ClickTheAnimation");
    }

    // ------------------------------------------------------------------
    // 4. 特效窗口创建后必须 ShowWindow(SW_SHOWNA)（本项目最大的坑）
    // ------------------------------------------------------------------
    {
        CHECK(src.find("ShowWindow") != std::string::npos, "创建窗口后调用 ShowWindow");
        CHECK(src.find("SW_SHOWNA") != std::string::npos, "使用 SW_SHOWNA 显示（不抢焦点）");
    }

    // ------------------------------------------------------------------
    // 5. 分层窗口只用 UpdateLayeredWindow，绝不调用 SetLayeredWindowAttributes
    //    （渲染层已拆分到 render.h，检查 main.cpp + render.h 的合并内容）
    // ------------------------------------------------------------------
    {
        std::string render = src + "\n" + renderH;
        CHECK(render.find("UpdateLayeredWindow") != std::string::npos, "使用 UpdateLayeredWindow 渲染");
        CHECK(render.find("SetLayeredWindowAttributes") == std::string::npos,
              "未调用 SetLayeredWindowAttributes（会破坏 per-pixel alpha）");
    }

    // ------------------------------------------------------------------
    // 6. 不 using namespace Gdiplus（避免与 click_core 的 Config 冲突）
    //    注意：源码注释里可能提到这个词（用于说明「不要用」），需排除注释行，
    //    只匹配真实可执行代码（行首非空白、非 // 的 using namespace 声明）。
    //    拆分后 main.cpp 和 render.h 都不得 using namespace Gdiplus。
    // ------------------------------------------------------------------
    {
        std::string all = src + "\n" + renderH;
        bool hasUsingNamespaceGdiplus = false;
        size_t pos = 0;
        const std::string needle = "using namespace Gdiplus";
        while ((pos = all.find(needle, pos)) != std::string::npos) {
            size_t lineStart = all.rfind('\n', pos);
            lineStart = (lineStart == std::string::npos) ? 0 : lineStart + 1;
            std::string prefix = all.substr(lineStart, pos - lineStart);
            if (prefix.find("//") == std::string::npos) {
                hasUsingNamespaceGdiplus = true;
                break;
            }
            pos += needle.size();
        }
        CHECK(!hasUsingNamespaceGdiplus, "无真实可执行的 using namespace Gdiplus（仅注释提及不算）");
        CHECK(all.find("namespace GDIP") != std::string::npos || all.find("GDIP::") != std::string::npos,
              "GDI+ 通过 GDIP 命名空间别名使用");
    }

    // ------------------------------------------------------------------
    // 7. 菜单命令枚举值稳定（保证 main 与测试共用的 applyCommand 契约一致）
    // ------------------------------------------------------------------
    {
        CHECK(CMD_TOGGLE == 1001, "CMD_TOGGLE 枚举值稳定");
        CHECK(CMD_AUTOSTART == 1002, "CMD_AUTOSTART 枚举值稳定");
        CHECK(CMD_EXIT == 1003, "CMD_EXIT 枚举值稳定");
        CHECK(CMD_RELOAD == 1004, "CMD_RELOAD 枚举值稳定");
        CHECK(CMD_PAUSE == 1005, "CMD_PAUSE 枚举值稳定");
    }

    // ------------------------------------------------------------------
    // 8. Config 只保留全局开关（内置特效字段已移除，避免误导）
    // ------------------------------------------------------------------
    {
        Config def;
        CHECK(def.autostart == false, "autostart 默认关闭");
        CHECK(sizeof(Config) == sizeof(bool), "Config 只含一个 bool 字段（内置特效字段已清除）");
    }

    printf("\n=== %s (%d failure(s)) ===\n", g_fail == 0 ? "ALL PASSED" : "FAILED", g_fail);
    return g_fail;
}
