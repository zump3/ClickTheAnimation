using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Windows.Forms;

namespace EffectEditor
{
    public sealed partial class MainForm : Form
    {
        // --- 包信息控件 ---
        private readonly TextBox _txtId = new TextBox();
        private readonly TextBox _txtName = new TextBox();
        private readonly TextBox _txtAuthor = new TextBox();
        private readonly TextBox _txtVersion = new TextBox();
        private readonly TextBox _txtDesc = new TextBox();

        // --- 命令列表 ---
        private readonly ListBox _lstCommands = new ListBox();
        private readonly List<FxCommand> _commands = new List<FxCommand>();

        // --- 参数编辑控件 ---
        private readonly NumericUpDown[] _numParams = new NumericUpDown[16];
        private readonly Button _btnColor = new Button();
        private readonly TextBox _txtText = new TextBox();

        // --- 预览画布 ---
        private readonly PictureBox _preview = new PictureBox();
        private readonly List<ActiveFx> _activeFx = new List<ActiveFx>();
        private readonly Timer _animTimer = new Timer();

        // --- 状态 ---
        private Color _color = Color.FromArgb(190, 140, 255);
        private bool _loadingParams = false;   // 加载选中命令时置位，避免参数回写

        // --- 引擎设置控件 ---
        private readonly ComboBox _cmbPackage = new ComboBox();
        private readonly CheckBox _chkAutostart = new CheckBox();
        private readonly CheckBox _chkEnabled = new CheckBox();
        private readonly CheckBox _chkPaused = new CheckBox();
        private readonly Label _lblEnginePath = new Label();
        private readonly ToolStripStatusLabel _statusLabel = new ToolStripStatusLabel();

        // 每个命令种类对应的参数：标签 + 参数名（用于映射到 NumericUpDown）
        private static readonly (string label, Action<FxCommand, double> set, Func<FxCommand, double> get)[] ParamDefs =
        {
            ("起始半径", (c, v) => c.StartRadius = v, c => c.StartRadius),
            ("结束半径", (c, v) => c.EndRadius = v, c => c.EndRadius),
            ("角度(度)", (c, v) => c.Angle = v, c => c.Angle),
            ("速度",     (c, v) => c.Speed = v, c => c.Speed),
            ("重力",     (c, v) => c.Gravity = v, c => c.Gravity),
            ("尺寸",     (c, v) => c.Size = v, c => c.Size),
            ("拖尾长度", (c, v) => c.Length = v, c => c.Length),
            ("时长(秒)", (c, v) => c.Duration = v, c => c.Duration),
            ("自转",     (c, v) => c.Spin = v, c => c.Spin),
            ("水平飘移", (c, v) => c.DriftX = v, c => c.DriftX),
            ("垂直飘移", (c, v) => c.DriftY = v, c => c.DriftY),
            ("弧起始角", (c, v) => c.ArcStart = v, c => c.ArcStart),
            ("弧扫角",   (c, v) => c.ArcSweep = v, c => c.ArcSweep),
            ("转速",     (c, v) => c.AngularVel = v, c => c.AngularVel),
            ("字号",     (c, v) => c.FontSize = v, c => c.FontSize),
            ("旋转角",   (c, v) => c.Rot = v, c => c.Rot),
        };

        public MainForm()
        {
            Text = "ClickTheAnimation 特效编辑器";
            StartPosition = FormStartPosition.CenterScreen;
            ClientSize = new Size(1000, 680);
            MinimumSize = new Size(900, 600);

            BuildMenu();
            BuildStatusBar();
            BuildUi();
            InitDefaults();
            LoadEngineConfigSilently();   // 启动时静默加载引擎当前配置（不弹窗）
        }

        // ---------- 菜单栏 ----------
        private void BuildMenu()
        {
            var menu = new MenuStrip();

            var mFile = new ToolStripMenuItem("文件(&F)");
            mFile.DropDownItems.Add(new ToolStripMenuItem("导入特效包(&I)...", null, (s, e) => ImportPackage()));
            mFile.DropDownItems.Add(new ToolStripMenuItem("导出特效包(&E)...", null, (s, e) => ExportPackage()));
            mFile.DropDownItems.Add(new ToolStripSeparator());
            mFile.DropDownItems.Add(new ToolStripMenuItem("保存到引擎(&S)", null, (s, e) => SaveAndGenerate()));
            mFile.DropDownItems.Add(new ToolStripSeparator());
            mFile.DropDownItems.Add(new ToolStripMenuItem("退出(&X)", null, (s, e) => Close()));

            var mTool = new ToolStripMenuItem("工具(&T)");
            mTool.DropDownItems.Add(new ToolStripMenuItem("打开引擎 effects 目录(&O)...", null, (s, e) => OpenEffectsDir()));
            mTool.DropDownItems.Add(new ToolStripMenuItem("编辑特效包源码(&P)...", null, (s, e) => OpenPackageEditor()));
            mTool.DropDownItems.Add(new ToolStripMenuItem("重启引擎(&R)", null, (s, e) => RestartEngine()));
            mTool.DropDownItems.Add(new ToolStripSeparator());
            mTool.DropDownItems.Add(new ToolStripMenuItem("截图预览(&S)...", null, (s, e) => CapturePreview()));
            mTool.DropDownItems.Add(new ToolStripMenuItem("加载当前配置(&L)", null, (s, e) => LoadEngineConfig()));

            var mHelp = new ToolStripMenuItem("帮助(&H)");
            mHelp.DropDownItems.Add(new ToolStripMenuItem("关于(&A)...", null, (s, e) => MessageBox.Show(
                "ClickTheAnimation 特效编辑器\n\n" +
                "通过编辑特效包和引擎参数，配置鼠标点击特效。\n" +
                "保存到引擎后约 0.5 秒内热加载生效，无需重启引擎。\n\n" +
                "ZUMP 制作\n" +
                "联系邮箱：2492393454y@gmail.com",
                "关于", MessageBoxButtons.OK, MessageBoxIcon.Information)));

            menu.Items.Add(mFile);
            menu.Items.Add(mTool);
            menu.Items.Add(mHelp);
            MainMenuStrip = menu;
            Controls.Add(menu);
        }

        // ---------- 状态栏 ----------
        private void BuildStatusBar()
        {
            var status = new StatusStrip();
            _statusLabel.Text = "就绪";
            _statusLabel.Spring = true;
            _statusLabel.TextAlign = System.Drawing.ContentAlignment.MiddleLeft;
            status.Items.Add(_statusLabel);
            Controls.Add(status);
        }

        private void BuildUi()
        {
            // 左侧：包信息 + 命令列表（约 300px 宽）
            var leftPanel = new TableLayoutPanel
            {
                Dock = DockStyle.Left,
                Width = 300,
                Padding = new Padding(10),
                ColumnCount = 1,
            };
            leftPanel.RowCount = 4;
            leftPanel.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            leftPanel.RowStyles.Add(new RowStyle(SizeType.Percent, 55));
            leftPanel.RowStyles.Add(new RowStyle(SizeType.Percent, 45));
            leftPanel.RowStyles.Add(new RowStyle(SizeType.AutoSize));

            // 包信息 GroupBox
            var grpInfo = new GroupBox { Text = "特效包信息", Dock = DockStyle.Fill, AutoSize = true };
            var infoTable = new TableLayoutPanel { Dock = DockStyle.Top, AutoSize = true, ColumnCount = 2, Padding = new Padding(6) };
            infoTable.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 70));
            infoTable.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            AddField(infoTable, "目录名(id)", _txtId);
            AddField(infoTable, "显示名", _txtName);
            AddField(infoTable, "作者", _txtAuthor);
            AddField(infoTable, "版本", _txtVersion);
            _txtDesc.Multiline = true;
            _txtDesc.Height = 50;
            AddField(infoTable, "描述", _txtDesc);
            grpInfo.Controls.Add(infoTable);
            leftPanel.Controls.Add(grpInfo, 0, 0);

            // 命令列表
            var grpCmds = new GroupBox { Text = "命令列表", Dock = DockStyle.Fill };
            var cmdLayout = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 1, Padding = new Padding(6) };
            cmdLayout.RowCount = 2;
            cmdLayout.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            cmdLayout.RowStyles.Add(new RowStyle(SizeType.AutoSize));

            _lstCommands.Dock = DockStyle.Fill;
            _lstCommands.IntegralHeight = false;
            _lstCommands.SelectedIndexChanged += (s, e) => LoadParamsFromSelection();
            cmdLayout.Controls.Add(_lstCommands, 0, 0);

            var btnRow = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true };
            btnRow.Controls.Add(MakeButton("+ 脉冲", () => AddCommand(FxCommandKind.Pulse)));
            btnRow.Controls.Add(MakeButton("+ 粒子", () => AddCommand(FxCommandKind.Particle)));
            btnRow.Controls.Add(MakeButton("+ 拖尾", () => AddCommand(FxCommandKind.Trail)));
            btnRow.Controls.Add(MakeButton("+ 光晕", () => AddCommand(FxCommandKind.Glow)));
            btnRow.Controls.Add(MakeButton("+ 花瓣", () => AddCommand(FxCommandKind.Petal)));
            btnRow.Controls.Add(MakeButton("+ 光环", () => AddCommand(FxCommandKind.Ring)));
            btnRow.Controls.Add(MakeButton("+ 文字", () => AddCommand(FxCommandKind.Text)));
            btnRow.Controls.Add(MakeButton("删除", RemoveSelectedCommand));
            cmdLayout.Controls.Add(btnRow, 0, 1);
            grpCmds.Controls.Add(cmdLayout);
            leftPanel.Controls.Add(grpCmds, 0, 1);

            // 右侧：参数编辑 + 预览
            var rightPanel = new TableLayoutPanel
            {
                Dock = DockStyle.Fill,
                ColumnCount = 1,
                Padding = new Padding(10),
            };
            rightPanel.RowCount = 3;
            rightPanel.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            rightPanel.RowStyles.Add(new RowStyle(SizeType.Percent, 100));
            rightPanel.RowStyles.Add(new RowStyle(SizeType.AutoSize));

            // 参数编辑
            var grpParams = new GroupBox { Text = "参数", Dock = DockStyle.Fill, AutoSize = true };
            var paramTable = new TableLayoutPanel { Dock = DockStyle.Top, AutoSize = true, ColumnCount = 4, Padding = new Padding(6) };
            for (int i = 0; i < 4; i++)
                paramTable.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 25));

            for (int i = 0; i < _numParams.Length; i++)
            {
                var lbl = new Label { Text = ParamDefs[i].label, AutoSize = true, Anchor = AnchorStyles.Left };
                var num = new NumericUpDown
                {
                    Minimum = -100000,
                    Maximum = 100000,
                    DecimalPlaces = 2,
                    Dock = DockStyle.Fill,
                };
                num.ValueChanged += ApplyParamHandler;
                _numParams[i] = num;

                int col = (i % 2) * 2;      // 0 或 2（标签列）
                int row = i / 2;
                paramTable.Controls.Add(lbl, col, row);
                paramTable.Controls.Add(num, col + 1, row);
            }
            grpParams.Controls.Add(paramTable);

            // 文字内容（仅 Text 命令使用）
            var textRow = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true, Padding = new Padding(6, 0, 6, 6) };
            textRow.Controls.Add(new Label { Text = "文字内容:", AutoSize = true, Anchor = AnchorStyles.Left });
            _txtText.Width = 120;
            _txtText.TextChanged += (s, e) => ApplyTextHandler();
            textRow.Controls.Add(_txtText);
            grpParams.Controls.Add(textRow);

            // 颜色选择（独立一行）
            var colorRow = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true, Padding = new Padding(6, 0, 6, 6) };
            colorRow.Controls.Add(new Label { Text = "颜色:", AutoSize = true, Anchor = AnchorStyles.Left });
            _btnColor.Text = "选择颜色";
            _btnColor.AutoSize = true;
            _btnColor.Click += (s, e) => PickColor();
            colorRow.Controls.Add(_btnColor);
            var swatch = new Panel { Width = 32, Height = 20, BackColor = _color, BorderStyle = BorderStyle.FixedSingle };
            colorRow.Controls.Add(swatch);
            grpParams.Controls.Add(colorRow);
            rightPanel.Controls.Add(grpParams, 0, 0);

            // 预览
            var grpPreview = new GroupBox { Text = "预览（点击画布看效果）", Dock = DockStyle.Fill };
            _preview.Dock = DockStyle.Fill;
            _preview.BackColor = Color.FromArgb(24, 26, 30);
            _preview.MouseDown += Preview_MouseDown;
            grpPreview.Controls.Add(_preview);
            rightPanel.Controls.Add(grpPreview, 0, 1);

            // 底部按钮
            var bottomRow = new FlowLayoutPanel { Dock = DockStyle.Top, AutoSize = true, FlowDirection = FlowDirection.RightToLeft };
            bottomRow.Controls.Add(MakeButton("生成并保存", SaveAndGenerate));
            bottomRow.Controls.Add(MakeButton("导入特效包", ImportPackage));
            bottomRow.Controls.Add(MakeButton("导出特效包", ExportPackage));
            bottomRow.Controls.Add(MakeButton("刷新预览", () => RefreshPreview()));
            var lblHint = new Label
            {
                Text = "保存到引擎 effects/ 目录后，引擎约 0.5 秒内热加载生效。",
                AutoSize = true,
                ForeColor = Color.Gray,
            };
            bottomRow.Controls.Add(lblHint);
            rightPanel.Controls.Add(bottomRow, 0, 2);

            // 布局
            var root = new TableLayoutPanel { Dock = DockStyle.Fill, ColumnCount = 2, Padding = new Padding(0) };
            root.ColumnStyles.Add(new ColumnStyle(SizeType.Absolute, 320));
            root.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100));
            root.Controls.Add(leftPanel, 0, 0);
            root.Controls.Add(rightPanel, 1, 0);

            // 用 TabControl 分「特效包编辑」和「引擎设置」两页
            var tabs = new TabControl { Dock = DockStyle.Fill };
            var pageEdit = new TabPage("特效包编辑") { Padding = new Padding(3) };
            pageEdit.Controls.Add(root);
            var pageEngine = BuildEngineSettingsPage();
            tabs.TabPages.Add(pageEdit);
            tabs.TabPages.Add(pageEngine);

            // 中间容器：让 TabControl 填充菜单栏和状态栏之间的空间
            var contentHost = new Panel { Dock = DockStyle.Fill };
            contentHost.Controls.Add(tabs);
            Controls.Add(contentHost);
            contentHost.BringToFront();

            // 动画定时器（约 60fps）
            _animTimer.Interval = 16;
            _animTimer.Tick += (s, e) => TickPreview();
            _animTimer.Start();
        }

        private void AddField(TableLayoutPanel table, string label, Control ctrl)
        {
            int row = table.RowCount++;
            table.RowStyles.Add(new RowStyle(SizeType.AutoSize));
            table.Controls.Add(new Label { Text = label, AutoSize = true, Anchor = AnchorStyles.Left }, 0, row);
            ctrl.Dock = DockStyle.Fill;
            table.Controls.Add(ctrl, 1, row);
        }

        private Button MakeButton(string text, Action onClick)
        {
            var b = new Button { Text = text, AutoSize = true };
            b.Click += (s, e) => onClick();
            return b;
        }
    }
}
