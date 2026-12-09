using System;
using System.Drawing;
using System.Windows.Forms;

namespace EffectEditor
{
    // 命令列表操作 + 参数面板 <-> 命令 + 颜色选择
    public sealed partial class MainForm
    {
        private void InitDefaults()
        {
            _txtId.Text = "my-effect";
            _txtName.Text = "我的特效";
            _txtAuthor.Text = "me";
            _txtVersion.Text = "1.0";
            _txtDesc.Text = "";
            _color = Color.FromArgb(190, 140, 255);

            // 预置一个示例脉冲命令，方便上手
            AddCommand(FxCommandKind.Pulse);
            _lstCommands.SelectedIndex = 0;
        }

        // ---------- 命令列表操作 ----------
        private void AddCommand(FxCommandKind kind)
        {
            var c = new FxCommand { Kind = kind };
            // 按种类给一个合理的默认颜色
            c.R = _color.R; c.G = _color.G; c.B = _color.B; c.Alpha = 240;
            switch (kind)
            {
                case FxCommandKind.Pulse:
                    c.StartRadius = 6; c.EndRadius = 70; c.Duration = 0.5; break;
                case FxCommandKind.Particle:
                    c.Angle = 0; c.Speed = 140; c.Gravity = 80; c.Size = 3.5; c.Duration = 0.6; break;
                case FxCommandKind.Trail:
                    c.Length = 24; c.Duration = 0.4; break;
                case FxCommandKind.Glow:
                    c.Size = 14; c.Duration = 0.3; break;
                case FxCommandKind.Petal:
                    c.Size = 14; c.Duration = 1.2;
                    c.Angle = 0; c.Spin = 6; c.DriftX = 0; c.DriftY = -30; break;
                case FxCommandKind.Ring:
                    c.StartRadius = 12; c.EndRadius = 60; c.Duration = 0.7;
                    c.ArcStart = 0; c.ArcSweep = 90; c.AngularVel = 180; break;
                case FxCommandKind.Text:
                    c.Text = "中"; c.FontSize = 24; c.Duration = 0.8; c.Rot = 0; break;
            }
            _commands.Add(c);
            _lstCommands.Items.Add(Describe(c));
            _lstCommands.SelectedIndex = _lstCommands.Items.Count - 1;
        }

        private void RemoveSelectedCommand()
        {
            int idx = _lstCommands.SelectedIndex;
            if (idx < 0 || idx >= _commands.Count) return;
            _commands.RemoveAt(idx);
            _lstCommands.Items.RemoveAt(idx);
            if (_commands.Count > 0)
                _lstCommands.SelectedIndex = Math.Min(idx, _commands.Count - 1);
        }

        private string Describe(FxCommand c)
        {
            string kindName;
            switch (c.Kind)
            {
                case FxCommandKind.Pulse: kindName = "脉冲"; break;
                case FxCommandKind.Particle: kindName = "粒子"; break;
                case FxCommandKind.Trail: kindName = "拖尾"; break;
                case FxCommandKind.Glow: kindName = "光晕"; break;
                case FxCommandKind.Petal: kindName = "花瓣"; break;
                case FxCommandKind.Ring: kindName = "光环"; break;
                case FxCommandKind.Text: kindName = "文字"; break;
                default: kindName = "?"; break;
            }
            return $"{kindName}  RGB({c.R},{c.G},{c.B})";
        }

        // ---------- 参数面板 <-> 命令 ----------
        private void LoadParamsFromSelection()
        {
            int idx = _lstCommands.SelectedIndex;
            if (idx < 0 || idx >= _commands.Count) return;
            var c = _commands[idx];

            // 置位标志，避免设置 Value 时触发回写
            _loadingParams = true;
            for (int i = 0; i < _numParams.Length; i++)
                _numParams[i].Value = ClampToNum(ParamDefs[i].get(c));
            _loadingParams = false;

            _color = Color.FromArgb(255, c.R, c.G, c.B);
            UpdateSwatch();
            _txtText.Text = c.Text ?? "";
        }

        private void ApplyParamHandler(object sender, EventArgs e)
        {
            if (_loadingParams) return;
            var num = (NumericUpDown)sender;
            for (int i = 0; i < _numParams.Length; i++)
            {
                if (_numParams[i] == num) { ApplyParam(i, (double)num.Value); break; }
            }
        }

        private void ApplyParam(int paramIdx, double value)
        {
            int idx = _lstCommands.SelectedIndex;
            if (idx < 0 || idx >= _commands.Count) return;
            var c = _commands[idx];
            ParamDefs[paramIdx].set(c, value);
            // 更新列表里的描述
            _lstCommands.Items[idx] = Describe(c);
        }

        private void ApplyTextHandler()
        {
            int idx = _lstCommands.SelectedIndex;
            if (idx < 0 || idx >= _commands.Count) return;
            _commands[idx].Text = _txtText.Text;
            _lstCommands.Items[idx] = Describe(_commands[idx]);
        }

        private void PickColor()
        {
            using (var dlg = new ColorDialog { Color = _color, FullOpen = true })
            {
                if (dlg.ShowDialog() == DialogResult.OK)
                {
                    _color = dlg.Color;
                    UpdateSwatch();
                    int idx = _lstCommands.SelectedIndex;
                    if (idx >= 0 && idx < _commands.Count)
                    {
                        _commands[idx].R = _color.R;
                        _commands[idx].G = _color.G;
                        _commands[idx].B = _color.B;
                        _lstCommands.Items[idx] = Describe(_commands[idx]);
                    }
                }
            }
        }

        private void UpdateSwatch()
        {
            // 找颜色色块更新（简单起见，直接改 _btnColor 背景）
            _btnColor.BackColor = _color;
        }

        private static decimal ClampToNum(double v)
        {
            if (v < -100000) v = -100000;
            if (v > 100000) v = 100000;
            return (decimal)Math.Round(v, 2);
        }
    }
}
