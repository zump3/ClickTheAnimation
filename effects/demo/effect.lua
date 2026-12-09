-- 演示特效脚本：点击处发出波纹 + 一圈粒子 + 中心光晕
--
-- 可调参数速查：
--   emit_pulse(x, y, r0, r1, dur, r, g, b, a)
--       r0=起始半径  r1=结束半径(扩散到多大)  dur=持续时间(秒)  r/g/b=颜色  a=透明度(0~255)
--   emit_particle(x, y, angle, speed, gravity, size, r, g, b, a)
--       angle=飞出角度(度)  speed=初速度  gravity=重力(下落加速度)  size=粒子大小
--   emit_glow(x, y, size, dur, r, g, b, a)
--       size=光晕半径
function on_click(x, y)
    -- 一圈扩散波纹：起始 4px 扩散到 20px，持续 0.42s，淡青蓝
    emit_pulse(x, y, 4, 20, 0.42, 150, 235, 255, 255)
    -- 一圈粒子：18 颗，间隔 20 度均匀散开，金色
    for i = 1, 18 do
        emit_particle(x, y, i * 20, 60, 60, 3, 255, 210, 90, 230)
    end
    -- 中心白光：半径 8px，持续 0.3s
    emit_glow(x, y, 8, 0.3, 255, 255, 255, 200)
end
