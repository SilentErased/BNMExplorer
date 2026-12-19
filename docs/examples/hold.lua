-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--                       ./hold.lua
--     Drive grip. Needs adapter and tick. Unverified

local function hold(hand, item, set_grip)
  assert(has_tick_hook())
  set_grip(hand, 1)
  local id = on_update(function() set_grip(hand, 1) end)
  local ok, err = pcall(function() hand:ForceGrab(item) end)
  local function release()
    cancel(id)
    set_grip(hand, 0)
  end
  if not ok then release() error(err) end
  return release
end
return hold
