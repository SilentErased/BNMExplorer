-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--                     ./runtime.lua
--               Check LuaBNM inside Unity

assert(hex(-1) == "0xFFFFFFFFFFFFFFFF")
assert(hex(ptr("18446744073709551615")) == "0xFFFFFFFFFFFFFFFF")
local p = ptr("0xB400001234567890")
assert(p + 4 > p and p + 4 - 4 == p and 4 + p == p + 4)
assert(not pcall(ptr, 2^53))
assert(not pcall(function() return ptr(0) - 1 end))
assert(not pcall(function() return ptr("0xffffffffffffffff") + 1 end))
for _, a in ipairs({make_byte_array("abc"), make_array("System.Byte",{97,98,99})}) do
    assert(#a == 3 and a[0] == 97 and a[2] == 99 and a[3] == nil)
    assert(to_table(a)[1] == 97)
    local n = 0
    for i, v in ipairs(a) do assert(i == n and v == n + 97) n = n + 1 end
    assert(n == 3)
    n = 0
    for i, v in pairs(a) do assert(i == n and v == a[i]) n = n + 1 end
    assert(n == 3)
end
assert(make_float_array({1.5,2.5})[1] == 2.5)
assert(make_array("System.String",{"text"})[0] == "text")
assert(#make_array("System.Type") == 0)
local point = new_struct("UnityEngine.Vector3", {x=2,y=3,z=4})
assert(unbox(point).x == 2)
assert(make_array("UnityEngine.Vector3",{point})[0].y == 3)
assert(find_class("UnityEngine.Vector3"):new():get_field("X") == 0)
local fields = find_class("UnityEngine.Vector3"):list_fields()
assert(fields[1].size == 4 and fields[1].offset == 0)
local marshal = find_class("System.Runtime.InteropServices.Marshal")
local buffer = marshal:get_method("AllocHGlobal", "System.Int32")(64)
local ok, err = pcall(function()
    memory.write32(buffer + 4, 17)
    assert(memory.read32(buffer + 4) == 17)
    memory.write64(buffer + 8, "0xABCD")
    memory.write_bytes(buffer, "xyz")
    assert(memory.read_bytes(buffer,3) == "xyz")
end)
marshal:FreeHGlobal(buffer)
assert(ok,err)
print("runtime checks passed")
