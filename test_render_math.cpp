// 渲染数学纯函数库测试
// 只测「可观察到的渲染行为」：缓动单调、脉冲多层环相位、粒子位置/尾迹、光晕淡出。
#include "fx_render_math.h"
#include <cstdio>
#include <cmath>

static int g_fail = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("  [FAIL] %s\n", msg); ++g_fail; } \
    else { printf("  [ok]   %s\n", msg); } \
} while (0)

static bool nearf(float a, float b, float eps = 1e-3f) {
    return std::fabs(a - b) < eps;
}

int main() {
    printf("=== fx_render_math tests ===\n");

    // 1. 缓动曲线端点与单调性
    {
        CHECK(nearf(easeOutCubic(0.0f), 0.0f), "easeOutCubic(0) = 0");
        CHECK(nearf(easeOutCubic(1.0f), 1.0f), "easeOutCubic(1) = 1");
        CHECK(easeOutCubic(0.5f) > 0.5f, "easeOutCubic 先快后慢 (t=0.5 时输出 > 0.5)");
        CHECK(nearf(easeOutQuad(0.0f), 0.0f), "easeOutQuad(0) = 0");
        CHECK(nearf(easeOutQuad(1.0f), 1.0f), "easeOutQuad(1) = 1");
    }

    // 2. 脉冲多层环：相位错开，第一圈最先扩散、最后一圈最晚
    {
        // t=0.2 时，第0圈已有明显半径，第2圈还没开始
        float r0 = pulseRingRadius(8, 56, 0.2f, 0, 3);
        float r2 = pulseRingRadius(8, 56, 0.2f, 2, 3);
        CHECK(r0 > 8.0f, "ring0 在 t=0.2 已扩散 (r>r0)");
        CHECK(nearf(r2, 8.0f), "ring2 在 t=0.2 尚未出现 (r==r0)");

        // 结束时所有环都到达结束半径
        float rEnd = pulseRingRadius(8, 56, 1.0f, 2, 3);
        CHECK(nearf(rEnd, 56.0f), "ring2 在 t=1 到达结束半径");

        // 透明度：环还没到时 alpha=0
        CHECK(pulseRingAlpha(255, 0.1f, 2, 3) == 0, "ring2 未出现时 alpha=0");
        // 环正在扩散时 alpha>0（t=0.15 时第0圈 local=0.45，正在扩散）
        CHECK(pulseRingAlpha(255, 0.15f, 0, 3) > 0, "ring0 扩散中 alpha>0");
        // 环播完后 alpha=0（t=0.5 时第0圈 local=1.5 已结束）
        CHECK(pulseRingAlpha(255, 0.5f, 0, 3) == 0, "ring0 播完后 alpha=0");
    }

    // 3. 粒子位置：无重力时沿角度直线飞散
    {
        // 角度 0°（向右），无重力，t=1 时 x 位移 = speed
        Pt p = particlePos(0, 0, 0.0f, 100.0f, 0.0f, 1.0f);
        CHECK(nearf(p.x, 100.0f), "粒子无重力向右飞 speed*t");
        CHECK(nearf(p.y, 0.0f, 1e-2f), "粒子无重力 y 不变");

        // 重力下坠：t=1 时 y 增加 0.5*g
        Pt pg = particlePos(0, 0, 0.0f, 100.0f, 60.0f, 1.0f);
        CHECK(nearf(pg.y, 30.0f), "粒子重力下坠 0.5*g*t^2");
    }

    // 4. 粒子尾迹起点：在速度反方向
    {
        // 向右飞，尾迹起点应在当前位置左侧
        Pt s = particleTailStart(0, 0, 0.0f, 100.0f, 0.0f, 1.0f, 10.0f);
        CHECK(s.x < 0.0f, "尾迹起点在速度反方向 (x<0)");
        CHECK(nearf(s.y, 0.0f, 1e-2f), "无重力时尾迹起点 y=0");

        // 零速度不崩
        Pt z = particleTailStart(0, 0, 0.0f, 0.0f, 0.0f, 1.0f, 10.0f);
        CHECK(nearf(z.x, 0.0f) && nearf(z.y, 0.0f), "零速度尾迹起点=原点(不崩)");
    }

    // 5. 光晕淡出：二次衰减，起点满 alpha，终点 0
    {
        CHECK(glowAlpha(255, 0.0f) == 255, "光晕 t=0 alpha 满");
        CHECK(glowAlpha(255, 1.0f) == 0, "光晕 t=1 alpha=0");
        // 二次淡出比线性更快：t=0.5 时 alpha 应 < 127（线性的一半）
        CHECK(glowAlpha(255, 0.5f) < 127, "光晕二次淡出快于线性 (t=0.5 alpha<127)");
    }

    // 6. 光晕半径：随时间收缩
    {
        CHECK(nearf(glowRadius(16.0f, 0.0f), 16.0f), "光晕 t=0 半径=size");
        CHECK(glowRadius(16.0f, 1.0f) < 16.0f, "光晕 t=1 半径收缩");
    }

    // 7. 樱花花瓣：位置沿漂移 + 轻微下坠，旋转随时间累加，透明度先入后出
    {
        // 无漂移时，仅重力下坠分量（t=1 下坠 28px）
        Pt p0 = petalPos(0, 0, 0.0f, 0.0f, 1.0f);
        CHECK(nearf(p0.x, 0.0f), "花瓣无水平漂移 x=0");
        CHECK(nearf(p0.y, 28.0f), "花瓣 t=1 下坠 28px");

        // 有漂移时线性累加
        Pt p1 = petalPos(10, 20, 30.0f, -40.0f, 0.5f);
        CHECK(nearf(p1.x, 10 + 15.0f), "花瓣水平漂移线性累加");
        CHECK(nearf(p1.y, 20 - 20.0f + 7.0f), "花瓣垂直漂移+下坠叠加");

        // 旋转角随时间线性累加
        CHECK(nearf(petalRot(0.5f, 2.0f, 1.0f), 2.5f), "花瓣旋转=初始角+自转*t");

        // 透明度：起点渐入（t=0 为 0），中点渐出，终点为 0
        CHECK(petalAlpha(255, 0.0f) == 0, "花瓣 t=0 淡入起点 alpha=0");
        CHECK(petalAlpha(255, 1.0f) == 0, "花瓣 t=1 淡出终点 alpha=0");
        int mid = petalAlpha(255, 0.5f);
        CHECK(mid > 0 && mid < 255, "花瓣中途 alpha 在 (0,255)");
    }

    // 8. 旋转光环：半径扩散、角度随时间旋转、透明度线性淡出
    {
        // 半径从 r0 扩散到 r1，缓出
        CHECK(nearf(ringRadius(12.0f, 60.0f, 0.0f), 12.0f), "光环 t=0 半径=r0");
        CHECK(nearf(ringRadius(12.0f, 60.0f, 1.0f), 60.0f), "光环 t=1 半径=r1");
        CHECK(ringRadius(12.0f, 60.0f, 0.5f) > 36.0f, "光环缓出 t=0.5 半径>中点 (先快后慢)");

        // 角度：初始角 + 转速 * 时间（度）
        CHECK(nearf(ringAngle(0.0f, 180.0f, 1.0f), 180.0f), "光环 1 秒旋转 180°");
        CHECK(nearf(ringAngle(45.0f, -90.0f, 2.0f), -135.0f), "光环逆时针旋转（负转速）");
        CHECK(nearf(ringAngle(10.0f, 360.0f, 0.0f), 10.0f), "光环 t=0 角度=初始角");

        // 透明度：线性淡出
        CHECK(ringAlpha(255, 0.0f) == 255, "光环 t=0 alpha 满");
        CHECK(ringAlpha(255, 1.0f) == 0, "光环 t=1 alpha=0");
        int aMid = ringAlpha(200, 0.5f);
        CHECK(aMid == 100, "光环线性淡出 t=0.5 alpha=一半");
        CHECK(ringAlpha(200, 1.5f) == 0, "光环 t>1 alpha=0（不越界）");
    }

    // 9. 五次缓出：比三次更陡，t=0.5 时输出 > easeOutCubic(0.5)
    {
        CHECK(nearf(easeOutQuint(0.0f), 0.0f), "easeOutQuint(0) = 0");
        CHECK(nearf(easeOutQuint(1.0f), 1.0f), "easeOutQuint(1) = 1");
        CHECK(easeOutQuint(0.5f) > easeOutCubic(0.5f), "easeOutQuint 比 easeOutCubic 更陡 (t=0.5 输出更大)");
    }

    // 10. 径向发光衰减：中心 1、边缘 0、越靠近边缘越低
    {
        CHECK(nearf(radialFalloff(0.0f, 10.0f), 1.0f), "径向衰减中心=1");
        CHECK(nearf(radialFalloff(10.0f, 10.0f), 0.0f), "径向衰减边缘=0");
        CHECK(nearf(radialFalloff(20.0f, 10.0f), 0.0f), "径向衰减超出半径=0");
        float mid = radialFalloff(5.0f, 10.0f);   // 半径中点
        CHECK(mid > 0.0f && mid < 1.0f, "径向衰减中点亮度在 (0,1)");
        CHECK(radialFalloff(3.0f, 10.0f) > radialFalloff(7.0f, 10.0f), "径向衰减单调递减（近亮远暗）");
        // falloff 越大衰减越陡：同一点，高 falloff 更暗
        CHECK(radialFalloff(6.0f, 10.0f, 4.0f) < radialFalloff(6.0f, 10.0f, 1.5f), "高 falloff 边缘衰减更陡");
    }

    // 11. 颜色分级：中心白芯向 255 靠拢、边缘归零、coreWhite=0 保持主题色
    {
        // 中心（falloff=1）强白芯 → 通道接近 255
        int center = colorGrade(150, 1.0f, 1.0f);
        CHECK(center > 150, "白芯中心通道高于主题色");
        // 无白芯时中心保持主题色
        CHECK(nearf((float)colorGrade(150, 1.0f, 0.0f), 150.0f), "coreWhite=0 中心保持主题色");
        // 边缘（falloff=0）归零
        CHECK(colorGrade(150, 0.0f, 0.8f) == 0, "边缘 falloff=0 通道归零");
        // 单调：falloff 越高（越靠中心）越亮
        CHECK(colorGrade(150, 0.8f, 0.6f) >= colorGrade(150, 0.4f, 0.6f), "颜色分级随 falloff 单调不减");
        // 不越界
        CHECK(colorGrade(255, 1.0f, 1.0f) <= 255, "颜色分级封顶 255");
        CHECK(colorGrade(0, 0.0f, 1.0f) >= 0, "颜色分级下限 0");
    }

    // 12. 叠加混合与星芒：加法封顶、星芒快速爆闪
    {
        CHECK(additiveChannel(100, 100) == 200, "加法混合 100+100=200");
        CHECK(additiveChannel(200, 100) == 255, "加法混合封顶 255");
        CHECK(additiveChannel(0, 0) == 0, "加法混合 0+0=0");
        CHECK(sparkleAlpha(255, 0.0f) == 0, "星芒 t=0 未亮起 alpha=0");
        CHECK(sparkleAlpha(255, 1.0f) == 0, "星芒 t=1 熄灭 alpha=0");
        int mid = sparkleAlpha(255, 0.5f);
        CHECK(mid > 0 && mid < 255, "星芒中途 alpha 在 (0,255)");
        // 星芒比线性衰减更快：t=0.5 时 alpha 应 < 线性的一半
        CHECK(sparkleAlpha(255, 0.5f) < 127, "星芒衰减快于线性 (t=0.5 alpha<127)");
    }

    // 13. 文字（Text）：淡入淡出、缩放弹出、位置上浮
    {
        CHECK(textAlpha(255, 0.0f) == 0, "文字 t=0 淡入起点 alpha=0");
        CHECK(textAlpha(255, 1.0f) == 0, "文字 t=1 淡出终点 alpha=0");
        int mid = textAlpha(255, 0.5f);
        CHECK(mid > 0 && mid < 255, "文字中途 alpha 在 (0,255)");

        // 缩放：起点 <1（弹出感），t=0.2 附近达到 1.0
        CHECK(textScale(0.0f) < 1.0f, "文字起点缩放 <1（弹出）");
        CHECK(nearf(textScale(0.2f), 1.0f), "文字 t=0.2 缩放到 1.0");
        CHECK(textScale(0.5f) < 1.0f, "文字后段略缩");

        // 位置：前段上浮（y 减小），t=0 与 t=1 都回到原始 y
        Pt p0 = textPos(100, 200, 0.0f);
        Pt pMid = textPos(100, 200, 0.2f);
        Pt pEnd = textPos(100, 200, 1.0f);
        CHECK(nearf(p0.x, 100.0f) && nearf(p0.y, 200.0f), "文字 t=0 位置=点击点");
        CHECK(pMid.y < 200.0f, "文字前段上浮 (y 减小)");
        CHECK(nearf(pEnd.y, 200.0f), "文字 t=1 回落到点击点");
    }

    printf("\n=== %s (%d failure(s)) ===\n", g_fail == 0 ? "ALL PASSED" : "FAILED", g_fail);
    return g_fail;
}
