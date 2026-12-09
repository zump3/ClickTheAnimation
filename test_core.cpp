// ClickTheAnimation 核心逻辑测试
// 只测「用户感受得到的行为」：托盘菜单命令（切换开关/自启/退出）正确更新状态。
#include "click_core.h"
#include <cstdio>

static int g_fail = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  [FAIL] %s\n", msg); ++g_fail; } \
    else { printf("  [ok]   %s\n", msg); } \
} while (0)

int main() {
    printf("=== ClickTheAnimation core tests ===\n");

    // 1. applyCommand：托盘菜单命令应正确更新状态（这是用户点菜单时的可感知行为）
    {
        Config c; bool en = true;
        // 切换开关
        CHECK(applyCommand(c, en, CMD_TOGGLE) == 1, "toggle command recognized");
        CHECK(en == false, "enabled toggled off");
        // 切换自启
        CHECK(applyCommand(c, en, CMD_AUTOSTART) == 2, "autostart command recognized");
        CHECK(c.autostart == true, "autostart toggled on");
        // 退出
        CHECK(applyCommand(c, en, CMD_EXIT) == 3, "exit command recognized");
        // 非法 id 不应改变状态
        Config c2 = c; bool en2 = en;
        CHECK(applyCommand(c2, en2, 9999) == 0, "unknown command ignored");
        CHECK(c2.autostart == c.autostart && en2 == en, "unknown command leaves state unchanged");
    }

    // 2. Config 默认值：autostart 默认关闭
    {
        Config def;
        CHECK(def.autostart == false, "autostart defaults to off");
    }

    printf("\n=== %s (%d failure(s)) ===\n", g_fail == 0 ? "ALL PASSED" : "FAILED", g_fail);
    return g_fail == 0 ? 0 : 1;
}
