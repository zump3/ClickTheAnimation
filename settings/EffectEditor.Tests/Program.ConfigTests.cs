// ConfigIo 配置读写测试：由 Program.RunIoTests() 调用 RunConfigTests() 执行。
using System;
using System.IO;
using System.Text;

namespace EffectEditor.Tests
{
    internal static partial class Program
    {
        static void RunConfigTests()
        {
            // ========== ConfigIo 配置测试 ==========
            Console.WriteLine();
            Console.WriteLine("--- ConfigIo 配置测试 ---");

            // 21. ConfigIo：写→读 round-trip（全字段）
            {
                string tmp = Path.Combine(Path.GetTempPath(), "cfg-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string cfgPath = Path.Combine(tmp, "config.ini");
                    var src = new EngineConfig
                    {
                        Autostart = true, Enabled = false, Paused = true, Package = "gold-burst",
                    };
                    ConfigIo.Save(cfgPath, src);

                    var loaded = ConfigIo.Load(cfgPath);
                    Check(loaded.Autostart == true, "ConfigIo round-trip: autostart");
                    Check(loaded.Enabled == false, "ConfigIo round-trip: enabled");
                    Check(loaded.Paused == true, "ConfigIo round-trip: paused");
                    Check(loaded.Package == "gold-burst", "ConfigIo round-trip: package");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 22. ConfigIo：文件不存在 → 默认值
            {
                string tmp = Path.Combine(Path.GetTempPath(), "cfg-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    var cfg = ConfigIo.Load(Path.Combine(tmp, "nonexistent.ini"));
                    Check(cfg.Autostart == false && cfg.Enabled == true, "默认值: autostart/off, enabled/on");
                    Check(cfg.Paused == false, "默认值: paused/off");
                    Check(cfg.Package == "", "默认值: package 为空");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 23. ConfigIo：兼容旧 config.ini（含已废弃的内置特效字段，应被忽略）
            {
                string tmp = Path.Combine(Path.GetTempPath(), "cfg-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string cfgPath = Path.Combine(tmp, "config.ini");
                    File.WriteAllText(cfgPath,
                        "effect=99\ncolor=-1\nsize=5\nautostart=1\nenabled=0\npackage=xxx\npaused=1\n",
                        new UTF8Encoding(false));
                    var cfg = ConfigIo.Load(cfgPath);
                    Check(cfg.Autostart == true, "旧配置: autostart 正确读取");
                    Check(cfg.Enabled == false, "旧配置: enabled 正确读取");
                    Check(cfg.Paused == true, "旧配置: paused 正确读取");
                    Check(cfg.Package == "xxx", "旧配置: package 透传");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }

            // 24. ConfigIo：写出的文件能被引擎 fscanf 格式解析（字段顺序/格式一致）
            {
                string tmp = Path.Combine(Path.GetTempPath(), "cfg-test-" + Guid.NewGuid().ToString("N"));
                Directory.CreateDirectory(tmp);
                try
                {
                    string cfgPath = Path.Combine(tmp, "config.ini");
                    var cfg = new EngineConfig { Autostart = false, Enabled = true, Package = "" };
                    ConfigIo.Save(cfgPath, cfg);
                    string content = File.ReadAllText(cfgPath, new UTF8Encoding(false));
                    Check(content.Contains("autostart=0"), "写入含 autostart=0");
                    Check(content.Contains("enabled=1"), "写入含 enabled=1");
                    Check(content.Contains("package="), "写入含 package 行");
                    Check(content.Contains("paused="), "写入含 paused 行");
                    // 确认不再写入已废弃的内置特效字段
                    Check(!content.Contains("effect="), "不再写入 effect 字段");
                    Check(!content.Contains("customR="), "不再写入 customR 字段");
                }
                finally
                {
                    try { Directory.Delete(tmp, true); } catch { }
                }
            }
        }
    }
}
