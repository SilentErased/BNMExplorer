-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--                       ./menu.lua
--           Lay out menu slots in local space

local function slot_position(col, row, cols, pitch_x, pitch_y, top_y)
  local x = (col - (cols - 1) / 2) * pitch_x
  local y = top_y - row * pitch_y
  return vec3(x, y, -0.005)
end

local button_w, button_h, gap, padding = 0.3, 0.08, 0.02, 0.03
local cols, rows = 2, 4
local pitch_x = button_w + gap
local pitch_y = button_h + gap
local panel_w = cols * pitch_x + 2 * padding
local panel_h = rows * pitch_y + 2 * padding
local top_y = panel_h / 2 - padding - button_h / 2
