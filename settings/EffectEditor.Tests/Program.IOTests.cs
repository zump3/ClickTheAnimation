// FxImporter / FxExporter / ConfigIo 测试：导入解压、导出打包、配置读写。
// 由 Program.Main() 调用 RunIoTests() 执行。
using System;
using System.IO;
using System.IO.Compression;
using System.Text;

namespace EffectEditor.Tests
{
    internal static partial class Program
    {
        static void RunIoTests()
        {
            // ========== FxImporter 导入测试 ==========
            Console.WriteLine();
            Console.WriteLine("--- FxImporter 导入测试 ---");

            // 10. 路径安全校验
            {
                Check(FxImporter.IsSafeEntryPath("mypkg/manifest.json"), "正常相对路径安全");
                Check(FxImporter.IsSafeEntryPath("mypkg/assets/icon.png"), "子目录路径安全");
                Check(!FxImporter.IsSafeEntryPath("../evil.txt"), ".. 路径穿越拒绝");
                Check(!FxImporter.IsSafeEntryPath("mypkg/../../evil.txt"), "中间 .. 穿越拒绝");
                Check(!FxImporter.IsSafeEntryPath("/abs/path.txt"), "绝对路径拒绝");
                Check(!FxImporter.IsSafeEntryPath("C:/evil.txt"), "盘符路径拒绝");
                Check(!FxImporter.IsSafeEntryPath(""), "空路径拒绝");
            }

            // 11. 提取顶层目录名（包 id）
            {
                Check(FxImporter.ExtractPackageId(new[] { "mypkg/manifest.json", "mypkg/effect.lua" }) == "mypkg",
                    "提取顶层目录名");
                Check(FxImporter.ExtractPackageId(new[] { "mypkg\\effect.lua" }) == "mypkg",
                    "反斜杠也能提取");
                Check(FxImporter.ExtractPackageId(new[] { "manifest.json" }) == "manifest.json",
                    "平铺文件（无目录）返回文件名本身");
                Check(FxImporter.ExtractPackageId(Array.Empty<string>()) == "",
                    "空条目返回空");
            }

            // 12. 实际导入：造一个合法 .fxp 并导入到临时目录
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fximport-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string fxp = Path.Combine(tmp, "mypkg.fxp");
                    using (var zip = ZipFile.Open(fxp, ZipArchiveMode.Create))
                    {
                        var m = zip.CreateEntry("mypkg/manifest.json");
                        using (var w = new StreamWriter(m.Open(), new UTF8Encoding(false)))
                            w.Write("{ \"name\": \"导入测试\" }");
                        var l = zip.CreateEntry("mypkg/effect.lua");
                        using (var w = new StreamWriter(l.Open(), new UTF8Encoding(false)))
                            w.Write("function on_click(x,y) end");
                    }

                    string effectsDir = Path.Combine(tmp, "effects");
                    Directory.CreateDirectory(effectsDir);

                    var r = FxImporter.Import(fxp, effectsDir);
                    Check(r.Status == ImportStatus.Ok, "合法包导入成功");
                    Check(r.PackageId == "mypkg", "导入后包 id 正确");
                    Check(File.Exists(Path.Combine(effectsDir, "mypkg", "manifest.json")), "manifest 落盘");
                    Check(File.Exists(Path.Combine(effectsDir, "mypkg", "effect.lua")), "effect.lua 落盘");

                    // 再次导入同一包 → AlreadyExists
                    var r2 = FxImporter.Import(fxp, effectsDir);
                    Check(r2.Status == ImportStatus.AlreadyExists, "重复导入 → AlreadyExists");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 13. 导入缺 effect.lua 的包 → MissingLua
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fximport-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string fxp = Path.Combine(tmp, "bad.fxp");
                    using (var zip = ZipFile.Open(fxp, ZipArchiveMode.Create))
                    {
                        var m = zip.CreateEntry("bad/manifest.json");
                        using (var w = new StreamWriter(m.Open(), new UTF8Encoding(false)))
                            w.Write("{ \"name\": \"缺lua\" }");
                    }
                    var r = FxImporter.Import(fxp, Path.Combine(tmp, "effects"));
                    Check(r.Status == ImportStatus.MissingLua, "缺 effect.lua → MissingLua");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 14. 路径穿越的 zip → UnsafePath（不落盘）
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fximport-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string fxp = Path.Combine(tmp, "evil.fxp");
                    using (var zip = ZipFile.Open(fxp, ZipArchiveMode.Create))
                    {
                        var e = zip.CreateEntry("../escape.txt");
                        using (var w = new StreamWriter(e.Open(), new UTF8Encoding(false)))
                            w.Write("boom");
                    }
                    var r = FxImporter.Import(fxp, Path.Combine(tmp, "effects"));
                    Check(r.Status == ImportStatus.UnsafePath, "路径穿越 → UnsafePath");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // ========== FxExporter 导出测试 ==========
            Console.WriteLine();
            Console.WriteLine("--- FxExporter 导出测试 ---");

            // 15. 导出：正常包导出成 .fxp
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fxexport-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string pkgDir = Path.Combine(tmp, "demo");
                    Directory.CreateDirectory(pkgDir);
                    File.WriteAllText(Path.Combine(pkgDir, "manifest.json"), "{ \"name\": \"演示\" }", new UTF8Encoding(false));
                    File.WriteAllText(Path.Combine(pkgDir, "effect.lua"), "function on_click(x,y) end", new UTF8Encoding(false));
                    // 加一个 assets 子目录文件，验证子目录也打包
                    Directory.CreateDirectory(Path.Combine(pkgDir, "assets"));
                    File.WriteAllText(Path.Combine(pkgDir, "assets", "tex.txt"), "data", new UTF8Encoding(false));

                    string outFxP = Path.Combine(tmp, "demo.fxp");
                    var r = FxExporter.Export(pkgDir, outFxP);
                    Check(r.Status == ExportStatus.Ok, "正常包导出成功");
                    Check(r.PackageId == "demo", "导出包 id 正确");
                    Check(File.Exists(outFxP), ".fxp 文件已生成");

                    // 验证 .fxp 内结构：顶层目录 + manifest + effect.lua + assets
                    using (var zip = ZipFile.OpenRead(outFxP))
                    {
                        var names = new System.Collections.Generic.HashSet<string>();
                        foreach (var e in zip.Entries) names.Add(e.FullName);
                        Check(names.Contains("demo/manifest.json"), "zip 含 demo/manifest.json");
                        Check(names.Contains("demo/effect.lua"), "zip 含 demo/effect.lua");
                        Check(names.Contains("demo/assets/tex.txt"), "zip 含子目录 assets/tex.txt");
                    }
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 16. 导出：目录不存在 → NotFound
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fxexport-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    var r = FxExporter.Export(Path.Combine(tmp, "nope"), Path.Combine(tmp, "x.fxp"));
                    Check(r.Status == ExportStatus.NotFound, "目录不存在 → NotFound");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 17. 导出：缺 effect.lua → MissingLua
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fxexport-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string pkgDir = Path.Combine(tmp, "bad");
                    Directory.CreateDirectory(pkgDir);
                    File.WriteAllText(Path.Combine(pkgDir, "manifest.json"), "{}", new UTF8Encoding(false));
                    var r = FxExporter.Export(pkgDir, Path.Combine(tmp, "bad.fxp"));
                    Check(r.Status == ExportStatus.MissingLua, "缺 effect.lua → MissingLua");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 18. round-trip：导出后再导入，应成功且内容一致
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fxround-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string pkgDir = Path.Combine(tmp, "round");
                    Directory.CreateDirectory(pkgDir);
                    string manifest = "{ \"name\": \"往返\" }";
                    string lua = "function on_click(x,y) emit_glow(x,y,10,0.3,1,2,3,200) end";
                    File.WriteAllText(Path.Combine(pkgDir, "manifest.json"), manifest, new UTF8Encoding(false));
                    File.WriteAllText(Path.Combine(pkgDir, "effect.lua"), lua, new UTF8Encoding(false));

                    string outFxP = Path.Combine(tmp, "round.fxp");
                    var exp = FxExporter.Export(pkgDir, outFxP);
                    Check(exp.Status == ExportStatus.Ok, "round-trip 导出成功");

                    string effectsDir = Path.Combine(tmp, "effects");
                    Directory.CreateDirectory(effectsDir);
                    var imp = FxImporter.Import(outFxP, effectsDir);
                    Check(imp.Status == ImportStatus.Ok, "round-trip 导入成功");
                    Check(imp.PackageId == "round", "round-trip 包 id 一致");
                    Check(File.ReadAllText(Path.Combine(effectsDir, "round", "effect.lua"), new UTF8Encoding(false)) == lua,
                        "round-trip effect.lua 内容一致");
                    Check(File.ReadAllText(Path.Combine(effectsDir, "round", "manifest.json"), new UTF8Encoding(false)) == manifest,
                        "round-trip manifest.json 内容一致");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 19. round-trip 覆盖子目录 assets/（含二进制内容一致）
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fxround2-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string pkgDir = Path.Combine(tmp, "rich");
                    Directory.CreateDirectory(pkgDir);
                    File.WriteAllText(Path.Combine(pkgDir, "manifest.json"), "{ \"name\": \"富包\" }", new UTF8Encoding(false));
                    File.WriteAllText(Path.Combine(pkgDir, "effect.lua"), "function on_click(x,y) end", new UTF8Encoding(false));
                    // 子目录 + 二进制内容（非文本）
                    string assetsDir = Path.Combine(pkgDir, "assets");
                    Directory.CreateDirectory(assetsDir);
                    byte[] bin = new byte[] { 0x00, 0x01, 0x7F, 0xFF, 0x0D, 0x0A, 0x89, 0x50, 0x4E, 0x47 };
                    File.WriteAllBytes(Path.Combine(assetsDir, "tex.bin"), bin);
                    File.WriteAllText(Path.Combine(assetsDir, "note.txt"), "hello 世界", new UTF8Encoding(false));

                    string outFxP = Path.Combine(tmp, "rich.fxp");
                    var exp = FxExporter.Export(pkgDir, outFxP);
                    Check(exp.Status == ExportStatus.Ok, "富包导出成功");

                    string effectsDir = Path.Combine(tmp, "effects");
                    Directory.CreateDirectory(effectsDir);
                    var imp = FxImporter.Import(outFxP, effectsDir);
                    Check(imp.Status == ImportStatus.Ok, "富包导入成功");

                    string destAssets = Path.Combine(effectsDir, "rich", "assets");
                    Check(File.Exists(Path.Combine(destAssets, "tex.bin")), "子目录二进制文件落盘");
                    Check(File.Exists(Path.Combine(destAssets, "note.txt")), "子目录文本文件落盘");

                    byte[] binBack = File.ReadAllBytes(Path.Combine(destAssets, "tex.bin"));
                    bool binEq = binBack.Length == bin.Length;
                    for (int i = 0; binEq && i < bin.Length; i++) binEq = binBack[i] == bin[i];
                    Check(binEq, "二进制内容逐字节一致");

                    Check(File.ReadAllText(Path.Combine(destAssets, "note.txt"), new UTF8Encoding(false)) == "hello 世界",
                        "子目录文本内容一致（含中文）");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 20. 反向闭环：从 .fxp 出发，导入→导出→再导入，结构/内容稳定
            {
                string tmp = Path.Combine(Path.GetTempPath(), "fxround3-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    // 先造一个 .fxp
                    string fxp1 = Path.Combine(tmp, "seed.fxp");
                    using (var zip = ZipFile.Open(fxp1, ZipArchiveMode.Create))
                    {
                        var m = zip.CreateEntry("seed/manifest.json");
                        using (var w = new StreamWriter(m.Open(), new UTF8Encoding(false)))
                            w.Write("{ \"name\": \"种子\" }");
                        var l = zip.CreateEntry("seed/effect.lua");
                        using (var w = new StreamWriter(l.Open(), new UTF8Encoding(false)))
                            w.Write("function on_click(x,y) emit_pulse(x,y,5,50,0.5,100,200,150,230) end");
                    }

                    string effectsDir = Path.Combine(tmp, "effects");
                    Directory.CreateDirectory(effectsDir);
                    var imp1 = FxImporter.Import(fxp1, effectsDir);
                    Check(imp1.Status == ImportStatus.Ok, "反向闭环：首次导入成功");

                    // 从导入结果再导出
                    string fxp2 = Path.Combine(tmp, "round2.fxp");
                    var exp2 = FxExporter.Export(Path.Combine(effectsDir, "seed"), fxp2);
                    Check(exp2.Status == ExportStatus.Ok, "反向闭环：二次导出成功");

                    // 再导回到另一个 effects 目录，验证内容与首次导入一致
                    string effectsDir2 = Path.Combine(tmp, "effects2");
                    Directory.CreateDirectory(effectsDir2);
                    var imp2 = FxImporter.Import(fxp2, effectsDir2);
                    Check(imp2.Status == ImportStatus.Ok, "反向闭环：二次导入成功");
                    Check(imp2.PackageId == "seed", "反向闭环：包 id 始终一致");

                    string a = File.ReadAllText(Path.Combine(effectsDir, "seed", "effect.lua"), new UTF8Encoding(false));
                    string b = File.ReadAllText(Path.Combine(effectsDir2, "seed", "effect.lua"), new UTF8Encoding(false));
                    Check(a == b, "反向闭环：两次导入的 effect.lua 内容一致");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            RunConfigTests();
        }
    }
}
