// FxGenerator 核心逻辑测试：验证 Lua/manifest 生成正确。
// 导入/导出/配置测试见 Program.IOTests.cs（RunIoTests）。
// 纯控制台、退出码 0=通过。
using System;
using System.IO;
using System.IO.Compression;
using System.Text;

namespace EffectEditor.Tests
{
    internal static partial class Program
    {
        static int _fails = 0;

        static void Check(bool cond, string msg)
        {
            if (cond) Console.WriteLine($"  [ok]   {msg}");
            else { Console.WriteLine($"  [FAIL] {msg}"); _fails++; }
        }

        static int Main()
        {
            Console.WriteLine("=== FxGenerator tests ===");

            // 1. 单条脉冲命令生成
            {
                var c = new FxCommand
                {
                    Kind = FxCommandKind.Pulse,
                    StartRadius = 6, EndRadius = 70, Duration = 0.5,
                    R = 190, G = 140, B = 255, Alpha = 240,
                };
                string line = FxGenerator.EmitLine(c);
                Check(line == "emit_pulse(x, y, 6, 70, 0.5, 190, 140, 255, 240)", $"脉冲 emit 行正确: {line}");
            }

            // 2. 粒子命令
            {
                var c = new FxCommand
                {
                    Kind = FxCommandKind.Particle, Angle = 15, Speed = 140, Gravity = 80, Size = 3.5,
                    Duration = 0.6, R = 255, G = 210, B = 90, Alpha = 240,
                };
                string line = FxGenerator.EmitLine(c);
                Check(line == "emit_particle(x, y, 15, 140, 80, 3.5, 255, 210, 90, 240)", $"粒子 emit 行正确: {line}");
            }

            // 3. 拖尾命令
            {
                var c = new FxCommand
                {
                    Kind = FxCommandKind.Trail, Length = 24, Duration = 0.4, R = 255, G = 255, B = 255, Alpha = 200,
                };
                string line = FxGenerator.EmitLine(c);
                Check(line == "emit_trail(x, y, 24, 0.4, 255, 255, 255, 200)", $"拖尾 emit 行正确: {line}");
            }

            // 4. 光晕命令
            {
                var c = new FxCommand
                {
                    Kind = FxCommandKind.Glow, Size = 14, Duration = 0.3, R = 220, G = 170, B = 255, Alpha = 200,
                };
                string line = FxGenerator.EmitLine(c);
                Check(line == "emit_glow(x, y, 14, 0.3, 220, 170, 255, 200)", $"光晕 emit 行正确: {line}");
            }

            // 4b. 花瓣命令
            {
                var c = new FxCommand
                {
                    Kind = FxCommandKind.Petal, Size = 14, Duration = 1.2,
                    Angle = 30, Spin = 6, DriftX = 10, DriftY = -30,
                    R = 250, G = 200, B = 220, Alpha = 235,
                };
                string line = FxGenerator.EmitLine(c);
                Check(line == "emit_petal(x, y, 14, 1.2, 30, 6, 10, -30, 250, 200, 220, 235)", $"花瓣 emit 行正确: {line}");
            }

            // 4c. 光环命令
            {
                var c = new FxCommand
                {
                    Kind = FxCommandKind.Ring, StartRadius = 12, EndRadius = 60, Duration = 0.7,
                    ArcStart = 0, ArcSweep = 90, AngularVel = 180,
                    R = 250, G = 200, B = 100, Alpha = 230,
                };
                string line = FxGenerator.EmitLine(c);
                Check(line == "emit_ring(x, y, 12, 60, 0.7, 0, 90, 180, 250, 200, 100, 230)", $"光环 emit 行正确: {line}");
            }

            // 4b. 文字命令 emit 行（含 UTF-8 中文与转义）
            {
                var c = new FxCommand
                {
                    Kind = FxCommandKind.Text, Text = "五万", FontSize = 24, Duration = 0.8, Rot = 0,
                    R = 40, G = 120, B = 60, Alpha = 255,
                };
                string line = FxGenerator.EmitLine(c);
                Check(line == "emit_text(x, y, '五万', 24, 0.8, 0, 40, 120, 60, 255)", $"文字 emit 行正确: {line}");

                // 含单引号的文字应被转义
                var c2 = new FxCommand { Kind = FxCommandKind.Text, Text = "a'b", FontSize = 12, Duration = 0.5, Rot = 45, R = 0, G = 0, B = 0, Alpha = 200 };
                string line2 = FxGenerator.EmitLine(c2);
                Check(line2 == "emit_text(x, y, 'a\\'b', 12, 0.5, 45, 0, 0, 0, 200)", $"文字单引号转义正确: {line2}");
            }

            // 5. 数值格式化：整数不带小数点，非整数保留 2 位
            {
                var c = new FxCommand { Kind = FxCommandKind.Glow, Size = 3.0, Duration = 0.333, R = 0, G = 0, B = 0, Alpha = 255 };
                string line = FxGenerator.EmitLine(c);
                Check(line == "emit_glow(x, y, 3, 0.33, 0, 0, 0, 255)", $"数值格式化正确: {line}");
            }

            // 6. 完整 Lua 生成（含 on_click 包装）
            {
                var cmds = new[]
                {
                    new FxCommand { Kind = FxCommandKind.Glow, Size = 20, Duration = 0.25, R = 255, G = 220, B = 120, Alpha = 220 },
                    new FxCommand { Kind = FxCommandKind.Particle, Angle = 0, Speed = 140, Gravity = 80, Size = 3.5, R = 255, G = 210, B = 90, Alpha = 240 },
                };
                string lua = FxGenerator.GenerateLua(cmds);
                Check(lua.Contains("function on_click(x, y)"), "Lua 含 on_click 定义");
                Check(lua.Contains("emit_glow(x, y, 20, 0.25, 255, 220, 120, 220)"), "Lua 含光晕命令");
                Check(lua.Contains("emit_particle(x, y, 0, 140, 80, 3.5, 255, 210, 90, 240)"), "Lua 含粒子命令");
                Check(lua.TrimEnd().EndsWith("end"), "Lua 以 end 结尾");
            }

            // 7. 空命令列表 → 空 on_click（合法 Lua）
            {
                string lua = FxGenerator.GenerateLua(Array.Empty<FxCommand>());
                Check(lua.Contains("function on_click(x, y)"), "空命令 Lua 仍有 on_click");
            }

            // 8. manifest 生成（含中文与引号转义）
            {
                var p = new PackageInfo
                {
                    Id = "my-effect", Name = "我的特效", Author = "张三", Version = "1.0", Description = "带\"引号\"的描述",
                };
                string json = FxGenerator.GenerateManifest(p);
                Check(json.Contains("\"name\": \"我的特效\""), "manifest 含中文 name");
                Check(json.Contains("\"author\": \"张三\""), "manifest 含 author");
                Check(json.Contains("\\\"引号\\\""), "manifest 引号被转义");
            }

            // 9. id 校验
            {
                Check(FxGenerator.IsValidId("my-effect"), "合法 id 通过");
                Check(FxGenerator.IsValidId("my_effect_2"), "下划线数字 id 通过");
                Check(!FxGenerator.IsValidId(""), "空 id 拒绝");
                Check(!FxGenerator.IsValidId("my effect"), "含空格 id 拒绝");
                Check(!FxGenerator.IsValidId("../evil"), "路径穿越 id 拒绝");
                Check(!FxGenerator.IsValidId("a\\b"), "反斜杠 id 拒绝");
            }

            RunIoTests();
            RunPackageEditorTests();

            Console.WriteLine();
            Console.WriteLine($"=== {(_fails == 0 ? "ALL PASSED" : "FAILED")} ({_fails} failure(s)) ===");
            return _fails;
        }
    }
}
