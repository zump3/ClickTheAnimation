// 渲染层：把当前存活的特效画到内存位图（inline，供 main.cpp include）
// 依赖 app_state.h 的全局状态 + fx_render_math.h 的纯函数。
#ifndef RENDER_H
#define RENDER_H

#include <cmath>
#include <vector>
#include <mutex>

typedef unsigned long PROPID;
#include <gdiplus.h>

#include "app_state.h"
#include "fx_render_math.h"
#include "sparkle.h"

// 注意：不用 using namespace Gdiplus，避免与 click_core.h 里的 Effect/Config 冲突
namespace GDIP = Gdiplus;

// ---------------------------------------------------------------------------
// 辉光绘制辅助：用径向渐变替代实心填充，实现「中心亮、边缘透」的辉光。
// centerColor：中心色（通常带白芯）；edgeColor：边缘色（同主题色但 alpha 趋 0）。
// 用 GraphicsPath 加 PathGradientBrush 采样 radialFalloff，逼近柔和的光晕贴图。
// ---------------------------------------------------------------------------
inline void DrawRadialGlow(GDIP::Graphics& g, float cx, float cy, float radius,
                           GDIP::Color centerColor, GDIP::Color edgeColor) {
    if (radius <= 0.5f) return;
    GDIP::GraphicsPath path;
    path.AddEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    GDIP::PathGradientBrush brush(&path);
    brush.SetCenterColor(centerColor);
    int count = 1;
    brush.SetSurroundColors(&edgeColor, &count);
    GDIP::PointF center((GDIP::REAL)cx, (GDIP::REAL)cy);
    brush.SetCenterPoint(center);
    g.FillPath(&brush, &path);
}

// 由 colorGrade 派生中心色：主题色 + 白芯分级。
inline GDIP::Color gradeCenter(int r, int g, int b, int alpha, float falloff, float coreWhite) {
    int cr = colorGrade(r, falloff, coreWhite);
    int cg = colorGrade(g, falloff, coreWhite);
    int cb = colorGrade(b, falloff, coreWhite);
    return GDIP::Color(alpha, cr, cg, cb);
}

// 渲染 Lua 脚本产出的命令（脉冲/粒子/拖尾/光晕/花瓣/光环），按出生时间计算进度并淡出
inline void RenderFxCommands(GDIP::Graphics& g, ULONGLONG tNow) {
    std::vector<ActiveCmd> snapshot;
    { std::lock_guard<std::mutex> lk(g_fxMutex); snapshot = g_fxCmds; }

    const int kPulseRings = 3;   // 一道脉冲拆成 3 圈同心环

    for (const auto& ac : snapshot) {
        const FxCmd& c = ac.cmd;
        float durMs = c.duration * 1000.0f;
        if (durMs <= 0.0f) durMs = 400.0f;
        long long elapsed = (long long)tNow - (long long)ac.bornTick;
        if (elapsed < 0) elapsed = 0;
        if (elapsed > (long long)durMs) continue;
        float t = (float)elapsed / durMs;          // 0..1

        switch (c.type) {
            case CmdType::Pulse: {
                // 多层同心扩散圆环，每圈相位错开、缓动扩散、依次淡出
                // 加中心白芯闪光（点击瞬间的亮点）
                for (int i = 0; i < kPulseRings; ++i) {
                    int a = pulseRingAlpha(c.alpha, t, i, kPulseRings);
                    if (a <= 0) continue;
                    float radius = pulseRingRadius(c.radius, c.endRadius, t, i, kPulseRings);
                    GDIP::Pen pen(GDIP::Color(a, c.r, c.g, c.b), 2.4f);
                    g.DrawEllipse(&pen, c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f);
                }
                // 中心闪光：前 15% 迅速亮起又熄灭的白芯光晕
                float coreT = (t < 0.15f) ? (t / 0.15f) : 0.0f;
                if (coreT > 0.0f) {
                    int ca = (int)(c.alpha * (1.0f - coreT));
                    float cr = 8.0f + (1.0f - coreT) * 10.0f;
                    GDIP::Color center = gradeCenter(c.r, c.g, c.b, ca, 1.0f, 0.9f);
                    GDIP::Color edge(c.r, c.g, c.b, 0);
                    DrawRadialGlow(g, c.x, c.y, cr, center, edge);
                }
                break;
            }
            case CmdType::Particle: {
                // 粒子：沿角度飞散 + 重力下坠，带短尾迹；发光体用径向渐变白芯
                Pt pos = particlePos(c.x, c.y, c.angle, c.speed, c.gravity, t);
                float fade = 1.0f - t;
                int a = (int)(c.alpha * fade); if (a < 0) a = 0;
                float sz = c.size * fade + 0.5f; if (sz < 0.5f) sz = 0.5f;
                // 尾迹线（沿速度反方向回退）
                float tailLen = c.speed * 0.06f;   // 尾迹长度与速度相关
                if (tailLen > 0.0f) {
                    Pt s = particleTailStart(c.x, c.y, c.angle, c.speed, c.gravity, t, tailLen);
                    GDIP::Pen pen(GDIP::Color(a / 2, c.r, c.g, c.b), 1.6f);
                    g.DrawLine(&pen, s.x, s.y, pos.x, pos.y);
                }
                // 发光粒子：白芯 → 彩色 → 透明径向渐变
                GDIP::Color center = gradeCenter(c.r, c.g, c.b, a, 1.0f, 0.75f);
                GDIP::Color edge(c.r, c.g, c.b, 0);
                DrawRadialGlow(g, pos.x, pos.y, sz, center, edge);
                break;
            }
            case CmdType::Trail: {
                // 光点拖尾：中心光点（径向辉光白芯）+ 向上短拖尾
                float fade = 1.0f - t;
                int a = (int)(c.alpha * fade); if (a < 0) a = 0;
                float r = 4.0f + t * c.len * 0.5f;
                GDIP::Color center = gradeCenter(c.r, c.g, c.b, a, 1.0f, 0.8f);
                GDIP::Color edge(c.r, c.g, c.b, 0);
                DrawRadialGlow(g, c.x, c.y, r, center, edge);
                float tail = c.len * fade;
                GDIP::Pen pen(GDIP::Color(a / 2, c.r, c.g, c.b), 3.0f);
                g.DrawLine(&pen, c.x, c.y, c.x, c.y - tail);
                break;
            }
            case CmdType::Glow: {
                // 光晕：中心白芯亮点 + 径向辉光，二次淡出快速消散 + 略微收缩
                int a = glowAlpha(c.alpha, t);
                if (a <= 0) break;
                float r = glowRadius(c.size, t);
                // 白芯 → 主题色 → 透明的径向渐变（发光核心）
                GDIP::Color center = gradeCenter(c.r, c.g, c.b, a, 1.0f, 0.85f);
                GDIP::Color edge(c.r, c.g, c.b, 0);
                DrawRadialGlow(g, c.x, c.y, r, center, edge);
                break;
            }
            case CmdType::Petal: {
                // 樱花花瓣：旋转 + 飘落 + 淡出。用椭圆近似花瓣，绕中心旋转后填充。
                int a = petalAlpha(c.alpha, t);
                if (a <= 0) break;
                Pt p = petalPos(c.x, c.y, c.driftX, c.driftY, t);
                float rot = petalRot(c.rot0, c.spin, t);

                GDIP::GraphicsState st = g.Save();
                g.TranslateTransform(p.x, p.y);
                g.RotateTransform(rot * 180.0f / 3.14159265f);   // 弧度 → 度
                float L = c.size;
                float W = c.size * 0.42f;
                GDIP::SolidBrush b(GDIP::Color(a, c.r, c.g, c.b));
                g.FillEllipse(&b, -W / 2.0f, -L / 2.0f, W, L);
                int hl = a / 2; if (hl < 0) hl = 0;
                GDIP::SolidBrush hlBrush(GDIP::Color(hl, 255, 255, 255));
                g.FillEllipse(&hlBrush, -W * 0.18f, -L * 0.22f, W * 0.36f, L * 0.28f);
                g.Restore(st);
                break;
            }
            case CmdType::Ring: {
                // 旋转光环：弧段绕中心旋转 + 半径扩散 + 淡出；加中心辉光点缀
                int a = ringAlpha(c.alpha, t);
                if (a <= 0) break;
                float radius = ringRadius(c.radius, c.endRadius, t);
                float angle = ringAngle(c.arcStart, c.angularVel, c.duration * t);
                GDIP::Pen pen(GDIP::Color(a, c.r, c.g, c.b), 2.6f);
                g.DrawArc(&pen, c.x - radius, c.y - radius, radius * 2.0f, radius * 2.0f,
                          angle, c.arcSweep);
                // 弧段扫过处的柔光：在弧中点放一个小的径向辉光，强化「发光弧」
                float midAng = (angle + c.arcSweep * 0.5f) * 3.14159265f / 180.0f;
                float gx = c.x + std::cos(midAng) * radius;
                float gy = c.y + std::sin(midAng) * radius;
                GDIP::Color center = gradeCenter(c.r, c.g, c.b, a, 1.0f, 0.7f);
                GDIP::Color edge(c.r, c.g, c.b, 0);
                DrawRadialGlow(g, gx, gy, radius * 0.18f + 3.0f, center, edge);
                break;
            }
            case CmdType::Text: {
                // 文字：在点击点绘制 UTF-8 字符/字符串。
                int a = textAlpha(c.alpha, t);
                if (a <= 0 || c.text.empty()) break;
                Pt p = textPos(c.x, c.y, t);
                float scale = textScale(t);
                float fs = c.fontSize * scale;
                if (fs < 1.0f) fs = 1.0f;

                // UTF-8 → 宽字符
                std::wstring ws;
                ws.reserve(c.text.size());
                int wlen = MultiByteToWideChar(CP_UTF8, 0, c.text.c_str(), -1, nullptr, 0);
                if (wlen > 1) {
                    ws.resize((size_t)wlen - 1);
                    MultiByteToWideChar(CP_UTF8, 0, c.text.c_str(), -1, &ws[0], wlen);
                }
                if (ws.empty()) break;

                GDIP::GraphicsState st = g.Save();
                g.TranslateTransform(p.x, p.y);
                if (c.rot != 0.0f) g.RotateTransform(c.rot);

                GDIP::FontFamily ff(L"Microsoft YaHei");
                GDIP::Font font(&ff, fs, GDIP::FontStyleBold, GDIP::UnitPixel);
                GDIP::SolidBrush brush(GDIP::Color(a, c.r, c.g, c.b));
                GDIP::StringFormat fmt;
                fmt.SetAlignment(GDIP::StringAlignmentCenter);
                fmt.SetLineAlignment(GDIP::StringAlignmentCenter);
                GDIP::RectF layout(-fs, -fs, fs * 2.0f, fs * 2.0f);
                g.DrawString(ws.c_str(), -1, &font, layout, &fmt, &brush);
                g.Restore(st);
                break;
            }
        }
    }
}

// 渲染一帧：Lua 命令特效 + 星芒闪光，画到内存位图后交给 hdc。
// 内置特效（波纹/粒子/拖尾）已移除，引擎只跑 Lua 特效包。
inline void RenderFrame(HDC hdc, int w, int h) {
    GDIP::Bitmap bmp(w, h, PixelFormat32bppPARGB);
    GDIP::Graphics g(&bmp);
    g.Clear(GDIP::Color(0, 0, 0, 0));
    g.SetSmoothingMode(GDIP::SmoothingModeAntiAlias);
    g.SetCompositingMode(GDIP::CompositingModeSourceOver);

    ULONGLONG tNow = fxTime();

    // 绘制 Lua 脚本产出的命令特效（若脚本可用）
    if (g_luaAvailable) {
        RenderFxCommands(g, tNow);
    }

    // 绘制星芒闪光（独立层，与粒子/光环解耦，点击瞬间叠加）
    RenderSparkles(g, tNow);

    GDIP::Graphics screen(hdc);
    screen.DrawImage(&bmp, 0, 0, w, h);
}

// 分层窗口更新：把渲染结果通过 UpdateLayeredWindow 上屏
inline void UpdateLayered(HWND hwnd, HDC hdcScreen, int w, int h) {
    HDC hdcMem = CreateCompatibleDC(hdcScreen);
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* pBits = nullptr;
    HBITMAP hbm = CreateDIBSection(hdcMem, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    HGDIOBJ old = SelectObject(hdcMem, hbm);
    RenderFrame(hdcMem, w, h);
    POINT ptSrc = {0, 0}; SIZE size = {w, h}; POINT ptDst = {0, 0};
    BLENDFUNCTION blend = {};
    blend.BlendOp = AC_SRC_OVER; blend.SourceConstantAlpha = 255; blend.AlphaFormat = AC_SRC_ALPHA;
    UpdateLayeredWindow(hwnd, hdcScreen, nullptr, &size, hdcMem, &ptSrc, 0, &blend, ULW_ALPHA);
    SelectObject(hdcMem, old); DeleteObject(hbm); DeleteDC(hdcMem);
}

#endif
