-- 金色粒子爆裂：点击处飞出一圈金色粒子，带尾迹
--
-- 可调参数速查：
--   emit_glow(x, y, size, dur, r, g, b, a)   size=光晕半径
--   emit_particle(x, y, angle, speed, gravity, size, r, g, b, a)
--       angle=飞出角度(度)  speed=初速度  gravity=重力  size=粒子大小
function on_click(x, y)
    -- 中心金光：半径 10px，持续 0.25s
    emit_glow(x, y, 10, 0.25, 255, 220, 120, 220)
    -- 一圈金色粒子：24 颗，间隔 15 度，速度 40，重力 30（会下落）
    for i = 1, 24 do
        emit_particle(x, y, i * 15, 40, 30, 3.5, 255, 210, 90, 240)
    end
end
