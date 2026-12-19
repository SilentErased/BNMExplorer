# XR input

## xr.is_available

~~~text
xr.is_available() -> boolean
~~~

Reads `UnityEngine.XR.InputDevices`, so the game needs to run Unity XR. A missing device gives false, 0 or `vec2(0, 0)` instead of an error.

**On failure** Check xr.is_available() and controller side.

### Example

~~~lua
if not xr.is_available() then
  print("no xr devices")
end
~~~

## xr.get_bool_feature / get_float_feature / get_vector2_feature

~~~text
xr.get_bool_feature(name, side) -> boolean
xr.get_float_feature(name, side) -> number
xr.get_vector2_feature(name, side) -> vector
~~~

`side` is `"left"` or `"right"` (only the first letter matters). Feature names ignore case, underscores and spaces, so `grip_button`, `GripButton` and `"grip button"` are the same. An unknown feature raises an error. On Quest-style controllers `primary_button` is A or X and `secondary_button` is B or Y.

Kind |  | Names
--- | --- | ---
Bool |  | primary_button, primary_touch, secondary_button, secondary_touch, grip_button, trigger_button, menu_button, primary_2d_axis_click, primary_2d_axis_touch, secondary_2d_axis_click, secondary_2d_axis_touch
Float |  | trigger, grip
Vector2 |  | primary_2d_axis, secondary_2d_axis

**On failure** Check xr.is_available() and controller side.

### Example

~~~lua
every(0.05, function()
  local grip = xr.get_float_feature("grip", "right")
  local stick = xr.get_vector2_feature("primary_2d_axis", "left")
  if xr.get_bool_feature("primary_button", "right") then
    print("A pressed", grip, stick.x, stick.y)
  end
end)
~~~

## xr.send_haptic_impulse

~~~text
xr.send_haptic_impulse(side, amplitude, duration) -> boolean
~~~

Sends a haptic impulse on channel 0. Amplitude runs from 0 to 1, duration is in seconds. It returns whether the device accepted it.

**On failure** Check xr.is_available() and controller side.

### Example

~~~lua
if xr.get_bool_feature("grip_button", "left") then
  xr.send_haptic_impulse("left", 0.5, 0.1)
end
~~~

