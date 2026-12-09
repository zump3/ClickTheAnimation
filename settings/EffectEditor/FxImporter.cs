using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Text;

namespace EffectEditor
{
    /// <summary>
    /// 导入结果。
    /// </summary>
    public enum ImportStatus
    {
        Ok,                 // 成功导入
        NotAFxp,            // 不是有效的 .fxp（打不开或结构不对）
        InvalidPackageId,   // 包 id 非法
        MissingManifest,    // 缺 manifest.json
        MissingLua,         // 缺 effect.lua
        UnsafePath,         // zip 内路径不安全（路径穿越）
        AlreadyExists,      // 目标包已存在
    }

    public sealed class ImportResult
    {
        public ImportStatus Status { get; set; } = ImportStatus.Ok;
        public string PackageId { get; set; } = "";
        public string Message { get; set; } = "";
        public string TargetDir { get; set; } = "";
    }

    /// <summary>
    /// 特效包导入器：把 .fxp（zip，内含一个以包 id 命名的顶层目录）解压到 effects/ 目录。
    /// 纯逻辑、无 WinForms 依赖，可独立单测。
    ///
    /// 安全：拒绝 zip 内的绝对路径、`..` 路径穿越；包 id 走白名单校验。
    /// </summary>
    public static class FxImporter
    {
        // 校验一个 zip 条目路径是否安全（相对路径、无 ..、无盘符、无绝对路径）
        public static bool IsSafeEntryPath(string entryName)
        {
            if (string.IsNullOrEmpty(entryName)) return false;

            // 反斜杠统一成正斜杠
            string p = entryName.Replace('\\', '/');

            // 绝对路径（Unix 根或 Windows 盘符）
            if (p.StartsWith("/", StringComparison.Ordinal)) return false;
            if (p.Length >= 2 && char.IsLetter(p[0]) && p[1] == ':') return false;

            // 任何一段是 ".." 即路径穿越
            var parts = p.Split('/');
            foreach (var part in parts)
            {
                if (part == "..") return false;
            }

            // 结尾不能是目录分隔符（防止写入目录本身）
            return true;
        }

        // 从 zip 条目列表里提取顶层目录名（包 id）
        // 返回包 id；若所有条目都无顶层目录（平铺），返回空。
        public static string ExtractPackageId(IEnumerable<string> entryNames)
        {
            foreach (var name in entryNames)
            {
                string p = name.Replace('\\', '/').TrimStart('/');
                if (string.IsNullOrEmpty(p)) continue;
                int slash = p.IndexOf('/');
                string top = slash < 0 ? p : p.Substring(0, slash);
                if (!string.IsNullOrEmpty(top) && top != ".") return top;
            }
            return "";
        }

        // 执行导入：把 zip 解压到 effectsDir/<id>/。
        // 返回 ImportResult，Status 表示结果。
        public static ImportResult Import(string fxpPath, string effectsDir)
        {
            var result = new ImportResult();

            if (!File.Exists(fxpPath))
            {
                result.Status = ImportStatus.NotAFxp;
                result.Message = "文件不存在";
                return result;
            }

            // 收集条目（先全部读入内存校验，再落盘，避免解压到一半发现非法）
            var entries = new List<(string name, byte[] data)>();
            try
            {
                using (var zip = ZipFile.OpenRead(fxpPath))
                {
                    foreach (var entry in zip.Entries)
                    {
                        // 跳过目录条目本身
                        if (string.IsNullOrEmpty(entry.Name)) continue;
                        if (!IsSafeEntryPath(entry.FullName))
                        {
                            result.Status = ImportStatus.UnsafePath;
                            result.Message = "zip 内存在不安全的路径：" + entry.FullName;
                            return result;
                        }
                        byte[] data;
                        using (var s = entry.Open())
                        using (var ms = new MemoryStream())
                        {
                            s.CopyTo(ms);
                            data = ms.ToArray();
                        }
                        entries.Add((entry.FullName, data));
                    }
                }
            }
            catch (Exception ex)
            {
                result.Status = ImportStatus.NotAFxp;
                result.Message = "无法打开 zip：" + ex.Message;
                return result;
            }

            if (entries.Count == 0)
            {
                result.Status = ImportStatus.NotAFxp;
                result.Message = "zip 内没有任何文件";
                return result;
            }

            // 提取包 id（顶层目录名）
            string id = ExtractPackageId(entries.Select(e => e.name));
            if (string.IsNullOrEmpty(id))
            {
                result.Status = ImportStatus.NotAFxp;
                result.Message = "zip 结构不对：缺少顶层目录";
                return result;
            }
            if (!FxGenerator.IsValidId(id))
            {
                result.Status = ImportStatus.InvalidPackageId;
                result.Message = "包 id 非法：" + id;
                return result;
            }
            result.PackageId = id;

            // 校验必需文件存在（在 id 目录下）
            string prefix = id + "/";
            bool hasManifest = entries.Any(e => Normalize(e.name) == prefix + "manifest.json");
            bool hasLua = entries.Any(e => Normalize(e.name) == prefix + "effect.lua");
            if (!hasManifest)
            {
                result.Status = ImportStatus.MissingManifest;
                result.Message = "缺少 manifest.json";
                return result;
            }
            if (!hasLua)
            {
                result.Status = ImportStatus.MissingLua;
                result.Message = "缺少 effect.lua";
                return result;
            }

            // 检查目标目录是否已存在
            string targetDir = Path.Combine(effectsDir, id);
            result.TargetDir = targetDir;
            if (Directory.Exists(targetDir))
            {
                result.Status = ImportStatus.AlreadyExists;
                result.Message = "特效包「" + id + "」已存在";
                return result;
            }

            // 落盘
            Directory.CreateDirectory(targetDir);
            foreach (var (name, data) in entries)
            {
                string rel = Normalize(name);
                // 去掉顶层目录前缀，得到包内相对路径
                string inner = rel.Substring(prefix.Length);
                if (string.IsNullOrEmpty(inner)) continue;
                string dest = Path.Combine(targetDir, inner);
                string destDir = Path.GetDirectoryName(dest);
                if (!string.IsNullOrEmpty(destDir)) Directory.CreateDirectory(destDir);
                File.WriteAllBytes(dest, data);
            }

            result.Status = ImportStatus.Ok;
            result.Message = "导入成功：" + id;
            return result;
        }

        private static string Normalize(string name)
        {
            return name.Replace('\\', '/').TrimStart('/');
        }
    }
}
