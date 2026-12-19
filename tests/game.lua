-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--                       ./game.lua
--        Check game-specific reflection and lists

assert(hand and right and send_signature)
local options = find_class("SpawnOptions")
assert(options:is_valid())
local fields = options:list_fields()
assert(#fields >= 8)
local value = new_struct(options,{hold_still=true,grab_with=hand})
assert(value:get_field("holdStill") and value:get_field("grabWith") == hand)
assert(#make_array(options,{value}) == 1 and #make_array(options,{}) == 0)
local all = find_class("HandGrabber").All
assert(#all > 0 and all[0] == all:get_Item(0) and to_table(all)[1] == all[0])
assert(right:get_field("grabbable") == right.Grabbable)
assert(right:get_field("Network") == right:get_field("<Network>k__BackingField"))
assert(hex(right.addr) ~= "0x%llX")
local method = find_class("NetworkClient"):get_method("Send", send_signature)
assert(method:is_valid())
