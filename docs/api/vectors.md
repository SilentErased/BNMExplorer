# Vectors and colors

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/vec_ctor)

Use a vector for position or direction, a quaternion for rotation and a color for RGBA channels. Assign edited values back to the Unity property.

## vec2 / vec3 / vec4

~~~text
vec2(x, y)   vec3(x, y, z)   vec4(x, y, z, w)
~~~

Constructors for vector tables. The fields are `x`, `y`, `z`, `w` and the tables are mutable. Any table with number fields named `x`, `y`, `z` or `w` is accepted wherever a vector is expected.

Operators work component-wise and the shorter operand decides the result length: `a + b`, `a - b`, `a * b`, `a / b`, `vector * number`, `number * vector`, `vector / number`, `-a` and `a == b`. Division by zero gives 0. `tostring(v)` gives `(x, y, z)`.

### Example

~~~lua
local a = vec3(1, 2, 3)
local b = vec3(0, 1, 0)
local sum = a + b
print(sum.x, sum.y, sum.z) -- 1  3  3
print(a == vec3(1, 2, 3)) -- true
~~~

### Direction and distance

~~~lua
local hand_pos = vec3(0, 1, 0)
local target_pos = vec3(2, 1, 4)
local dir = (target_pos - hand_pos):normalized()
print(dir, hand_pos:distance(target_pos), dir:dot(vec3(0, 0, 1)))
~~~

### Reference table

Method | Returns | Notes
--- | --- | ---
v:length() | number | Length of the vector
v:normalized() | vector | A zero vector stays zero
v:dot(other) | number | Dot product
v:distance(other) | number | Distance between two points

**On failure** Pass numeric components in the order shown.

## quat

~~~text
quat(x, y, z, w) -> quaternion
~~~

Creates a quaternion table. Missing values default to 0 except `w`, which defaults to 1, so `quat()` is the identity rotation.

### Example

~~~lua
local identity = quat()
local rot = quat(0, 0.7071, 0, 0.7071)
some_transform.rotation = rot
~~~

**On failure** Pass numeric components in the order shown.

## color

~~~text
color(r, g, b, a) -> color
~~~

Creates a color table with `r`, `g`, `b`, `a` from 0 to 1. Missing values default to 0 except `a`, which defaults to 1. A color with three components gets alpha 1 when returned from a hook.

### Example

~~~lua
local red = color(1, 0, 0)
local half_red = color(1, 0, 0, 0.5)
renderer.material.color = half_red
~~~

**On failure** Pass numeric components in the order shown.

