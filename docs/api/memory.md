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

Fills whole instructions with ARM64 NOPs, 1 to 1024 bytes. It makes the page writable and clears the instruction cache. The length is a multiple of 4.

### Example

~~~lua
local ok = memory.nop(0x7ABC2000, 8)
print(ok)
~~~

**On failure** Check range and permissions. Use ptr for large addresses.

