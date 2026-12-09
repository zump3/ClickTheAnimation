-- 星尘：点击处洒落一圈淡蓝/白色小星点，缓缓飘散淡出。
--
-- 可调参数速查：
--   emit_glow(x, y, size, dur, r, g, b, a)   size=光晕半径
--   emit_particle(x, y, angle, speed, gravity, size, r, g, b, a)
--       angle=飞出角度(度)  speed=初速度  gravity=重力(小则飘得久)  size=粒子大小
function on_click(x, y)
    -- 中心淡蓝光：半径 6px
    emit_glow(x, y, 6, 0.35, 220, 235, 255, 200)

    -- 一圈细碎星点，速度慢、重力小，飘散感
    -- 想改星点数量：改下面的 20
    for i = 1, 20 do
        local ang = i * 18 + math.random() * 10
        local spd = 15 + math.random() * 25   -- 速度 15~40（很慢，缓缓飘散）
        -- 淡蓝到白之间随机
        local r = math.floor(210 + math.random() * 45)
        local g = math.floor(225 + math.random() * 30)
        local b = 255
        emit_particle(x, y, ang, spd, 20, 2, r, g, b, 200)
    end
end
