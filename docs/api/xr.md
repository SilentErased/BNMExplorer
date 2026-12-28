# XR input

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/xr_available)

Check that a controller is connected before reading its buttons. A released trigger and a missing device can both look like zero.

## xr.is_available

~~~text
xr.is_available() -> boolean
~~~

Reads `UnityEngine.XR.InputDevices`, so the game needs to run Unity XR. A missing device gives false, 0 or `vec2(0, 0)` instead of an error.

### Example

~~~lua
if not xr.is_available() then
  print("no xr devices")
end
~~~

**On failure** Check xr.is_available() and controller side.

## xr.read_hand

~~~text
xr.read_hand(side [, secondary]) -> primary, secondary, trigger, grip
~~~

Reads two buttons and two analog values with one device lookup. Pass `"left"` or `"right"`. The first two results are booleans. Trigger and grip are numbers. If you already sampled the secondary button this tick, pass that boolean to skip reading it again. The call keeps analog values independent of any UI input threshold.

### Example

~~~lua
local primary, secondary, trigger, grip = xr.read_hand("left")
print(primary, secondary, trigger, grip) -- Example: false  true  0.25  0.8
~~~

**On failure** An invalid side raises an argument error. A missing device returns false, false, 0, 0. Unavailable features default to false or 0.

## xr.get_bool_feature / get_float_feature / get_vector2_feature

~~~text
xr.get_bool_feature(name, side) -> boolean
xr.get_float_feature(name, side) -> number
xr.get_vector2_feature(name, side) -> vector
~~~

`side` is `"left"` or `"right"` (only the first letter matters). Feature names ignore case, underscores and spaces, so `grip_button`, `GripButton` and `"grip button"` are the same. An unknown feature raises an error. On Quest-style controllers `primary_button` is A or X and `secondary_button` is B or Y.

### Example

~~~lua
every(0.05, function()
  local grip = xr.get_float_feature("grip", "right")
  local stick = xr.get_vector2_feature("primary_2d_axis", "left")
  if xr.get_bool_feature("primary_button", "right") then
    print("A pressed", grip, stick.x, stick.y) -- Example: A pressed  0.8  -0.5  0
  end
end)
~~~

### Reference table

Kind |  | Names
--- | --- | ---
Bool |  | primary_button, primary_touch, secondary_button, secondary_touch, grip_button, trigger_button, menu_button, primary_2d_axis_click, primary_2d_axis_touch, secondary_2d_axis_click, secondary_2d_axis_touch
Float |  | trigger, grip
Vector2 |  | primary_2d_axis, secondary_2d_axis

**On failure** Check xr.is_available() and controller side.

## xr.send_haptic_impulse

~~~text
xr.send_haptic_impulse(side, amplitude, duration) -> boolean
~~~

Sends a haptic impulse on channel 0. Amplitude runs from 0 to 1, duration is in seconds. It returns whether the device accepted it.

### Example

~~~lua
if xr.get_bool_feature("grip_button", "left") then
  xr.send_haptic_impulse("left", 0.5, 0.1)
end
~~~

**On failure** Check xr.is_available() and controller side.

