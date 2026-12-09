-- 水墨：点击处灰阶光环晕染扩散 + 墨色粒子飘散。
-- 用灰阶色（r=g=b）模拟水墨浓淡。
--
-- 可调参数速查：
--   emit_glow(x, y, size, dur, r, g, b, a)   size=光晕半径
--   emit_pulse(x, y, r0, r1, dur, r, g, b, a)   r0=起始半径  r1=结束半径
--   emit_particle(x, y, angle, speed, gravity, size, r, g, b, a)
function on_click(x, y)
    -- 墨色中心晕染（深灰）：半径 22px
    emit_glow(x, y, 11, 0.5, 80, 80, 85, 200)

    -- 灰阶扩散环（浓→淡）：内层 6→60px 较深，外层 8→74px 较浅
    emit_pulse(x, y, 3, 30, 0.6, 120, 120, 125, 190)
    emit_pulse(x, y, 4, 38, 0.75, 170, 170, 175, 160)

    -- 墨点飘散：14 颗，灰阶 60~180 随机
    for i = 1, 14 do
        local ang = math.random() * 360
        local spd = 25 + math.random() * 35
        local gray = math.floor(60 + math.random() * 120)
        emit_particle(x, y, ang, spd, 30, 3, gray, gray, gray + 5, 190)
    end
end
