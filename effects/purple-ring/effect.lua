-- 紫色光环：多层同心环快速扩散
--
-- 可调参数速查：
--   emit_glow(x, y, size, dur, r, g, b, a)   size=光晕半径
--   emit_pulse(x, y, r0, r1, dur, r, g, b, a)   r0=起始半径  r1=结束半径
function on_click(x, y)
    -- 中心紫光：半径 14px
    emit_glow(x, y, 7, 0.3, 220, 170, 255, 200)
    -- 内层扩散环：6→70px，不透明度 240（较亮）
    emit_pulse(x, y, 3, 35, 0.5, 190, 140, 255, 240)
    -- 外层扩散环：6→90px，不透明度 180（较淡）
    emit_pulse(x, y, 3, 45, 0.6, 190, 140, 255, 180)
end
