# Arrays and lists

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/to_table)

A managed array starts at zero. The copy returned by to_table starts at one. Use the examples to check which collection you have.

## to_table

~~~text
to_table(object) -> table | nil
~~~

Managed arrays and lists start at index `0`. A Lua table starts at `1`. The example reads the same byte from both.

`pairs` and `ipairs` start at zero on managed collections. `to_table` copies up to 65536 entries. A null element becomes `nil`, so keep the original length if the copy has gaps.

### Example

~~~lua
local a = make_array("System.Byte", {7, 9})
print(a[0], #a, to_table(a)[1]) -- 7  2  7
for i,v in ipairs(a) do print(i,v) end
~~~

**On failure** Use a managed array or List<T>. The copy limit is 65536 entries. Read larger collections by index.

## make_array

~~~text
make_array(element_class, [lua_table]) -> reference
~~~

Creates a real IL2CPP array. Floats keep their fraction, strings become managed strings, references copy the pointer, structs copy from a boxed struct or a raw address and nil zeroes the slot. Omit the table for an empty array.

### Example

~~~lua
local arr = make_array("System.Single", { 0.5, 1, -1, 0.25 })
print(table.concat(to_table(arr), " ")) -- 0.5 1 -1 0.25

local names = make_array("System.String", { "a", "b", "c" })
~~~

**On failure** If a value fails conversion, compare its Lua type with the declared element type. For structs, check each field name.

## make_byte_array / make_float_array

~~~text
make_byte_array(data) -> reference
make_float_array(values) -> reference
~~~

`make_byte_array` builds a `byte[]` from a Lua string (binary safe) or a table of numbers. `make_float_array` builds a `float[]` from a table of numbers or a binary string of little-endian 4-byte floats.

### Example

~~~lua
local bytes = make_byte_array(fs.read("icon.png"))
local floats = make_float_array({ 0, 0.5, 1 })
print(#to_table(floats)) -- 3
~~~

**On failure** Check the element type, length and bounds. Invalid array metadata or a mismatched write can fail.

## array_set / array_set_floats / array_to_string

~~~text
array_set(arr, table, [offset]) -> number
array_set_floats(arr, values, [offset]) -> number
array_to_string(arr) -> string
~~~

`array_set` writes a table into an existing array and returns how many values it wrote. `array_set_floats` is the fast float refill. `array_to_string` returns the raw little-endian bytes of a numeric or bool array, which is handy for `fs.write` and `memory.write_floats`.

### Example

~~~lua
local arr = make_array("System.Single", { 0, 0, 0, 0 })
print(array_set_floats(arr, { 1, 2 }, 1)) -- 2 elements written, starting at index 1

fs.write("sine.bin", array_to_string(arr))
local copy = make_float_array(fs.read("sine.bin"))
~~~

**On failure** Check the zero-based start index. The start plus the number of items must fit in the destination array.

