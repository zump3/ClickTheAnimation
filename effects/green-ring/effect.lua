-- 可调参数速查：
--   emit_glow(x, y, size, dur, r, g, b, a)   size=光晕半径
--   emit_ring(x, y, r0, r1, dur, arcStart, arcSweep, angularVel, r, g, b, a)
--       r0=内半径  r1=外半径  arcStart=弧起始角度  arcSweep=弧覆盖角度  angularVel=旋转速度(度/秒，负值反向)
--   emit_pulse(x, y, r0, r1, dur, r, g, b, a)
--   emit_particle(x, y, angle, speed, gravity, size, r, g, b, a)
function on_click(x, y)
    -- 绿色中心光晕，半径 24px
    emit_glow(x, y, 12 , 0.45, 100, 210, 120, 230)

    -- 旋转光环（绿）：内 5px 外 35px，覆盖 220 度弧，正转 260 度/秒
    emit_ring(x, y, 5, 35, 0.7, 0, 220, 260, 110, 220, 130, 230)

    -- 扩散环：3px 扩散到 30px
    emit_pulse(x, y, 3, 30, 0.55, 120, 220, 130, 210)

    -- 绿白粒子：18 颗，间隔约 20 度，速度 110~180
    for i = 1, 18 do
        local ang = i * 20 + math.random() * 8
        local spd = 50 + math.random() * 35
        emit_particle(x, y, ang, spd, 50, 3, 150, 230, 160, 230)
    end
    -- 白色亮点：半径 12px
    emit_glow(x, y, 12, 0.3, 255, 255, 255, 210)
end
