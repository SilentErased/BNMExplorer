-- █▀▀▄ █▄  █ █▄ ▄█ █▀▀▀ ▄  ▄ ▄▄▄  █  ▄▄  ▄ ▄▄  ▄▄  ▄ ▄▄
-- █▀▀▄ █ ▀▄█ █ ▀ █ █▀▀   ██  █  █ █ █  █ █▀   █▀▀▀ █▀
-- ▀▀▀  ▀   ▀ ▀   ▀ ▀▀▀▀ ▀  ▀ █▀▀  ▀  ▀▀  ▀     ▀▀▀ ▀
--                            ▀
--
--                     ./records.lua
--     Read records. Needs workspace. Host tested

local blob = string.pack("<I4H", 0x42544E4C, 2)
blob = blob .. string.pack("<I4fs", 1, 9.5, "first")
blob = blob .. string.pack("<I4fs", 2, 12.25, "second")
fs.write("data/records.bin", blob)

local data, err = fs.read("data/records.bin")
if not data then
  print("read failed", err)
  return
end

local magic, count, pos = string.unpack("<I4H", data)
print(hex(magic), count)

for i = 1, count do
  local id, score, name
  id, score, name, pos = string.unpack("<I4fs", data, pos)
  print(i, id, score, name)
end
