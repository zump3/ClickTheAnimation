using System;
using System.IO;
using System.Windows.Forms;

namespace EffectEditor
{
    // 生成与保存、导入导出特效包
    public sealed partial class MainForm
    {
        // ---------- 生成与保存 ----------
        private void SaveAndGenerate()
        {
            if (!FxGenerator.IsValidId(_txtId.Text.Trim()))
            {
                MessageBox.Show("目录名(id) 只能包含字母、数字、中划线、下划线，不能为空。", "校验失败",
                    MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return;
            }

            var pkg = new PackageInfo
            {
                Id = _txtId.Text.Trim(),
                Name = _txtName.Text.Trim(),
                Author = _txtAuthor.Text.Trim(),
                Version = _txtVersion.Text.Trim(),
                Description = _txtDesc.Text.Trim(),
            };

            var (manifest, lua) = FxGenerator.GenerateAll(pkg, _commands);

            // 目标目录：与可执行文件同级（或用户通过「生成并保存」选择）
            string baseDir = ResolveEffectsDir();
            if (string.IsNullOrEmpty(baseDir)) return;

            string pkgDir = Path.Combine(baseDir, pkg.Id);
            Directory.CreateDirectory(pkgDir);
            File.WriteAllText(Path.Combine(pkgDir, "manifest.json"), manifest, new System.Text.UTF8Encoding(false));
            File.WriteAllText(Path.Combine(pkgDir, "effect.lua"), lua, new System.Text.UTF8Encoding(false));

            MessageBox.Show($"已保存到：\n{pkgDir}\n\n引擎约 0.5 秒内热加载生效。", "保存成功",
                MessageBoxButtons.OK, MessageBoxIcon.Information);
        }

        // 找引擎的 effects 目录（优先引擎 exe 目录，否则向上逐层搜）
        private static string FindEffectsDir() => PathUtils.FindEffectsDir();

        // 解析 effects 目录：找不到时弹窗让用户选一次（用于导入/导出/生成保存等需要确定 effects 位置的场景）
        private static string ResolveEffectsDir()
        {
            string dir = FindEffectsDir();
            if (!string.IsNullOrEmpty(dir)) return dir;

            using (var fbd = new FolderBrowserDialog
            {
                Description = "请选择引擎的 effects 目录（含各特效包子目录）",
            })
            {
                if (fbd.ShowDialog() != DialogResult.OK) return null;
                return fbd.SelectedPath;
            }
        }

        // 导入特效包：选 .fxp 文件，解压到 effects/
        private void ImportPackage()
        {
            using (var ofd = new OpenFileDialog
            {
                Title = "选择特效包文件",
                Filter = "特效包 (*.fxp)|*.fxp|ZIP 压缩包 (*.zip)|*.zip|所有文件 (*.*)|*.*",
            })
            {
                if (ofd.ShowDialog() != DialogResult.OK) return;
                string effectsDir = ResolveEffectsDir();
                if (string.IsNullOrEmpty(effectsDir)) return;

                var result = FxImporter.Import(ofd.FileName, effectsDir);
                switch (result.Status)
                {
                    case ImportStatus.Ok:
                        MessageBox.Show($"导入成功：{result.PackageId}\n\n已解压到：{result.TargetDir}\n\n引擎约 0.5 秒内热加载生效。",
                            "导入成功", MessageBoxButtons.OK, MessageBoxIcon.Information);
                        break;

                    case ImportStatus.AlreadyExists:
                        var choice = MessageBox.Show(
                            $"特效包「{result.PackageId}」已存在。\n\n是否删除旧包并用导入的覆盖？\n（删除后不可恢复）",
                            "覆盖确认", MessageBoxButtons.YesNo, MessageBoxIcon.Warning);
                        if (choice == DialogResult.Yes)
                        {
                            try { Directory.Delete(result.TargetDir, true); }
                            catch (Exception ex)
                            {
                                MessageBox.Show("删除旧包失败：" + ex.Message, "错误",
                                    MessageBoxButtons.OK, MessageBoxIcon.Error);
                                return;
                            }
                            // 重试导入
                            var retry = FxImporter.Import(ofd.FileName, effectsDir);
                            if (retry.Status == ImportStatus.Ok)
                                MessageBox.Show($"已覆盖导入：{retry.PackageId}", "导入成功",
                                    MessageBoxButtons.OK, MessageBoxIcon.Information);
                            else
                                MessageBox.Show("导入失败：" + retry.Message, "导入失败",
                                    MessageBoxButtons.OK, MessageBoxIcon.Error);
                        }
                        break;

                    default:
                        MessageBox.Show("导入失败：" + result.Message, "导入失败",
                            MessageBoxButtons.OK, MessageBoxIcon.Error);
                        break;
                }
            }
        }

        // 导出特效包：选一个 effects/<id>/ 目录，打包成 .fxp
        private void ExportPackage()
        {
            string effectsDir = ResolveEffectsDir();
            if (string.IsNullOrEmpty(effectsDir)) return;

            // 列出 effects 下所有含 manifest.json 的子目录，让用户选
            var candidates = PathUtils.ListPackages(effectsDir).ConvertAll(id => Path.Combine(effectsDir, id));

            if (candidates.Count == 0)
            {
                MessageBox.Show("effects 目录下没有可导出的特效包。", "导出",
                    MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            string pkgDir;
            if (candidates.Count == 1)
            {
                pkgDir = candidates[0];
            }
            else
            {
                // 多选：弹一个简单选择框
                var names = candidates.ConvertAll(d => Path.GetFileName(d));
                using (var picker = new Form
                {
                    Text = "选择要导出的特效包",
                    StartPosition = FormStartPosition.CenterParent,
                    FormBorderStyle = FormBorderStyle.FixedDialog,
                    MaximizeBox = false,
                    MinimizeBox = false,
                    Width = 360,
                    Height = 280,
                })
                {
                    var lst = new ListBox { Dock = DockStyle.Top, Height = 150, IntegralHeight = false };
                    foreach (var n in names) lst.Items.Add(n);
                    lst.SelectedIndex = 0;
                    var btnOk = new Button { Text = "确定", Dock = DockStyle.Bottom, DialogResult = DialogResult.OK };
                    picker.Controls.Add(lst);
                    picker.Controls.Add(btnOk);
                    picker.AcceptButton = btnOk;
                    if (picker.ShowDialog() != DialogResult.OK) return;
                    if (lst.SelectedIndex < 0) return;
                    pkgDir = candidates[lst.SelectedIndex];
                }
            }

            string id = Path.GetFileName(pkgDir);
            using (var sfd = new SaveFileDialog
            {
                Title = "导出特效包",
                Filter = "特效包 (*.fxp)|*.fxp",
                FileName = id + ".fxp",
            })
            {
                if (sfd.ShowDialog() != DialogResult.OK) return;

                var result = FxExporter.Export(pkgDir, sfd.FileName);
                switch (result.Status)
                {
                    case ExportStatus.Ok:
                        MessageBox.Show($"导出成功：{result.PackageId}\n\n已保存到：{result.OutputPath}",
                            "导出成功", MessageBoxButtons.OK, MessageBoxIcon.Information);
                        break;
                    default:
                        MessageBox.Show("导出失败：" + result.Message, "导出失败",
                            MessageBoxButtons.OK, MessageBoxIcon.Error);
                        break;
                }
            }
        }
    }
}
