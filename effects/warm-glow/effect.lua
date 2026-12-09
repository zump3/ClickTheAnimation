-- 可调参数速查：
--   emit_glow(x, y, size, dur, r, g, b, a)   size=光晕半径
--   emit_pulse(x, y, r0, r1, dur, r, g, b, a)
--   emit_particle(x, y, angle, speed, gravity, size, r, g, b, a)
function on_click(x, y)
    -- 中心光晕：暖白（象牙白），半径 22px
    emit_glow(x, y, 22, 0.4, 255, 244, 214, 210)

    -- 一圈扩散环：淡绿，6→52px
    emit_pulse(x, y, 6, 52, 0.5, 120, 200, 120, 200)

    -- 零星金色粒子：细碎光尘，10 颗
    for i = 1, 10 do
        local ang = math.random() * 360
        local spd = 60 + math.random() * 80
        emit_particle(x, y, ang, spd, 40, 2.5, 255, 210, 90, 210)
    end
end
