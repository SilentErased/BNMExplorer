# Arrays and lists

## to_table

~~~text
to_table(object) -> table | nil
~~~

Index a managed array or List<T> from 0. Use # for length. pairs and ipairs yield keys from 0. to_table copies up to 65536 entries to a 1-based Lua table. A null element becomes nil. Use the original length when a table has holes.

**On failure** Use a managed array or List<T>. The copy limit is 65536 entries. Read larger collections by index.

### Example

~~~lua
local a = make_array("System.Byte", {7, 9})
print(a[0], #a, to_table(a)[1])
for i,v in ipairs(a) do print(i,v) end
~~~

## make_array

~~~text
make_array(element_class, [lua_table]) -> reference
~~~

Creates a real IL2CPP array. Floats keep their fraction, strings become managed strings, references copy the pointer, structs copy from a boxed struct or a raw address and nil zeroes the slot. Omit the table for an empty array.

**On failure** Check the element class and each value. Table input supports up to 1,000,000 elements. make_byte_array accepts binary strings up to 16 MiB. General array helpers are limited to 1,000,000 elements and 16 MiB of payload.

### Example

~~~lua
local arr = make_array("System.Single", { 0.5, 1, -1, 0.25 })
print(table.concat(to_table(arr), " "))

local names = make_array("System.String", { "a", "b", "c" })
~~~

## make_byte_array / make_float_array

~~~text
make_byte_array(data) -> reference
make_float_array(values) -> reference
~~~

`make_byte_array` builds a `byte[]` from a Lua string (binary safe) or a table of numbers. `make_float_array` builds a `float[]` from a table of numbers or a binary string of little-endian 4-byte floats.

**On failure** Check the element type, length and bounds. Invalid array metadata or a mismatched write can fail.

### Example

~~~lua
local bytes = make_byte_array(fs.read("icon.png"))
local floats = make_float_array({ 0, 0.5, 1 })
print(#to_table(floats))
~~~

## array_set / array_set_floats / array_to_string

~~~text
array_set(arr, table, [offset]) -> number
array_set_floats(arr, values, [offset]) -> number
array_to_string(arr) -> string
~~~

`array_set` writes a table into an existing array and returns how many values it wrote. `array_set_floats` is the fast float refill. `array_to_string` returns the raw little-endian bytes of a numeric or bool array, which is handy for `fs.write` and `memory.write_floats`.

**On failure** Check the element type, length and bounds. Invalid array metadata or a mismatched write can fail.

### Example

~~~lua
local arr = make_array("System.Single", { 0, 0, 0, 0 })
print(array_set_floats(arr, { 1, 2 }, 1))

fs.write("sine.bin", array_to_string(arr))
local copy = make_float_array(fs.read("sine.bin"))
~~~

