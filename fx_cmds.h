// 命令原语层：Lua 脚本通过 emit_* 函数输出的「绘图命令」。
// 纯逻辑、无 GDI+/Win32 依赖，可独立单测。
// 引擎负责把命令翻译成真正的绘制；脚本只声明「要什么」。
#ifndef FX_CMDS_H
#define FX_CMDS_H

#include <vector>
#include <string>
#include <cstdint>

// 命令类型
enum class CmdType {
    Pulse,      // 扩散圆环（波纹）
    Particle,   // 单个粒子
    Trail,      // 光点拖尾
    Glow,       // 光晕（中心亮点）
    Petal,      // 樱花花瓣（旋转飘落淡出）
    Ring,       // 旋转光环（弧段，可绕中心旋转、扩散淡出）
    Text,       // 文字（画出一个 UTF-8 字符/字符串）
};

// 一个绘图命令
struct FxCmd {
    CmdType type;
    float   x = 0.0f;
    float   y = 0.0f;
    // 通用参数（按类型使用子集）
    float   radius     = 0.0f;   // Pulse: 起始半径
    float   endRadius  = 0.0f;   // Pulse: 结束半径
    float   duration   = 0.0f;   // 动画时长(秒)
    float   angle      = 0.0f;   // Particle: 发射角度(度)
    float   speed      = 0.0f;   // Particle: 初速度(px/s)
    float   gravity    = 0.0f;   // Particle: 重力加速度(px/s^2)
    float   size       = 0.0f;   // Particle/Glow: 尺寸；Petal: 花瓣长度
    float   len        = 0.0f;   // Trail: 拖尾长度
    float   spin       = 0.0f;   // Petal: 自转速度（弧度/秒）
    float   driftX     = 0.0f;   // Petal: 水平飘移量（px，随时间线性累计）
    float   driftY     = 0.0f;   // Petal: 垂直飘移量（px，随时间线性累计）
    float   rot0       = 0.0f;   // Petal: 初始旋转角（弧度）
    float   arcStart   = 0.0f;   // Ring: 弧段起始角（度）
    float   arcSweep   = 90.0f;  // Ring: 弧段扫过角度（度，可 360 成整环）
    float   angularVel = 0.0f;   // Ring: 自转速度（度/秒，可正可负）
    float   fontSize   = 0.0f;   // Text: 字号（px，约等于字符高度）
    float   rot        = 0.0f;   // Text: 旋转角（度）
    std::string text;            // Text: 要绘制的文字内容（UTF-8）
    int     r = 255, g = 255, b = 255;
    int     alpha = 255;         // 初始透明度 0-255
};

// 命令队列（引擎每帧渲染后清空，脚本每帧重新生成）
struct FxCommandBuffer {
    std::vector<FxCmd> commands;
    int budget = 4096;   // 每帧命令上限，防止脚本刷爆引擎

    void reset() { commands.clear(); }

    // 超预算则拒绝（静默丢弃，保证引擎不卡死）
    bool push(const FxCmd& c) {
        if ((int)commands.size() >= budget) return false;
        commands.push_back(c);
        return true;
    }

    bool pushPulse(float x, float y, float r0, float r1, float dur, int cr, int cg, int cb, int a) {
        FxCmd c; c.type = CmdType::Pulse; c.x = x; c.y = y;
        c.radius = r0; c.endRadius = r1; c.duration = dur;
        c.r = cr; c.g = cg; c.b = cb; c.alpha = a; return push(c);
    }
    bool pushParticle(float x, float y, float angleDeg, float speed, float gravity, float size, int cr, int cg, int cb, int a) {
        FxCmd c; c.type = CmdType::Particle; c.x = x; c.y = y;
        c.angle = angleDeg; c.speed = speed; c.gravity = gravity; c.size = size;
        c.r = cr; c.g = cg; c.b = cb; c.alpha = a; return push(c);
    }
    bool pushTrail(float x, float y, float len, float dur, int cr, int cg, int cb, int a) {
        FxCmd c; c.type = CmdType::Trail; c.x = x; c.y = y;
        c.len = len; c.duration = dur; c.r = cr; c.g = cg; c.b = cb; c.alpha = a; return push(c);
    }
    bool pushGlow(float x, float y, float size, float dur, int cr, int cg, int cb, int a) {
        FxCmd c; c.type = CmdType::Glow; c.x = x; c.y = y;
        c.size = size; c.duration = dur; c.r = cr; c.g = cg; c.b = cb; c.alpha = a; return push(c);
    }
    bool pushPetal(float x, float y, float size, float dur, float angleDeg, float spin,
                   float driftX, float driftY, int cr, int cg, int cb, int a) {
        FxCmd c; c.type = CmdType::Petal; c.x = x; c.y = y;
        c.size = size; c.duration = dur;
        c.rot0 = angleDeg * 3.14159265f / 180.0f;   // 度 → 弧度
        c.spin = spin;
        c.driftX = driftX; c.driftY = driftY;
        c.r = cr; c.g = cg; c.b = cb; c.alpha = a; return push(c);
    }
    bool pushRing(float x, float y, float r0, float r1, float dur,
                  float arcStartDeg, float arcSweepDeg, float angularVelDeg,
                  int cr, int cg, int cb, int a) {
        FxCmd c; c.type = CmdType::Ring; c.x = x; c.y = y;
        c.radius = r0; c.endRadius = r1; c.duration = dur;
        c.arcStart = arcStartDeg; c.arcSweep = arcSweepDeg; c.angularVel = angularVelDeg;
        c.r = cr; c.g = cg; c.b = cb; c.alpha = a; return push(c);
    }
    bool pushText(float x, float y, const std::string& s, float fontSize, float dur,
                  float rotDeg, int cr, int cg, int cb, int a) {
        FxCmd c; c.type = CmdType::Text; c.x = x; c.y = y;
        c.text = s; c.fontSize = fontSize; c.duration = dur;
        c.rot = rotDeg; c.r = cr; c.g = cg; c.b = cb; c.alpha = a; return push(c);
    }
};

#endif
