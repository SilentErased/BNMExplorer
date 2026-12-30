# Memory

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/mem_read)

Read the declared field type first. An address belongs to the current process and can become stale when an object is released.

## memory.read*

~~~text
memory.read8/16/32/64(addr) -> number | nil
memory.read_float(addr)   memory.read_double(addr)
memory.read_bytes(addr, length)   memory.read_string(addr, [max])
memory.read_floats(addr, count)
~~~

Raw reads by address. Reads probe the memory first and return nil when it is unreadable. Integer reads are signed. 64-bit values pass through doubles, so precision stops at 2^53.

`read_bytes` returns up to 65536 bytes as a Lua string. `read_string` reads a C string up to a zero byte, default max 256. `read_floats` returns `{v1, v2, ...`} for up to 1000000 values.

### Example

~~~lua
local hp = memory.read32(0x7ABC1230)
local name = memory.read_string(0x7ABC1240, 64)
local raw = memory.read_bytes(0x7ABC1250, 12)
local x, y, z = string.unpack("<fff", raw)
local samples = memory.read_floats(array.addr + 0x20, 48000)
print(hp, name, x, y, z, samples and #samples)
~~~

**On failure** Check range and permissions. Use ptr for large addresses.

## memory.write*

~~~text
memory.write8/16/32/64(addr, value)
memory.write_float(addr, v)   memory.write_double(addr, v)
memory.write_bytes(addr, data)   memory.write_floats(addr, values) -> number
~~~

Raw writes. Writes do not probe the address, so a bad address crashes the game. `write_bytes` takes up to 65536 bytes. `write_floats` takes a table of numbers or a binary string whose length is a multiple of 4. It is one memcpy, so 40000 floats take microseconds.

### Example

~~~lua
memory.write_float(0x7ABC1234, 99.5)
memory.write_floats(0x7ABC1234, { 0.5, 1, -1, 0.25 })
memory.write_bytes(0x7ABC1250, string.pack("<fff", 1, 2, 3))
~~~

**On failure** Check range and permissions. Use ptr for large addresses.

## memory.nop

~~~text
memory.nop(addr, length) -> boolean
~~~

Fills whole instructions with ARM64 NOPs, 1 to 1024 bytes. It shares the writer used by `memory.patch`, but it does not remember the original bytes. Use `memory.patch(addr, "nop")` when you need to undo it. The length is a multiple of 4.

### Example

~~~lua
local ok = memory.nop(0x7ABC2000, 8)
print(ok)
~~~

**On failure** Check range and permissions. Use ptr for large addresses.

## memory.patch

~~~text
memory.patch(addr, bytes) -> original bytes
memory.restore([addr | "all"]) -> number restored
memory.patches() -> { {address, original, patched}, ... }
~~~

Writes instruction or data bytes into code memory and remembers the old bytes, so the change can be undone. It makes the page writable, writes, restores the page protection and clears the instruction cache.

`bytes` can be hex text such as `"1F 20 03 D5"` or `"1F2003D5"`, a table of numbers from 0 to 255, or one of the words `nop`, `ret`, `true` and `false`. Hex is written in memory order, so no byte swapping is needed. `true` returns 1 and `false` returns 0 from an ARM64 method. Up to 4096 bytes.

Patching the same address again keeps the first original. A patch that overlaps a different one raises an error. `memory.restore` with no argument or `"all"` undoes every patch. It returns how many were restored.

Use an address from the Native tab: the Address column, or the RVA added to the `libil2cpp.so` base. ARM64 instructions are 4 bytes, little endian. `MOV W0, #1` is `20 00 80 52` and `RET` is `C0 03 5F D6`.

### Example

~~~lua
local address = "0x7D8AC30DB0"
local original = memory.patch(address, "1F 20 03 D5") -- NOP
print(#original, #memory.patches())
memory.patch(address, "true")
memory.restore(address)
memory.restore("all")
~~~

**On failure** memory.patch: address is not readable. Check the address in Native. overlaps a patch: restore it first. range is not inside one readable mapping: the range crosses two mappings. A bad address can still crash the game when the patched code runs.

