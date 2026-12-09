using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;

namespace EffectEditor
{
    // 预览画布：网格 + 特效实时绘制
    public sealed partial class MainForm
    {
        private struct ActiveFx
        {
            public FxCommand Cmd;
            public PointF Pos;
            public long BornMs;
        }

        private static long NowMs() => DateTimeOffset.UtcNow.ToUnixTimeMilliseconds();

        private void Preview_MouseDown(object sender, MouseEventArgs e)
        {
            // 用当前选中命令（或全部命令）在点击处生成特效
            var born = NowMs();
            var toSpawn = new List<FxCommand>();
            int sel = _lstCommands.SelectedIndex;
            if (sel >= 0 && sel < _commands.Count)
                toSpawn.Add(_commands[sel]);
            else
                toSpawn.AddRange(_commands);

            foreach (var c in toSpawn)
            {
                _activeFx.Add(new ActiveFx { Cmd = c, Pos = new PointF(e.X, e.Y), BornMs = born });
            }
        }

        private void TickPreview()
        {
            long now = NowMs();
            _activeFx.RemoveAll(fx =>
            {
                double dur = fx.Cmd.Duration * 1000.0;
                if (dur <= 0) dur = 400;
                return now - fx.BornMs > dur;
            });
            RefreshPreview();
        }

        private void RefreshPreview()
        {
            var bmp = new Bitmap(Math.Max(1, _preview.Width), Math.Max(1, _preview.Height));
            using (var g = Graphics.FromImage(bmp))
            {
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.Clear(_preview.BackColor);
                DrawGrid(g, bmp.Width, bmp.Height);
                long now = NowMs();
                foreach (var fx in _activeFx)
                    DrawFx(g, fx, now);
            }
            var old = _preview.Image;
            _preview.Image = bmp;
            old?.Dispose();
        }

        // 截图：把预览画布当前帧保存为 PNG
        private void CapturePreview()
        {
            if (_preview.Image == null)
            {
                MessageBox.Show("预览画布还没有内容。先在画布上点击生成特效再截图。", "截图",
                    MessageBoxButtons.OK, MessageBoxIcon.Information);
                return;
            }

            using (var sfd = new SaveFileDialog
            {
                Title = "保存特效预览截图",
                Filter = "PNG 图片 (*.png)|*.png",
                FileName = "effect-preview.png",
            })
            {
                if (sfd.ShowDialog() != DialogResult.OK) return;
                try
                {
                    _preview.Image.Save(sfd.FileName, System.Drawing.Imaging.ImageFormat.Png);
                    MessageBox.Show($"截图已保存到：\n{sfd.FileName}", "截图成功",
                        MessageBoxButtons.OK, MessageBoxIcon.Information);
                }
                catch (Exception ex)
                {
                    MessageBox.Show("保存截图失败：" + ex.Message, "截图失败",
                        MessageBoxButtons.OK, MessageBoxIcon.Error);
                }
            }
        }

        // 预览画布网格参考线（帮助对位）
        private void DrawGrid(Graphics g, int w, int h)
        {
            const int step = 24;
            using (var minor = new Pen(Color.FromArgb(22, 255, 255, 255)))
            using (var major = new Pen(Color.FromArgb(40, 255, 255, 255)))
            {
                for (int x = step; x < w; x += step)
                {
                    g.DrawLine((x % (step * 4)) == 0 ? major : minor, x, 0, x, h);
                }
                for (int y = step; y < h; y += step)
                {
                    g.DrawLine((y % (step * 4)) == 0 ? major : minor, 0, y, w, y);
                }
            }
        }

        // 径向渐变辉光：中心亮、边缘透（复刻引擎 render.h 的 DrawRadialGlow）
        private static void DrawGlow(Graphics g, float cx, float cy, float radius,
                                      Color center, Color edge)
        {
            if (radius <= 0.5f) return;
            using (var path = new GraphicsPath())
            {
                path.AddEllipse(cx - radius, cy - radius, radius * 2, radius * 2);
                using (var brush = new PathGradientBrush(path))
                {
                    brush.CenterColor = center;
                    brush.SurroundColors = new[] { edge };
                    brush.CenterPoint = new PointF(cx, cy);
                    g.FillPath(brush, path);
                }
            }
        }

        // 白芯颜色分级：中心向白色靠拢（复刻引擎 colorGrade）
        private static Color GradeCenter(int r, int g, int b, int alpha, float coreWhite)
        {
            int wr = (int)(r + (255 - r) * coreWhite);
            int wg = (int)(g + (255 - g) * coreWhite);
            int wb = (int)(b + (255 - b) * coreWhite);
            if (alpha < 0) alpha = 0;
            if (alpha > 255) alpha = 255;
            return Color.FromArgb(alpha, wr, wg, wb);
        }

        private void DrawFx(Graphics g, ActiveFx fx, long now)
        {
            var c = fx.Cmd;
            float dur = (float)(c.Duration * 1000.0);
            if (dur <= 0) dur = 400;
            float elapsed = (float)(now - fx.BornMs);
            if (elapsed > dur) return;
            float t = elapsed / dur;   // 0..1
            float x = fx.Pos.X, y = fx.Pos.Y;

            switch (c.Kind)
            {
                case FxCommandKind.Pulse:
                {
                    // 3 圈同心环
                    const int rings = 3;
                    for (int i = 0; i < rings; i++)
                    {
                        float local = t * rings - i;
                        if (local < 0 || local > 1) continue;
                        float r = (float)(c.StartRadius + local * (c.EndRadius - c.StartRadius));
                        int a = (int)(c.Alpha * (1 - local));
                        if (a < 0) a = 0;
                        using (var pen = new Pen(Color.FromArgb(a, c.R, c.G, c.B), 2.4f))
                            g.DrawEllipse(pen, x - r, y - r, r * 2, r * 2);
                    }
                    // 中心白芯闪光（前 15% 亮起又熄灭，复刻引擎）
                    float coreT = t < 0.15f ? t / 0.15f : 0f;
                    if (coreT > 0)
                    {
                        int ca = (int)(c.Alpha * (1 - coreT));
                        float cr = 8 + (1 - coreT) * 10;
                        Color center = GradeCenter(c.R, c.G, c.B, ca, 0.9f);
                        Color edge = Color.FromArgb(0, c.R, c.G, c.B);
                        DrawGlow(g, x, y, cr, center, edge);
                    }
                    break;
                }
                case FxCommandKind.Particle:
                {
                    float rad = (float)(c.Angle * Math.PI / 180.0);
                    float dist = (float)(c.Speed * t);
                    float px = x + (float)Math.Cos(rad) * dist;
                    float py = y + (float)Math.Sin(rad) * dist + 0.5f * (float)c.Gravity * t * t;
                    float sz = (float)(c.Size * (1 - t)) + 0.5f;
                    int a = (int)(c.Alpha * (1 - t));
                    if (a < 0) a = 0;
                    // 发光粒子：径向渐变白芯（复刻引擎）
                    Color center = GradeCenter(c.R, c.G, c.B, a, 0.75f);
                    Color edge = Color.FromArgb(0, c.R, c.G, c.B);
                    DrawGlow(g, px, py, sz, center, edge);
                    break;
                }
                case FxCommandKind.Trail:
                {
                    float fade = 1 - t;
                    int a = (int)(c.Alpha * fade);
                    float r = 4 + t * (float)c.Length * 0.5f;
                    // 中心光点：径向渐变白芯（复刻引擎）
                    Color center = GradeCenter(c.R, c.G, c.B, a, 0.8f);
                    Color edge = Color.FromArgb(0, c.R, c.G, c.B);
                    DrawGlow(g, x, y, r, center, edge);
                    float tail = (float)c.Length * fade;
                    using (var pen = new Pen(Color.FromArgb(a / 2, c.R, c.G, c.B), 3))
                        g.DrawLine(pen, x, y, x, y - tail);
                    break;
                }
                case FxCommandKind.Glow:
                {
                    int a = (int)(c.Alpha * (1 - t) * (1 - t));
                    float r = (float)c.Size * (1 - t * 0.5f);
                    // 径向渐变白芯辉光（复刻引擎发光）
                    Color center = GradeCenter(c.R, c.G, c.B, a, 0.85f);
                    Color edge = Color.FromArgb(0, c.R, c.G, c.B);
                    DrawGlow(g, x, y, r, center, edge);
                    break;
                }
                case FxCommandKind.Petal:
                {
                    // 花瓣：旋转椭圆，随飘移偏移，淡入淡出
                    float fade = (float)(t < 0.15 ? t / 0.15 : (1 - t) / 0.85);
                    if (fade < 0) fade = 0;
                    if (fade > 1) fade = 1;
                    int a = (int)(c.Alpha * fade);

                    float px = x + (float)c.DriftX * t;
                    float py = y + (float)c.DriftY * t;
                    float rot = (float)(c.Angle * Math.PI / 180.0) + (float)c.Spin * t;
                    float L = (float)c.Size;           // 纵轴长（对齐引擎 render.h）
                    float W = L * 0.42f;               // 横轴宽

                    var st = g.Save();
                    g.TranslateTransform(px, py);
                    g.RotateTransform((float)(rot * 180.0 / Math.PI));
                    using (var b = new SolidBrush(Color.FromArgb(a, c.R, c.G, c.B)))
                    {
                        g.FillEllipse(b, -W / 2, -L / 2, W, L);
                        // 中心高光点（对齐引擎 render.h 的比例）
                        using (var hl = new SolidBrush(Color.FromArgb(a / 2, 255, 255, 255)))
                            g.FillEllipse(hl, -W * 0.18f, -L * 0.22f, W * 0.36f, L * 0.28f);
                    }
                    g.Restore(st);
                    break;
                }
                case FxCommandKind.Ring:
                {
                    // 旋转光环：弧段绕中心旋转 + 半径扩散 + 淡出
                    int a = (int)(c.Alpha * (1 - t));
                    if (a < 0) a = 0;
                    float radius = (float)(c.StartRadius + (c.EndRadius - c.StartRadius) * (1 - Math.Pow(1 - t, 3)));
                    float angle = (float)(c.ArcStart + c.AngularVel * c.Duration * t);
                    using (var pen = new Pen(Color.FromArgb(a, c.R, c.G, c.B), 2.6f))
                        g.DrawArc(pen, x - radius, y - radius, radius * 2, radius * 2, angle, (float)c.ArcSweep);
                    // 弧中点柔光：强化「发光弧」质感（对齐引擎 render.h）
                    float midAng = (float)((angle + c.ArcSweep * 0.5) * Math.PI / 180.0);
                    float gx = x + (float)Math.Cos(midAng) * radius;
                    float gy = y + (float)Math.Sin(midAng) * radius;
                    Color rCenter = GradeCenter(c.R, c.G, c.B, a, 0.7f);
                    Color rEdge = Color.FromArgb(0, c.R, c.G, c.B);
                    DrawGlow(g, gx, gy, radius * 0.18f + 3f, rCenter, rEdge);
                    break;
                }
                case FxCommandKind.Text:
                {
                    // 文字：淡入淡出 + 缩放弹出 + 上浮（对齐引擎 render.h 的 Text 分支）
                    float fadeIn = t < 0.15f ? t / 0.15f : 1f;
                    float fadeOut = 1 - t; fadeOut = fadeOut * fadeOut;
                    int a = (int)(c.Alpha * fadeIn * fadeOut);
                    if (a < 0) a = 0;
                    if (string.IsNullOrEmpty(c.Text)) break;

                    // 缩放：前 20% 弹出到 1.0，之后略缩
                    float scale;
                    if (t < 0.2f) { float u = t / 0.2f; scale = 0.6f + 0.4f * (1 - (float)Math.Pow(1 - u, 3)); }
                    else scale = 1.0f - 0.15f * (t - 0.2f) / 0.8f;
                    float fs = (float)c.FontSize * scale;
                    if (fs < 1) fs = 1;

                    // 位置上浮
                    float lift = t < 0.4f ? t / 0.4f : (1 - (t - 0.4f) / 0.6f);
                    if (lift < 0) lift = 0;
                    float ty = y - 8 * lift;

                    var st = g.Save();
                    g.TranslateTransform(x, ty);
                    if (c.Rot != 0) g.RotateTransform((float)c.Rot);
                    using (var font = new Font("Microsoft YaHei", fs, FontStyle.Bold, GraphicsUnit.Pixel))
                    using (var brush = new SolidBrush(Color.FromArgb(a, c.R, c.G, c.B)))
                    using (var fmt = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center })
                    {
                        g.DrawString(c.Text, font, brush, 0, 0, fmt);
                    }
                    g.Restore(st);
                    break;
                }
            }
        }
    }
}
