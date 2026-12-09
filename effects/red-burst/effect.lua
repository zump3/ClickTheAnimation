-- 可调参数速查：
--   emit_glow(x, y, size, dur, r, g, b, a)   size=光晕半径
--   emit_ring(x, y, r0, r1, dur, arcStart, arcSweep, angularVel, r, g, b, a)
--       r0=内半径  r1=外半径  arcStart=弧起始角度  arcSweep=弧覆盖角度  angularVel=旋转速度(度/秒，负值反向)
--   emit_pulse(x, y, r0, r1, dur, r, g, b, a)
--   emit_particle(x, y, angle, speed, gravity, size, r, g, b, a)
function on_click(x, y)
    -- 中心红色高亮光晕：半径 26px
    emit_glow(x, y, 13, 0.45, 255, 120, 110, 235)

    -- 金色旋转光环（弧段绕中心旋转）：内层覆盖 150 度正转，外层覆盖 150 度反转
    emit_ring(x, y, 5, 37, 0.7, 0, 150, 220, 255, 210, 90, 230)
    emit_ring(x, y, 6, 40, 0.85, 180, 150, -260, 255, 200, 80, 190)

    -- 一圈扩散环（红）：6→66px
    emit_pulse(x, y, 3, 33, 0.6, 255, 90, 90, 220)

    -- 金色粒子爆发：26 颗均匀散开，速度 130~220
    for i = 1, 26 do
        local ang = i * (360 / 26)
        local spd = 65 + math.random() * 45
        emit_particle(x, y, ang, spd, 70, 3.5, 255, 210, 90, 240)
    end

    -- 红色拖尾点缀：6 颗高速红粒子
    for i = 1, 6 do
        local ang = math.random() * 360
        emit_particle(x, y, ang, 100, 50, 4, 255, 100, 100, 200)
    end
end
