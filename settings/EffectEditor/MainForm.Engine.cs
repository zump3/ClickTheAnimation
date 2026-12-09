using System;
using System.IO;
using System.Drawing;
using System.Windows.Forms;

namespace EffectEditor
{
    // 引擎设置页、配置读写、便捷操作
    public sealed partial class MainForm
    {
        // ==================== 引擎设置页 ====================

        // 构建「引擎设置」标签页：直接读写引擎 config.ini，引擎 0.5s 内轮询热加载。
        private TabPage BuildEngineSettingsPage()
        {
            var page = new TabPage("引擎设置") { Padding = new Padding(12), AutoScroll = true };

            // 外层用垂直 FlowLayoutPanel 容纳多个分组，顶部引擎位置 + 底部操作按钮
            var outer = new FlowLayoutPanel
            {
                Dock = DockStyle.Top,
                AutoSize = true,
                FlowDirection = FlowDirection.TopDown,
                WrapContents = false,
                Padding = new Padding(0),
            };

            // ---- 引擎位置提示 ----
            var pathRow = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true, FlowDirection = FlowDirection.LeftToRight, WrapContents = false, Padding = new Padding(0, 0, 0, 8) };
            pathRow.Controls.Add(new Label { Text = "引擎位置：", AutoSize = true, Anchor = AnchorStyles.Left, ForeColor = Color.Gray });
            _lblEnginePath.Text = "（未找到引擎）";
            _lblEnginePath.AutoSize = true;
            _lblEnginePath.ForeColor = Color.Gray;
            _lblEnginePath.Anchor = AnchorStyles.Left;
            pathRow.Controls.Add(_lblEnginePath);
            outer.Controls.Add(pathRow);

            // ============ 分组：特效包（引擎唯一特效来源） ============
            var grpPackage = new GroupBox
            {
                Text = "特效包",
                Dock = DockStyle.Top,
                AutoSize = true,
                Width = 560,
                Padding = new Padding(10),
            };
            var packageTable = new TableLayoutPanel { Dock = DockStyle.Top, AutoSize = true, ColumnCount = 2, Padding = new Padding(6) };
            packageTable.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 110));
            packageTable.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));

            var packageHint = new Label
            {
                Text = "特效包用 Lua 脚本定义，参数在脚本内写死；选择后引擎即使用该包。",
                AutoSize = true,
                ForeColor = Color.Gray,
                Anchor = AnchorStyles.Left,
                Margin = new Padding(0, 0, 0, 6),
            };
            packageTable.SetColumnSpan(packageHint, 2);
            packageTable.Controls.Add(packageHint, 0, 0);

            int pr = 1;
            packageTable.Controls.Add(new Label { Text = "特效包", AutoSize = true, Anchor = AnchorStyles.Left }, 0, pr);
            _cmbPackage.DropDownStyle = ComboBoxStyle.DropDownList;
            _cmbPackage.Dock = DockStyle.Fill;
            packageTable.Controls.Add(_cmbPackage, 1, pr); pr++;

            grpPackage.Controls.Add(packageTable);
            outer.Controls.Add(grpPackage);

            // ============ 分组：通用开关（对所有特效生效） ============
            var grpCommon = new GroupBox
            {
                Text = "通用开关",
                Dock = DockStyle.Top,
                AutoSize = true,
                Width = 560,
                Padding = new Padding(10),
            };
            var commonTable = new TableLayoutPanel { Dock = DockStyle.Top, AutoSize = true, ColumnCount = 1, Padding = new Padding(6) };

            _chkEnabled.Text = "启用特效";
            _chkEnabled.AutoSize = true;
            _chkEnabled.Anchor = AnchorStyles.Left;
            commonTable.Controls.Add(_chkEnabled, 0, 0);

            _chkAutostart.Text = "开机自启";
            _chkAutostart.AutoSize = true;
            _chkAutostart.Anchor = AnchorStyles.Left;
            commonTable.Controls.Add(_chkAutostart, 0, 1);

            _chkPaused.Text = "暂停特效";
            _chkPaused.AutoSize = true;
            _chkPaused.Anchor = AnchorStyles.Left;
            commonTable.Controls.Add(_chkPaused, 0, 2);

            grpCommon.Controls.Add(commonTable);
            outer.Controls.Add(grpCommon);

            // ---- 操作按钮 ----
            var btnRow = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true, Margin = new Padding(0, 10, 0, 0) };
            btnRow.Controls.Add(MakeButton("加载当前配置", LoadEngineConfig));
            btnRow.Controls.Add(MakeButton("保存到引擎", SaveEngineConfig));
            btnRow.Controls.Add(new Label
            {
                Text = "保存后引擎约 0.5 秒内自动生效（无需重启）。",
                AutoSize = true,
                ForeColor = Color.Gray,
                Anchor = AnchorStyles.Left,
            });
            outer.Controls.Add(btnRow);

            page.Controls.Add(outer);
            return page;
        }

        // 找引擎 config.ini 路径（与引擎 exe 同目录）
        private static string FindConfigPath() => PathUtils.FindConfigPath();

        // 扫描引擎 effects 目录下的特效包，填充包下拉
        private void RefreshPackageList()
        {
            _cmbPackage.Items.Clear();
            _cmbPackage.Items.Add("（无特效）");   // 空 package = 无特效包，点击无效果

            string effectsDir = FindEffectsDir();
            if (!string.IsNullOrEmpty(effectsDir))
            {
                foreach (var id in PathUtils.ListPackages(effectsDir))
                    _cmbPackage.Items.Add(id);
            }
        }

        // 从引擎 config.ini 加载到界面
        private void LoadEngineConfig()
        {
            LoadEngineConfigSilently();
            MessageBox.Show("已从引擎加载当前配置。", "加载成功",
                MessageBoxButtons.OK, MessageBoxIcon.Information);
        }

        // 静默加载（不弹窗），供启动时和按钮共用
        private void LoadEngineConfigSilently()
        {
            string path = FindConfigPath();
            _lblEnginePath.Text = path;
            var cfg = ConfigIo.Load(path);

            _chkAutostart.Checked = cfg.Autostart;
            _chkEnabled.Checked = cfg.Enabled;
            _chkPaused.Checked = cfg.Paused;
            _statusLabel.Text = "引擎配置已加载：" + path;

            // 包下拉：先刷新列表，再选中当前包
            RefreshPackageList();
            int pkgSel = 0;   // 默认「（无特效）」
            if (!string.IsNullOrEmpty(cfg.Package))
            {
                for (int i = 1; i < _cmbPackage.Items.Count; i++)
                {
                    if ((string)_cmbPackage.Items[i] == cfg.Package) { pkgSel = i; break; }
                }
            }
            _cmbPackage.SelectedIndex = pkgSel;
        }

        // 把界面值写回引擎 config.ini
        private void SaveEngineConfig()
        {
            var cfg = new EngineConfig
            {
                Autostart = _chkAutostart.Checked,
                Enabled = _chkEnabled.Checked,
                Paused = _chkPaused.Checked,
                Package = _cmbPackage.SelectedIndex > 0 ? (string)_cmbPackage.SelectedItem : "",
            };

            string path = FindConfigPath();
            ConfigIo.Save(path, cfg);
            _lblEnginePath.Text = path;
            _statusLabel.Text = "已保存到：" + path;

            MessageBox.Show($"已保存到：\n{path}\n\n引擎约 0.5 秒内自动生效。", "保存成功",
                MessageBoxButtons.OK, MessageBoxIcon.Information);
        }

        // ---------- 自定义颜色 ----------
        // ---------- 便捷操作 ----------
        // 在资源管理器中打开引擎 effects 目录
        private void OpenEffectsDir()
        {
            string effectsDir = FindEffectsDir();
            if (string.IsNullOrEmpty(effectsDir))
            {
                MessageBox.Show("未找到引擎的 effects 目录。\n请先通过「导入特效包」或「生成并保存」选择一次。",
                    "提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }
            try
            {
                System.Diagnostics.Process.Start("explorer.exe", "\"" + effectsDir + "\"");
            }
            catch (Exception ex)
            {
                MessageBox.Show("打开目录失败：" + ex.Message, "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        // 打开特效包源码编辑器（手动选包，直接改 effect.lua）
        private void OpenPackageEditor()
        {
            string effectsDir = FindEffectsDir();
            if (string.IsNullOrEmpty(effectsDir))
            {
                MessageBox.Show("未找到引擎的 effects 目录。\n请先通过「导入特效包」或「生成并保存」选择一次。",
                    "提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            using (var editor = new LuaEditorForm(effectsDir))
            {
                editor.ShowDialog(this);
            }
        }

        // 重启引擎（结束现有进程，若设置了开机自启或手动启动则重新拉起 exe）
        private void RestartEngine()
        {
            string exePath = FindEngineExe();
            if (string.IsNullOrEmpty(exePath))
            {
                MessageBox.Show("未找到引擎程序 ClickTheAnimation.exe。", "错误",
                    MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }

            // 结束现有引擎进程
            try
            {
                foreach (var proc in System.Diagnostics.Process.GetProcessesByName("ClickTheAnimation"))
                {
                    try { proc.Kill(); } catch { /* ignore */ }
                }
            }
            catch { /* ignore */ }

            // 重新启动
            try
            {
                System.Diagnostics.Process.Start(exePath);
                _statusLabel.Text = "引擎已重启：" + exePath;
            }
            catch (Exception ex)
            {
                MessageBox.Show("重启引擎失败：" + ex.Message, "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        // 找引擎 exe 路径：从设置器 exe 目录向上逐层搜索（覆盖 bin/Debug/net8.0-windows 等深层嵌套）
        private static string FindEngineExe() => PathUtils.FindEngineExe();

        private static int Clamp(int v, int min, int max) => ConfigIo.Clamp(v, min, max);
    }
}
