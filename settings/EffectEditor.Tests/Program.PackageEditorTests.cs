// PackageEditor 逻辑测试：列包、读/写 effect.lua、读显示名。
// 由 Program.Main() 调用 RunPackageEditorTests() 执行。
using System;
using System.IO;
using System.Text;

namespace EffectEditor.Tests
{
    internal static partial class Program
    {
        static void RunPackageEditorTests()
        {
            Console.WriteLine();
            Console.WriteLine("--- PackageEditor 编辑源码测试 ---");

            string tmp = Path.Combine(Path.GetTempPath(), "fxpkg-edit-test-" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(tmp);
            try
            {
                string effectsDir = Path.Combine(tmp, "effects");
                Directory.CreateDirectory(effectsDir);

                // 造两个包：一个正常、一个缺 effect.lua（不应被列出）
                string pkgA = Path.Combine(effectsDir, "alpha");
                Directory.CreateDirectory(pkgA);
                File.WriteAllText(Path.Combine(pkgA, "manifest.json"), "{ \"name\": \"甲包\" }", new UTF8Encoding(false));
                File.WriteAllText(Path.Combine(pkgA, "effect.lua"), "function on_click(x,y) end", new UTF8Encoding(false));

                string pkgB = Path.Combine(effectsDir, "beta");
                Directory.CreateDirectory(pkgB);
                File.WriteAllText(Path.Combine(pkgB, "manifest.json"), "{ \"name\": \"乙包\" }", new UTF8Encoding(false));
                File.WriteAllText(Path.Combine(pkgB, "effect.lua"), "function on_click(x,y) emit_glow(x,y,10,0.3,1,2,3,200) end", new UTF8Encoding(false));

                string pkgBad = Path.Combine(effectsDir, "broken");
                Directory.CreateDirectory(pkgBad);
                File.WriteAllText(Path.Combine(pkgBad, "manifest.json"), "{}", new UTF8Encoding(false));   // 缺 effect.lua

                // 1. 列出包：只应出现 alpha、beta，不含 broken
                {
                    var ids = PackageEditor.ListPackages(effectsDir);
                    Check(ids.Count == 2, $"列出 2 个有效包（实际 {ids.Count}）");
                    Check(ids.Contains("alpha"), "列出含 alpha");
                    Check(ids.Contains("beta"), "列出含 beta");
                    Check(!ids.Contains("broken"), "缺 effect.lua 的包不被列出");
                }

                // 2. 读 effect.lua
                {
                    string lua = PackageEditor.ReadLua(effectsDir, "beta");
                    Check(lua != null && lua.Contains("emit_glow"), "读 beta 的 effect.lua 成功");
                    Check(PackageEditor.ReadLua(effectsDir, "nonexist") == null, "不存在的包返回 null");
                    Check(PackageEditor.ReadLua(effectsDir, "../evil") == null, "非法 id 返回 null");
                }

                // 3. 写回 effect.lua（含中文/随机，验证 UTF-8 无 BOM 往返）
                {
                    string newLua = "function on_click(x,y)\n  for i=1,4 do\n    emit_petal(x,y,10,1.2,math.random()*360,6,0,-30,255,200,220,235)\n  end\nend\n";
                    bool ok = PackageEditor.WriteLua(effectsDir, "alpha", newLua);
                    Check(ok, "写回 alpha 的 effect.lua 成功");

                    string back = File.ReadAllText(Path.Combine(pkgA, "effect.lua"), new UTF8Encoding(false));
                    Check(back == newLua, "写回内容一致（含中文随机）");

                    // 确认无 BOM
                    byte[] raw = File.ReadAllBytes(Path.Combine(pkgA, "effect.lua"));
                    Check(!(raw.Length >= 3 && raw[0] == 0xEF && raw[1] == 0xBB && raw[2] == 0xBF), "写回无 UTF-8 BOM");
                }

                // 4. 写回：非法 id / 不存在的包 → false
                {
                    Check(!PackageEditor.WriteLua(effectsDir, "../evil", "x"), "非法 id 写回失败");
                    Check(!PackageEditor.WriteLua(effectsDir, "ghost", "x"), "不存在的包写回失败");
                }

                // 5. 读显示名
                {
                    Check(PackageEditor.ReadDisplayName(effectsDir, "alpha") == "甲包", "读 alpha 显示名");
                    Check(PackageEditor.ReadDisplayName(effectsDir, "broken") == "broken", "缺 name 字段回退包 id");
                }
            }
            finally
            {
                try { Directory.Delete(tmp, true); } catch { }
            }
        }
    }
}
