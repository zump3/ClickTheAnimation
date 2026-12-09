using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace EffectEditor
{
    /// <summary>
    /// 特效包源码编辑的逻辑层：列出 effects 目录下的特效包、读取/写回 effect.lua。
    /// 纯逻辑、无 WinForms 依赖，可独立单测。
    /// 用于「编辑当前特效包」：直接改 Lua 源码，支持含循环/随机的手写包（可视化命令列表无法无损还原的包）。
    /// </summary>
    public static class PackageEditor
    {
        /// <summary>列出 effects 目录下所有有效的特效包（含 manifest.json 和 effect.lua 的子目录），返回包 id 列表。</summary>
        public static List<string> ListPackages(string effectsDir)
        {
            return PathUtils.ListPackages(effectsDir);
        }

        /// <summary>读取某个特效包的 effect.lua 源码。找不到时返回 null。</summary>
        public static string ReadLua(string effectsDir, string packageId)
        {
            if (string.IsNullOrEmpty(effectsDir) || !FxGenerator.IsValidId(packageId))
                return null;

            string luaPath = Path.Combine(effectsDir, packageId, "effect.lua");
            if (!File.Exists(luaPath)) return null;
            return File.ReadAllText(luaPath, new UTF8Encoding(false));
        }

        /// <summary>把 effect.lua 源码写回特效包目录（UTF-8 无 BOM）。返回 true 表示成功。</summary>
        public static bool WriteLua(string effectsDir, string packageId, string luaSource)
        {
            if (string.IsNullOrEmpty(effectsDir) || !FxGenerator.IsValidId(packageId))
                return false;
            if (luaSource == null)
                return false;

            string pkgDir = Path.Combine(effectsDir, packageId);
            if (!Directory.Exists(pkgDir)) return false;

            string luaPath = Path.Combine(pkgDir, "effect.lua");
            File.WriteAllText(luaPath, luaSource, new UTF8Encoding(false));
            return true;
        }

        /// <summary>读取特效包的 manifest.json 中的显示名（简单解析，取 "name" 字段）。找不到时返回包 id。</summary>
        public static string ReadDisplayName(string effectsDir, string packageId)
        {
            string manifestPath = Path.Combine(effectsDir, packageId, "manifest.json");
            if (!File.Exists(manifestPath)) return packageId;

            try
            {
                string json = File.ReadAllText(manifestPath, new UTF8Encoding(false));
                // 极简解析："name": "xxx"
                const string key = "\"name\"";
                int k = json.IndexOf(key, StringComparison.Ordinal);
                if (k < 0) return packageId;
                int colon = json.IndexOf(':', k + key.Length);
                if (colon < 0) return packageId;
                int q1 = json.IndexOf('"', colon + 1);
                if (q1 < 0) return packageId;
                int q2 = json.IndexOf('"', q1 + 1);
                if (q2 < 0) return packageId;
                string name = json.Substring(q1 + 1, q2 - q1 - 1);
                return string.IsNullOrEmpty(name) ? packageId : name;
            }
            catch
            {
                return packageId;
            }
        }
    }
}
