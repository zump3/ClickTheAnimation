using System;
using System.Drawing;
using System.IO;
using System.Windows.Forms;

namespace EffectEditor
{
    /// <summary>
    /// 特效包 Lua 源码编辑器：选包 → 编辑 effect.lua → 保存写回（引擎 0.5s 内热加载）。
    /// 用于编辑含循环/随机的手写包，绕过可视化命令列表无法无损还原的限制。
    /// </summary>
    public sealed class LuaEditorForm : Form
    {
        private readonly string _effectsDir;
        private readonly ComboBox _cmbPackage = new ComboBox();
        private readonly TextBox _txtLua = new TextBox();
        private readonly Label _lblPath = new Label();
        private string _currentId = "";

        public LuaEditorForm(string effectsDir)
        {
            _effectsDir = effectsDir;

            Text = "编辑特效包源码";
            StartPosition = FormStartPosition.CenterParent;
            ClientSize = new Size(760, 560);
            MinimumSize = new Size(560, 400);

            BuildUi();
            LoadPackageList();
        }

        private void BuildUi()
        {
            var root = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 1, Padding = new Padding(10) };
            root.RowCount = 4;
            root.RowStyles.Add(new RowStyle(SizeType.AutoSize));   // 包选择
            root.RowStyles.Add(new RowStyle(SizeType.AutoSize));   // 路径提示
            root.RowStyles.Add(new RowStyle(SizeType.Percent, 100)); // 源码编辑
            root.RowStyles.Add(new RowStyle(SizeType.AutoSize));   // 按钮

            // 包选择行
            var selRow = new FlowLayoutPanel { Dock = DockStyle.Fill, AutoSize = true, FlowDirection = FlowDirection.LeftToRight, WrapContents = false };
            selRow.Controls.Add(new Label { Text = "特效包:", AutoSize = true, Anchor = AnchorStyles.Left, Margin = new Padding(0, 5, 6, 0) });
            _cmbPackage.DropDownStyle = ComboBoxStyle.DropDownList;
            _cmbPackage.Width = 280;
            _cmbPackage.SelectedIndexChanged += (s, e) => LoadSelected();
            selRow.Controls.Add(_cmbPackage);
            root.Controls.Add(selRow, 0, 0);

            // 路径提示
            _lblPath.AutoSize = true;
            _lblPath.ForeColor = Color.Gray;
            _lblPath.Text = "";
            root.Controls.Add(_lblPath, 0, 1);

            // 源码编辑框
            _txtLua.Multiline = true;
            _txtLua.Dock = DockStyle.Fill;
            _txtLua.ScrollBars = ScrollBars.Both;
            _txtLua.Font = new Font("Consolas", 10.5f);
            _txtLua.AcceptsReturn = true;
            _txtLua.AcceptsTab = true;
            _txtLua.WordWrap = false;
            _txtLua.BackColor = Color.FromArgb(30, 31, 34);
            _txtLua.ForeColor = Color.FromArgb(230, 230, 230);
            root.Controls.Add(_txtLua, 0, 2);

            // 按钮行
            var btnRow = new FlowLayoutPanel { Dock = DockStyle.Fill, AutoSize = true, FlowDirection = FlowDirection.RightToLeft, Margin = new Padding(0, 8, 0, 0) };
            var btnSave = new Button { Text = "保存(&S)", AutoSize = true };
            btnSave.Click += (s, e) => Save();
            var btnReload = new Button { Text = "重新加载", AutoSize = true };
            btnReload.Click += (s, e) => LoadSelected();
            var btnClose = new Button { Text = "关闭", AutoSize = true };
            btnClose.Click += (s, e) => Close();
            var hint = new Label
            {
                Text = "保存后引擎约 0.5 秒内热加载生效。",
                AutoSize = true,
                ForeColor = Color.Gray,
                Anchor = AnchorStyles.Left,
            };
            btnRow.Controls.Add(btnSave);
            btnRow.Controls.Add(btnReload);
            btnRow.Controls.Add(btnClose);
            btnRow.Controls.Add(hint);
            root.Controls.Add(btnRow, 0, 3);

            Controls.Add(root);
            AcceptButton = btnSave;
        }

        private void LoadPackageList()
        {
            _cmbPackage.Items.Clear();
            var ids = PackageEditor.ListPackages(_effectsDir);
            foreach (var id in ids)
            {
                string name = PackageEditor.ReadDisplayName(_effectsDir, id);
                _cmbPackage.Items.Add(new PackageItem(id, name));
            }
            if (_cmbPackage.Items.Count > 0)
                _cmbPackage.SelectedIndex = 0;
        }

        private void LoadSelected()
        {
            if (!(_cmbPackage.SelectedItem is PackageItem item)) return;
            _currentId = item.Id;

            string lua = PackageEditor.ReadLua(_effectsDir, item.Id);
            _txtLua.Text = lua ?? "-- (无法读取 effect.lua)";
            _lblPath.Text = Path.Combine(_effectsDir, item.Id, "effect.lua");
        }

        private void Save()
        {
            if (string.IsNullOrEmpty(_currentId))
            {
                MessageBox.Show("请先选择一个特效包。", "提示", MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            if (!PackageEditor.WriteLua(_effectsDir, _currentId, _txtLua.Text))
            {
                MessageBox.Show("保存失败：无法写入 effect.lua。", "错误", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }

            _lblPath.Text = Path.Combine(_effectsDir, _currentId, "effect.lua");
            MessageBox.Show($"已保存：{_currentId}/effect.lua\n\n引擎约 0.5 秒内热加载生效。", "保存成功",
                MessageBoxButtons.OK, MessageBoxIcon.Information);
        }

        // 下拉项：包 id + 显示名
        private sealed class PackageItem
        {
            public string Id { get; }
            public string Name { get; }

            public PackageItem(string id, string name) { Id = id; Name = name; }

            public override string ToString() => $"{Id}  （{Name}）";
        }
    }
}
