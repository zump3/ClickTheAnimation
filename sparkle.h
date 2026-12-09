// 星芒闪光层：独立的点击星芒特效（米字闪光），与粒子/光环完全解耦。
// 启动时用 GDI+ 现画一张星芒位图缓存进内存（不读磁盘、不依赖外部 PNG），
// 每帧对存活的星芒事件 DrawImage 缩放淡出。纯增量，不碰现有粒子系统。
#ifndef SPARKLE_H
#define SPARKLE_H

#include <cmath>
#include <vector>
#include <mutex>

typedef unsigned long PROPID;
#include <gdiplus.h>

#include "app_state.h"
#include "fx_render_math.h"

namespace GDIP = Gdiplus;

// 星芒位图缓存：惰性烘焙一次，进程内复用。
struct SparkleTex {
    GDIP::Bitmap* bmp = nullptr;
    int           size = 0;   // 位图边长（正方形）
};

// 全局缓存（定义在 main.cpp）
extern SparkleTex g_sparkleTex;

// 惰性烘焙星芒位图：中心径向白芯辉光 + 两条对角十字光条（旋转 45°），
// 用 32bpp ARGB 位图，边缘透明。size 建议 64~128（越大越平滑）。
inline void bakeSparkleTexture(SparkleTex& tex, int size) {
    if (tex.bmp && tex.size == size) return;   // 已缓存同尺寸，跳过
    delete tex.bmp;
    tex.bmp = new GDIP::Bitmap(size, size, PixelFormat32bppPARGB);
    tex.size = size;

    GDIP::Graphics g(tex.bmp);
    g.Clear(GDIP::Color(0, 0, 0, 0));
    g.SetSmoothingMode(GDIP::SmoothingModeAntiAlias);
    g.SetCompositingMode(GDIP::CompositingModeSourceOver);

    float c = size * 0.5f;          // 中心
    float R = size * 0.5f;          // 半径

    // 1) 中心径向辉光（白芯 → 透明），用 PathGradientBrush
    {
        GDIP::GraphicsPath path;
        path.AddEllipse(0.0f, 0.0f, (float)size, (float)size);
        GDIP::PathGradientBrush brush(&path);
        brush.SetCenterColor(GDIP::Color(255, 255, 255, 255));
        GDIP::Color edge(0, 255, 255, 255);
        int count = 1;
        brush.SetSurroundColors(&edge, &count);
        GDIP::PointF cpt(c, c);
        brush.SetCenterPoint(cpt);
        g.FillPath(&brush, &path);
    }

    // 2) 两条对角十字光条：水平 + 垂直 + 两条 45° 斜条，组成「米」字
    // 每条光条是细长的径向渐变（中心亮、两端透明），用窄椭圆近似。
    float longArm  = R * 1.0f;      // 长臂长度
    float armWidth = size * 0.09f;  // 光条宽度（越细越锐利）
    const float armAngles[4] = { 0.0f, 90.0f, 45.0f, -45.0f };
    for (int i = 0; i < 4; ++i) {
        float ang = armAngles[i] * 3.14159265f / 180.0f;
        float dx = std::cos(ang), dy = std::sin(ang);
        (void)dx; (void)dy;   // 方向角只用于 RotateTransform，dx/dy 仅作说明
        // 一条臂 = 中心向两侧各延伸 longArm 的窄椭圆
        GDIP::GraphicsState st = g.Save();
        g.TranslateTransform(c, c);
        g.RotateTransform(armAngles[i]);
        GDIP::GraphicsPath apath;
        apath.AddEllipse(-longArm, -armWidth, longArm * 2.0f, armWidth * 2.0f);
        GDIP::PathGradientBrush abrush(&apath);
        abrush.SetCenterColor(GDIP::Color(230, 255, 255, 255));
        GDIP::Color aedge(0, 255, 255, 255);
        int ac = 1;
        abrush.SetSurroundColors(&aedge, &ac);
        GDIP::PointF acpt(0.0f, 0.0f);
        abrush.SetCenterPoint(acpt);
        g.FillPath(&abrush, &apath);
        g.Restore(st);
    }
}

// 绘制一个星芒：在 (cx, cy) 处按 scale 缩放、alpha 透明度贴出烘焙位图。
inline void DrawSparkle(GDIP::Graphics& g, const SparkleTex& tex,
                        float cx, float cy, float scale, int alpha) {
    if (!tex.bmp || tex.size <= 0 || alpha <= 0 || scale <= 0.01f) return;
    float s = tex.size * scale;
    GDIP::ImageAttributes ia;
    GDIP::ColorMatrix cm = {
        1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
    };
    ia.SetColorMatrix(&cm);
    GDIP::RectF dst(cx - s * 0.5f, cy - s * 0.5f, s, s);
    g.DrawImage(tex.bmp, dst, 0.0f, 0.0f, (float)tex.size, (float)tex.size,
                GDIP::UnitPixel, &ia);
}

// 渲染所有存活的星芒事件：按出生时间计算爆闪进度（sparkleAlpha 锐减），
// 从 click 点快速放大 + 淡出。
inline void RenderSparkles(GDIP::Graphics& g, ULONGLONG tNow) {
    std::vector<Sparkle> snapshot;
    { std::lock_guard<std::mutex> lk(g_sparkleMutex); snapshot = g_sparkles; }

    for (const auto& s : snapshot) {
        long long elapsed = (long long)tNow - (long long)s.bornTick;
        if (elapsed < 0) elapsed = 0;
        if (elapsed > (long long)kSparkleDurationMs) continue;
        float t = (float)elapsed / (float)kSparkleDurationMs;   // 0..1
        int a = sparkleAlpha(255, t);
        if (a <= 0) continue;
        // 从 0.4 放大到 1.6 倍，营造「爆开」感
        float scale = 0.4f + t * 1.2f;
        DrawSparkle(g, g_sparkleTex, (float)s.x, (float)s.y, scale, a);
    }
}

#endif
