using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace EffectEditor
{
    /// <summary>
    /// 引擎配置（对应引擎 exe 同目录的 config.ini）。
    /// 字段与引擎 click_core.h 的 Config 及 config_io.h 的 saveConfig 保持一致。
    /// 内置特效已移除，config.ini 只保留全局开关与特效包选择。
    /// </summary>
    public sealed class EngineConfig
    {
        public bool Autostart = false;
        public bool Enabled = true;
        public bool Paused = false;   // 暂停：冻结特效播放（引擎托盘菜单可切换）
        public string Package = "";   // 当前特效包 id（空=无特效）
    }

    /// <summary>
    /// 引擎 config.ini 的读写（纯逻辑、无 WinForms 依赖，可单测）。
    /// 设置器通过写这个文件，让引擎（每 0.5s 轮询）自动热加载生效。
    /// </summary>
    public static class ConfigIo
    {
        // 读 config.ini；文件不存在或解析失败时返回默认值。
        public static EngineConfig Load(string path)
        {
            var cfg = new EngineConfig();
            if (string.IsNullOrEmpty(path) || !File.Exists(path)) return cfg;

            try
            {
                foreach (var raw in File.ReadAllLines(path))
                {
                    string line = raw.Trim();
                    int eq = line.IndexOf('=');
                    if (eq <= 0) continue;
                    string key = line.Substring(0, eq).Trim();
                    string val = line.Substring(eq + 1).Trim();

                    switch (key)
                    {
                        case "autostart": cfg.Autostart = ParseInt(val, 0) != 0; break;
                        case "enabled":   cfg.Enabled = ParseInt(val, 1) != 0; break;
                        case "paused":    cfg.Paused = ParseInt(val, 0) != 0; break;
                        case "package":   cfg.Package = val; break;
                        // 旧 config.ini 里已废弃的内置特效字段（effect/color/size/...）直接忽略
                    }
                }
            }
            catch
            {
                // 读取失败回退默认值
                cfg = new EngineConfig();
            }
            return cfg;
        }

        // 写 config.ini（UTF-8 无 BOM，与引擎 fscanf 期望的格式一致）。
        public static void Save(string path, EngineConfig cfg)
        {
            var sb = new StringBuilder();
            sb.AppendLine($"autostart={(cfg.Autostart ? 1 : 0)}");
            sb.AppendLine($"enabled={(cfg.Enabled ? 1 : 0)}");
            sb.AppendLine($"package={cfg.Package}");
            sb.AppendLine($"paused={(cfg.Paused ? 1 : 0)}");

            string dir = Path.GetDirectoryName(Path.GetFullPath(path));
            if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
            File.WriteAllText(path, sb.ToString(), new UTF8Encoding(false));
        }

        private static int ParseInt(string s, int def)
        {
            return int.TryParse(s, out int v) ? v : def;
        }

        internal static int Clamp(int v, int min, int max)
        {
            if (v < min) return min;
            if (v > max) return max;
            return v;
        }
    }
}
