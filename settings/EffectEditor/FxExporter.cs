using System;
using System.IO;
using System.IO.Compression;

namespace EffectEditor
{
    /// <summary>
    /// 导出结果状态。
    /// </summary>
    public enum ExportStatus
    {
        Ok,              // 成功导出
        NotFound,        // 源目录不存在
        InvalidId,       // 包 id 非法
        MissingManifest, // 缺 manifest.json
        MissingLua,      // 缺 effect.lua
        WriteFailed,     // 写入 .fxp 失败
    }

    public sealed class ExportResult
    {
        public ExportStatus Status { get; set; } = ExportStatus.Ok;
        public string PackageId { get; set; } = "";
        public string Message { get; set; } = "";
        public string OutputPath { get; set; } = "";
    }

    /// <summary>
    /// 特效包导出器：把一个特效包目录（含 manifest.json + effect.lua + 可选 assets/）
    /// 打包成 .fxp（zip，内含一个以包 id 命名的顶层目录）。
    /// 纯逻辑、无 WinForms 依赖，可独立单测。与 FxImporter 互为逆操作。
    /// </summary>
    public static class FxExporter
    {
        /// <summary>
        /// 导出特效包目录到 .fxp。
        /// </summary>
        /// <param name="packageDir">特效包目录（如 effects/demo/）</param>
        /// <param name="outputPath">目标 .fxp 文件完整路径</param>
        public static ExportResult Export(string packageDir, string outputPath)
        {
            var result = new ExportResult();
            result.OutputPath = outputPath;

            if (string.IsNullOrEmpty(packageDir) || !Directory.Exists(packageDir))
            {
                result.Status = ExportStatus.NotFound;
                result.Message = "特效包目录不存在：" + packageDir;
                return result;
            }

            string id = Path.GetFileName(Path.TrimEndingDirectorySeparator(packageDir));
            if (!FxGenerator.IsValidId(id))
            {
                result.Status = ExportStatus.InvalidId;
                result.Message = "包 id 非法：" + id;
                return result;
            }
            result.PackageId = id;

            // 必需文件校验
            string manifestPath = Path.Combine(packageDir, "manifest.json");
            string luaPath = Path.Combine(packageDir, "effect.lua");
            if (!File.Exists(manifestPath))
            {
                result.Status = ExportStatus.MissingManifest;
                result.Message = "缺少 manifest.json";
                return result;
            }
            if (!File.Exists(luaPath))
            {
                result.Status = ExportStatus.MissingLua;
                result.Message = "缺少 effect.lua";
                return result;
            }

            try
            {
                // 确保输出目录存在
                string outDir = Path.GetDirectoryName(Path.GetFullPath(outputPath));
                if (!string.IsNullOrEmpty(outDir)) Directory.CreateDirectory(outDir);

                using (var zip = ZipFile.Open(outputPath, ZipArchiveMode.Create))
                {
                    // 枚举包目录下所有文件，写入 zip，路径统一为 <id>/<相对路径>
                    string baseFull = Path.GetFullPath(packageDir);
                    foreach (var file in Directory.EnumerateFiles(packageDir, "*", SearchOption.AllDirectories))
                    {
                        string full = Path.GetFullPath(file);
                        string rel = full.Substring(baseFull.Length).TrimStart(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
                        // zip 内统一用正斜杠
                        string entryName = id + "/" + rel.Replace('\\', '/');
                        zip.CreateEntryFromFile(full, entryName, CompressionLevel.Optimal);
                    }
                }

                result.Status = ExportStatus.Ok;
                result.Message = "导出成功：" + id;
                return result;
            }
            catch (Exception ex)
            {
                result.Status = ExportStatus.WriteFailed;
                result.Message = "写入失败：" + ex.Message;
                return result;
            }
        }
    }
}
