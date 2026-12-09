using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;

namespace EffectEditor
{
    // 命令类型（与引擎 fx_cmds.h 的 CmdType 一一对应）
    public enum FxCommandKind
    {
        Pulse,      // 扩散圆环（波纹）
        Particle,   // 单个粒子
        Trail,      // 光点拖尾
        Glow,       // 光晕（中心亮点）
        Petal,      // 樱花花瓣（旋转飘落淡出）
        Ring,       // 旋转光环（弧段，可绕中心旋转、扩散淡出）
        Text,       // 文字（画出一个字符/字符串）
    }

    // 一条命令（与引擎 FxCmd 字段对应，仅保留可视化编辑需要的参数）
    public sealed class FxCommand
    {
        public FxCommandKind Kind { get; set; } = FxCommandKind.Pulse;

        // Pulse
        public double StartRadius { get; set; } = 6;
        public double EndRadius { get; set; } = 70;
        // Particle
        public double Angle { get; set; } = 0;        // 度
        public double Speed { get; set; } = 140;      // px/s
        public double Gravity { get; set; } = 80;     // px/s^2
        public double Size { get; set; } = 3.5;       // 粒子/光晕尺寸
        // Trail
        public double Length { get; set; } = 24;      // 拖尾长度
        // Petal
        public double Spin { get; set; } = 6;         // 自转速度（rad/s，可负）
        public double DriftX { get; set; } = 0;       // 水平飘移量（px）
        public double DriftY { get; set; } = -30;     // 垂直飘移量（px，负值向上）
        // Ring
        public double ArcStart { get; set; } = 0;     // 弧段起始角（度）
        public double ArcSweep { get; set; } = 90;    // 弧段扫过角度（度，可 360 成整环）
        public double AngularVel { get; set; } = 180; // 自转速度（度/秒，可负）
        // Text
        public string Text { get; set; } = "中";      // 要绘制的文字内容（UTF-8）
        public double FontSize { get; set; } = 24;    // 字号（px）
        public double Rot { get; set; } = 0;          // 旋转角（度）
        // 通用
        public double Duration { get; set; } = 0.5;   // 秒
        public int R { get; set; } = 190;
        public int G { get; set; } = 140;
        public int B { get; set; } = 255;
        public int Alpha { get; set; } = 240;
    }

    // 特效包元信息（与 manifest.json 字段对应）
    public sealed class PackageInfo
    {
        public string Id { get; set; } = "my-effect";
        public string Name { get; set; } = "我的特效";
        public string Author { get; set; } = "me";
        public string Version { get; set; } = "1.0";
        public string Description { get; set; } = "";
    }

    /// <summary>
    /// 核心生成器：把「命令列表 + 包信息」转成 effect.lua 与 manifest.json 文本。
    /// 纯逻辑、无 WinForms 依赖，可独立单测。
    /// </summary>
    public static class FxGenerator
    {
        // 生成 effect.lua 源码
        public static string GenerateLua(IReadOnlyList<FxCommand> commands)
        {
            var sb = new StringBuilder();
            sb.AppendLine("-- 由 ClickTheAnimation 特效编辑器生成");
            sb.AppendLine("function on_click(x, y)");

            if (commands == null || commands.Count == 0)
            {
                sb.AppendLine("    -- 未添加任何命令");
            }
            else
            {
                foreach (var c in commands)
                    sb.AppendLine("    " + EmitLine(c));
            }

            sb.AppendLine("end");
            return sb.ToString();
        }

        // 把单条命令转成一行 emit_* 调用
        public static string EmitLine(FxCommand c)
        {
            switch (c.Kind)
            {
                case FxCommandKind.Pulse:
                    return string.Format(CultureInfo.InvariantCulture,
                        "emit_pulse(x, y, {0}, {1}, {2}, {3}, {4}, {5}, {6})",
                        F(c.StartRadius), F(c.EndRadius), F(c.Duration),
                        c.R, c.G, c.B, c.Alpha);
                case FxCommandKind.Particle:
                    return string.Format(CultureInfo.InvariantCulture,
                        "emit_particle(x, y, {0}, {1}, {2}, {3}, {4}, {5}, {6}, {7})",
                        F(c.Angle), F(c.Speed), F(c.Gravity), F(c.Size),
                        c.R, c.G, c.B, c.Alpha);
                case FxCommandKind.Trail:
                    return string.Format(CultureInfo.InvariantCulture,
                        "emit_trail(x, y, {0}, {1}, {2}, {3}, {4}, {5})",
                        F(c.Length), F(c.Duration), c.R, c.G, c.B, c.Alpha);
                case FxCommandKind.Glow:
                    return string.Format(CultureInfo.InvariantCulture,
                        "emit_glow(x, y, {0}, {1}, {2}, {3}, {4}, {5})",
                        F(c.Size), F(c.Duration), c.R, c.G, c.B, c.Alpha);
                case FxCommandKind.Petal:
                    return string.Format(CultureInfo.InvariantCulture,
                        "emit_petal(x, y, {0}, {1}, {2}, {3}, {4}, {5}, {6}, {7}, {8}, {9})",
                        F(c.Size), F(c.Duration), F(c.Angle), F(c.Spin),
                        F(c.DriftX), F(c.DriftY), c.R, c.G, c.B, c.Alpha);
                case FxCommandKind.Ring:
                    return string.Format(CultureInfo.InvariantCulture,
                        "emit_ring(x, y, {0}, {1}, {2}, {3}, {4}, {5}, {6}, {7}, {8}, {9})",
                        F(c.StartRadius), F(c.EndRadius), F(c.Duration),
                        F(c.ArcStart), F(c.ArcSweep), F(c.AngularVel),
                        c.R, c.G, c.B, c.Alpha);
                case FxCommandKind.Text:
                    return string.Format(CultureInfo.InvariantCulture,
                        "emit_text(x, y, {0}, {1}, {2}, {3}, {4}, {5}, {6}, {7})",
                        LuaStr(c.Text), F(c.FontSize), F(c.Duration),
                        F(c.Rot), c.R, c.G, c.B, c.Alpha);
                default:
                    throw new ArgumentOutOfRangeException(nameof(c.Kind));
            }
        }

        // 生成 manifest.json 文本（含 UTF-8 中文，不转义）
        public static string GenerateManifest(PackageInfo p)
        {
            var sb = new StringBuilder();
            sb.AppendLine("{");
            sb.AppendLine("  \"name\": " + JsonStr(p.Name) + ",");
            sb.AppendLine("  \"author\": " + JsonStr(p.Author) + ",");
            sb.AppendLine("  \"version\": " + JsonStr(p.Version) + ",");
            sb.AppendLine("  \"description\": " + JsonStr(p.Description));
            sb.AppendLine("}");
            return sb.ToString();
        }

        // 校验包 id：目录名合法性（只允许字母数字、中划线、下划线）
        public static bool IsValidId(string id)
        {
            if (string.IsNullOrWhiteSpace(id)) return false;
            foreach (char ch in id)
            {
                if (!(char.IsLetterOrDigit(ch) || ch == '-' || ch == '_')) return false;
            }
            return true;
        }

        // 生成写入引擎的完整命令文本（manifest + lua 分离，调用方分别写文件）
        public static (string manifest, string lua) GenerateAll(PackageInfo p, IReadOnlyList<FxCommand> commands)
        {
            return (GenerateManifest(p), GenerateLua(commands));
        }

        // 数值格式化：整数值不带小数点，非整数保留 2 位
        private static string F(double v)
        {
            double rounded = Math.Round(v, 2);
            if (Math.Abs(rounded - Math.Round(rounded)) < 1e-9)
                return ((long)rounded).ToString(CultureInfo.InvariantCulture);
            return rounded.ToString("0.##", CultureInfo.InvariantCulture);
        }

        // Lua 字符串字面量：用单引号包裹，转义反斜杠与单引号
        private static string LuaStr(string s)
        {
            if (string.IsNullOrEmpty(s)) return "''";
            return "'" + s.Replace("\\", "\\\\").Replace("'", "\\'") + "'";
        }

        // JSON 字符串转义（极简，仅处理引号/反斜杠/换行）
        private static string JsonStr(string s)
        {
            if (string.IsNullOrEmpty(s)) return "\"\"";
            var sb = new StringBuilder();
            sb.Append('"');
            foreach (char ch in s)
            {
                switch (ch)
                {
                    case '"': sb.Append("\\\""); break;
                    case '\\': sb.Append("\\\\"); break;
                    case '\n': sb.Append("\\n"); break;
                    case '\r': sb.Append("\\r"); break;
                    case '\t': sb.Append("\\t"); break;
                    default: sb.Append(ch); break;
                }
            }
            sb.Append('"');
            return sb.ToString();
        }
    }
}
