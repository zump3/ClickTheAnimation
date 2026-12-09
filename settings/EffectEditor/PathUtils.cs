using System;
using System.Collections.Generic;
using System.IO;

namespace EffectEditor
{
    /// <summary>
    /// 路径查找工具（纯逻辑、无 WinForms 依赖，可单测）。
    /// 引擎 exe、config.ini、effects/ 三者必然同目录，统一以「引擎 exe 目录」为锚点定位，
    /// 找不到 exe 时向上逐层搜索兜底，避免设置器与引擎目录层级不同导致的写错位置问题。
    /// </summary>
    public static class PathUtils
    {
        /// <summary>从设置器 exe 目录向上逐层搜索引擎 exe（覆盖 bin/Debug/net8.0-windows 等深层嵌套）。</summary>
        public static string FindEngineExe()
        {
            return FindUpward("ClickTheAnimation.exe", isDir: false);
        }

        /// <summary>定位引擎 config.ini：优先引擎 exe 目录；找不到 exe 时向上逐层搜索。</summary>
        public static string FindConfigPath()
        {
            string engineExe = FindEngineExe();
            if (!string.IsNullOrEmpty(engineExe))
                return Path.Combine(Path.GetDirectoryName(engineExe), "config.ini");

            string found = FindUpward("config.ini", isDir: false);
            return found ?? Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "config.ini");
        }

        /// <summary>定位引擎 effects 目录：优先引擎 exe 目录；找不到 exe 时向上逐层搜索。</summary>
        public static string FindEffectsDir()
        {
            string engineExe = FindEngineExe();
            if (!string.IsNullOrEmpty(engineExe))
            {
                string byEngine = Path.Combine(Path.GetDirectoryName(engineExe), "effects");
                if (Directory.Exists(byEngine)) return byEngine;
            }
            return FindUpward("effects", isDir: true);
        }

        /// <summary>列出 effects 目录下所有有效特效包（含 manifest.json + effect.lua 的子目录），返回包 id 列表。</summary>
        public static List<string> ListPackages(string effectsDir)
        {
            var ids = new List<string>();
            if (string.IsNullOrEmpty(effectsDir) || !Directory.Exists(effectsDir))
                return ids;

            foreach (var dir in Directory.EnumerateDirectories(effectsDir))
            {
                if (File.Exists(Path.Combine(dir, "manifest.json")) &&
                    File.Exists(Path.Combine(dir, "effect.lua")))
                {
                    ids.Add(Path.GetFileName(dir));
                }
            }
            ids.Sort(StringComparer.OrdinalIgnoreCase);
            return ids;
        }

        /// <summary>从设置器 exe 目录向上逐层搜索指定名字的文件或目录，最多 8 层。</summary>
        private static string FindUpward(string name, bool isDir)
        {
            var probe = AppDomain.CurrentDomain.BaseDirectory;
            for (int i = 0; i < 8; i++)
            {
                try
                {
                    var candidate = Path.Combine(probe, name);
                    if (isDir ? Directory.Exists(candidate) : File.Exists(candidate))
                        return candidate;
                    probe = Path.GetFullPath(Path.Combine(probe, ".."));
                }
                catch { break; }
            }
            return null;
        }
    }
}
