// 特效包系统测试：manifest 解析、包构造、目录扫描逻辑
#include "fx_package.h"
#include <cstdio>

static int g_fail = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  [FAIL] %s\n", msg); ++g_fail; } \
    else { printf("  [ok]   %s\n", msg); } \
} while (0)

int main() {
    printf("=== fx_package tests ===\n");

    // 1. jsonGetString：正常解析
    {
        std::string j = "{ \"name\": \"涟漪波纹\", \"author\": \"me\", \"version\": \"1.0\" }";
        CHECK(jsonGetString(j, "name") == "涟漪波纹", "解析 name");
        CHECK(jsonGetString(j, "author") == "me", "解析 author");
        CHECK(jsonGetString(j, "version") == "1.0", "解析 version");
        CHECK(jsonGetString(j, "description") == "", "缺失字段返回空");
    }

    // 2. jsonGetString：容错（坏 JSON 不崩，返回空）
    {
        CHECK(jsonGetString("这不是 json", "name") == "", "坏 JSON 容错");
        CHECK(jsonGetString("", "name") == "", "空文本容错");
        CHECK(jsonGetString("{ \"name\": 123 }", "name") == "", "非字符串值忽略");
    }

    // 3. parseManifest：完整解析
    {
        ManifestData m = parseManifest(
            "{ \"name\":\"金\", \"author\":\"a\", \"version\":\"2.0\", \"description\":\"desc\" }");
        CHECK(m.name == "金", "parseManifest name");
        CHECK(m.author == "a", "parseManifest author");
        CHECK(m.version == "2.0", "parseManifest version");
        CHECK(m.description == "desc", "parseManifest description");
    }

    // 4. makePackage：name 缺省回退到 id，lua 缺失则 invalid
    {
        EffectPackage p1 = makePackage("demo", "{ \"name\":\"涟漪\" }", "effects/demo/effect.lua", true);
        CHECK(p1.name == "涟漪", "name 用 manifest 值");
        CHECK(p1.id == "demo", "id 用目录名");
        CHECK(p1.valid(), "有 lua 的包 valid");

        EffectPackage p2 = makePackage("nomanifest", "", "effects/x/effect.lua", true);
        CHECK(p2.name == "nomanifest", "无 manifest 时 name 回退到 id");

        EffectPackage p3 = makePackage("nolua", "{ \"name\":\"x\" }", "effects/x/effect.lua", false);
        CHECK(!p3.valid(), "无 lua 的包 invalid");
    }

    // 5. makePackage：author/version/description 透传
    {
        EffectPackage p = makePackage("p", "{ \"author\":\"u\", \"version\":\"1.2\" }", "path", true);
        CHECK(p.author == "u", "author 透传");
        CHECK(p.version == "1.2", "version 透传");
    }

    // 6. FileStamp / shouldReload：热加载指纹比对
    {
        FileStamp empty;                       // 默认 invalid
        CHECK(!empty.valid, "默认 FileStamp 无效");

        FileStamp a; a.mtime = 100; a.size = 10; a.valid = true;
        FileStamp same; same.mtime = 100; same.size = 10; same.valid = true;
        FileStamp changedMtime; changedMtime.mtime = 200; changedMtime.size = 10; changedMtime.valid = true;
        FileStamp changedSize; changedSize.mtime = 100; changedSize.size = 20; changedSize.valid = true;
        FileStamp invalid;                    // 文件被删/读不到

        CHECK(a == same, "相同指纹相等");
        CHECK(a != changedMtime, "mtime 不同则不相等");
        CHECK(a != changedSize, "size 不同则不相等");

        CHECK(shouldReload(empty, a) == true, "旧指纹无效(首次) → 需要重载/记录");
        CHECK(shouldReload(a, same) == false, "指纹未变 → 不重载");
        CHECK(shouldReload(a, changedMtime) == true, "mtime 变 → 重载");
        CHECK(shouldReload(a, changedSize) == true, "size 变 → 重载");
        CHECK(shouldReload(a, invalid) == true, "脚本被删 → 重载(让调用方感知)");
    }

    printf("\n=== %s (%d failure(s)) ===\n", g_fail == 0 ? "ALL PASSED" : "FAILED", g_fail);
    return g_fail;
}
