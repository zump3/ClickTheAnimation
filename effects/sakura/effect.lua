-- 樱花花瓣：点击处绽开数片粉色花瓣，缓缓飘落。
--
-- 可调参数速查：
--   emit_glow(x, y, size, dur, r, g, b, a)   size=中心光晕半径
--   emit_petal(x, y, size, dur, angle, spin, driftX, driftY, r, g, b, a)
--       size=花瓣长度(像素)  dur=持续时间(秒)
--       angle=初始朝向(度)  spin=自转速度(rad/s，正负决定方向)
--       driftX=水平飘移(px)  driftY=垂直飘移(px，负值向上)
function on_click(x, y)
    -- 中心柔光，模拟花瓣绽开的亮斑：半径 0.3px（想更亮改大这个数，如 5~8）
    emit_glow(x, y, 0.3, 0.35, 255, 214, 224, 180)

    -- 随机 4~6 片花瓣，角度/大小/自转/飘移各不相同
    -- 想改花瓣数量：把下面 4 + math.random(0, 2) 改成固定数，如 local n = 5
    local n = 4 + math.random(0, 2)
    for i = 1, n do
        local angle = math.random() * 360            -- 初始朝向
        local size = 10 + math.random() * 8          -- 花瓣长度 10~18（改范围调大小）
        local spin = (math.random() * 2 - 1) * 6     -- 自转速度 ±6 rad/s（改 6 调转速）
        local driftX = (math.random() * 2 - 1) * 36  -- 水平飘移 ±36px（改 36 调横向散布）
        local driftY = -20 - math.random() * 30      -- 向上飘起 20~50px（改 -20 调初始上浮）
        local dur = 0.9 + math.random() * 0.6        -- 0.9~1.5s（改范围调飘落时长）
        -- 樱花粉（略带随机深浅）：想换色改 r/g/b 三个基准值
        local r = 250 + math.random(0, 5)
        local g = 180 + math.random(0, 30)
        local b = 200 + math.random(0, 30)
        emit_petal(x, y, size, dur, angle, spin, driftX, driftY, r, g, b, 235)
    end
end
