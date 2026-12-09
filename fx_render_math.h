// 渲染数学纯函数库：把特效渲染中用到的几何/缓动/渐变计算抽成纯函数，
// 供 main.cpp 的 GDI+ 渲染层和 test 共用，使「观感逻辑」可单测。
// 无 Win32/GDI+ 依赖。
#ifndef FX_RENDER_MATH_H
#define FX_RENDER_MATH_H

#include <cmath>

// ---------------------------------------------------------------------------
// 缓动曲线（输入 t ∈ [0,1]，输出 ∈ [0,1]）
// ---------------------------------------------------------------------------
// 三次缓出：先快后慢，适合扩散类动画（涟漪、光晕）
inline float easeOutCubic(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float u = 1.0f - t;
    return 1.0f - u * u * u;
}

// 二次缓出：更柔和的先快后慢，适合粒子飞行距离
inline float easeOutQuad(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return 1.0f - (1.0f - t) * (1.0f - t);
}

// 五次缓出：比三次更陡，扩散「甩出去」的爆发感更强，适合光晕/光环的半径扩散
inline float easeOutQuint(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float u = 1.0f - t;
    return 1.0f - u * u * u * u * u;
}

// ---------------------------------------------------------------------------
// 径向发光衰减：把「实心色块」升级为「中心亮、边缘透」的辉光采样。
// dist ∈ [0, radius]，返回 [0,1] 的亮度权重：中心 1，越靠近边缘越接近 0。
// falloff 越大边缘衰减越陡（辉光收得越紧），越小辉光铺得越开。
// ---------------------------------------------------------------------------
inline float radialFalloff(float dist, float radius, float falloff = 2.0f) {
    if (radius <= 1e-4f) return 0.0f;
    float u = dist / radius;
    if (u <= 0.0f) return 1.0f;
    if (u >= 1.0f) return 0.0f;
    float w = 1.0f - u;
    if (falloff <= 0.0f) falloff = 2.0f;
    // 用幂控制衰减曲线：falloff=2 为二次平滑衰减，越大越快
    float v = std::pow(w, falloff);
    if (v < 0.0f) v = 0.0f;
    return v;
}

// ---------------------------------------------------------------------------
// 颜色分级：「白芯 → 彩色 → 透明」的核心。
// 输入：主题色通道 base（0-255）、位置亮度 falloff（radialFalloff 的结果，0-1）、
//       白芯强度 coreWhite（0-1，越大中心越亮越白）。
// 返回：分级后的该通道值（0-255）。
// 原理：中心（falloff≈1）向白色靠拢（越亮越白），中段保持主题色，边缘（falloff≈0）归零透明。
// ---------------------------------------------------------------------------
inline int colorGrade(int base, float falloff, float coreWhite) {
    if (falloff < 0.0f) falloff = 0.0f;
    if (falloff > 1.0f) falloff = 1.0f;
    if (coreWhite < 0.0f) coreWhite = 0.0f;
    if (coreWhite > 1.0f) coreWhite = 1.0f;
    // 中心白芯：向 255 靠拢，靠得越近越白
    float whiten = falloff * falloff * coreWhite;
    float v = (float)base * (1.0f - whiten) + 255.0f * whiten;
    // 边缘衰减：整体亮度随 falloff 走（透明感由 alpha 层处理，这里只做亮度）
    v *= falloff;
    if (v < 0.0f) v = 0.0f;
    if (v > 255.0f) v = 255.0f;
    return (int)(v + 0.5f);
}

// ---------------------------------------------------------------------------
// 叠加混合（Additive）：发光元素叠加时 RGB 直接相加、封顶 255，
// 实现「亮部叠加过曝发白」的辉光效果（普通 alpha 是相消，叠加是相叠）。
// 纯函数便于单测，渲染层用它在发光通道里合并像素。
// ---------------------------------------------------------------------------
inline int additiveChannel(int a, int b) {
    int s = a + b;
    if (s > 255) s = 255;
    if (s < 0) s = 0;
    return s;
}

// ---------------------------------------------------------------------------
// 星芒（十字闪光）透明度：瞬间亮起后极快衰减，营造「闪光爆闪」。
// t ∈ [0,1]，前 10% 快速爬升，之后按 (1-t)^3 锐减。
// ---------------------------------------------------------------------------
inline int sparkleAlpha(int baseAlpha, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float rise = (t < 0.10f) ? (t / 0.10f) : 1.0f;
    float decay = 1.0f - t;
    decay = decay * decay * decay;   // (1-t)^3 锐减
    int a = (int)(baseAlpha * rise * decay);
    if (a < 0) a = 0;
    return a;
}

// ---------------------------------------------------------------------------
// 脉冲（Pulse）：多层同心环扩散
// 一个脉冲命令在视觉上拆成 ringCount 圈同心环，每圈相位错开、依次扩散淡出。
// ringIdx 从 0 到 ringCount-1；返回该圈的当前半径。
// ---------------------------------------------------------------------------
inline float pulseRingRadius(float r0, float r1, float t, int ringIdx, int ringCount) {
    if (ringCount < 1) ringCount = 1;
    // 每圈的时间区间被压缩，相位错开：第 ringIdx 圈滞后 ringIdx/ringCount
    float local = t * (float)ringCount - (float)ringIdx;
    if (local < 0.0f) local = 0.0f;
    if (local > 1.0f) local = 1.0f;
    float eased = easeOutCubic(local);
    return r0 + (r1 - r0) * eased;
}

// 返回该圈在时刻 t 的透明度（0-255），已应用相位与淡出。
inline int pulseRingAlpha(int baseAlpha, float t, int ringIdx, int ringCount) {
    if (ringCount < 1) ringCount = 1;
    float local = t * (float)ringCount - (float)ringIdx;
    if (local < 0.0f || local > 1.0f) return 0;   // 该圈尚未出现或已消失
    float fade = 1.0f - local;
    int a = (int)(baseAlpha * fade);
    if (a < 0) a = 0;
    return a;
}

// ---------------------------------------------------------------------------
// 粒子（Particle）：沿角度飞散 + 重力下坠，带短尾迹
// ---------------------------------------------------------------------------
// 粒子在时刻 t 的中心位置（角度用度）。
struct Pt { float x, y; };

inline Pt particlePos(float x, float y, float angleDeg, float speed, float gravity, float t) {
    float ang = angleDeg * 3.14159265f / 180.0f;
    float dist = speed * t;                       // 速度 * 时间
    Pt p;
    p.x = x + std::cos(ang) * dist;
    p.y = y + std::sin(ang) * dist + 0.5f * gravity * t * t;
    return p;
}

// 粒子尾迹的起点（沿速度反方向回退一段距离），用于画短拖尾线。
inline Pt particleTailStart(float x, float y, float angleDeg, float speed, float gravity, float t, float tailLen) {
    float ang = angleDeg * 3.14159265f / 180.0f;
    // 速度方向（含重力影响后的瞬时方向近似为初速度方向 + 重力下偏）
    float vx = std::cos(ang) * speed;
    float vy = std::sin(ang) * speed + gravity * t;
    float vlen = std::sqrt(vx * vx + vy * vy);
    if (vlen < 1e-3f) { Pt s; s.x = x; s.y = y; return s; }
    // 归一化后沿反方向回退 tailLen
    Pt s;
    s.x = x - (vx / vlen) * tailLen;
    s.y = y - (vy / vlen) * tailLen;
    return s;
}

// ---------------------------------------------------------------------------
// 光晕（Glow）：中心亮点，快速淡出
// ---------------------------------------------------------------------------
// 光晕透明度随进度快速衰减（用平方，让光晕瞬间亮起后迅速消散）。
inline int glowAlpha(int baseAlpha, float t) {
    float fade = 1.0f - t;
    fade = fade * fade;                           // 二次淡出，更快消散
    int a = (int)(baseAlpha * fade);
    if (a < 0) a = 0;
    return a;
}

// 光晕当前半径：随时间略微收缩
inline float glowRadius(float size, float t) {
    return size * (1.0f - 0.4f * t);
}

// ---------------------------------------------------------------------------
// 樱花花瓣（Petal）：旋转飘落淡出
// ---------------------------------------------------------------------------
// 花瓣中心位置：从点击点出发，沿漂移方向线性移动，垂直方向带轻微重力下坠感。
inline Pt petalPos(float x, float y, float driftX, float driftY, float t) {
    Pt p;
    p.x = x + driftX * t;
    p.y = y + driftY * t + 28.0f * t * t;   // 叠加轻微抛物线下坠
    return p;
}

// 花瓣当前旋转角（弧度）：初始角 + 自转 * 时间。
inline float petalRot(float rot0, float spin, float t) {
    return rot0 + spin * t;
}

// 花瓣透明度：前段渐显、后段淡出（用正弦包络，营造「冒出又消散」的柔和感）。
inline int petalAlpha(int baseAlpha, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    // 前 15% 淡入，之后随 (1-t)^1.5 淡出
    float fadeIn = (t < 0.15f) ? (t / 0.15f) : 1.0f;
    float fadeOut = 1.0f - t;
    fadeOut = fadeOut * std::sqrt(fadeOut);   // (1-t)^1.5
    int a = (int)(baseAlpha * fadeIn * fadeOut);
    if (a < 0) a = 0;
    return a;
}

// ---------------------------------------------------------------------------
// 旋转光环（Ring）：弧段环绕中心旋转 + 半径扩散 + 淡出
// ---------------------------------------------------------------------------
// 光环当前半径：从 r0 扩散到 r1，缓出。
inline float ringRadius(float r0, float r1, float t) {
    return r0 + (r1 - r0) * easeOutCubic(t);
}

// 光环当前起始角（度）：初始角 + 自转速度 * 时间（秒）。
// 传入 elapsedSec 为该命令已播放的秒数（t * duration）。
inline float ringAngle(float arcStartDeg, float angularVelDeg, float elapsedSec) {
    return arcStartDeg + angularVelDeg * elapsedSec;
}

// 光环透明度：线性淡出。
inline int ringAlpha(int baseAlpha, float t) {
    float fade = 1.0f - t;
    if (fade < 0.0f) fade = 0.0f;
    int a = (int)(baseAlpha * fade);
    if (a < 0) a = 0;
    return a;
}

// ---------------------------------------------------------------------------
// 文字（Text）：在点击点绘制一个字符/字符串
// ---------------------------------------------------------------------------
// 文字透明度：前段淡入、后段淡出（柔和出现又消散）。
inline int textAlpha(int baseAlpha, float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float fadeIn = (t < 0.15f) ? (t / 0.15f) : 1.0f;
    float fadeOut = 1.0f - t;
    fadeOut = fadeOut * fadeOut;             // 二次淡出
    int a = (int)(baseAlpha * fadeIn * fadeOut);
    if (a < 0) a = 0;
    return a;
}

// 文字缩放：点击瞬间轻微放大后稳定（弹出感），随后随淡出略缩。
inline float textScale(float t) {
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    // 前 20% 从 0.6 弹到 1.0（略过冲到 1.08），之后平缓收缩
    if (t < 0.2f) {
        float u = t / 0.2f;
        return 0.6f + 0.4f * easeOutCubic(u);
    }
    return 1.0f - 0.15f * (t - 0.2f) / 0.8f;
}

// 文字垂直位移：从点击点轻微上浮后落下，营造「拍下又弹起」感。
inline Pt textPos(float x, float y, float t) {
    Pt p;
    p.x = x;
    // 前 40% 上浮 8px，之后回落
    float lift = (t < 0.4f) ? (t / 0.4f) : (1.0f - (t - 0.4f) / 0.6f);
    if (lift < 0.0f) lift = 0.0f;
    p.y = y - 8.0f * lift;
    return p;
}

#endif
