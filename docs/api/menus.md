# Menus and placement

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#guide/panel_layout)

Start with one panel and one button. Check their positions while you turn your head, then add rows and input handling.

## Panel layout

~~~text
localPosition grid
~~~

### Keep one coordinate system

Most broken menus mix world space and local space. Parent every button, label and icon to one `panel_root` object, set their positions with `localPosition`, and move or rotate only `panel_root` in world space. The distance from the panel to a button is then a fixed local offset.

### Place the front face

A face that reads correctly looks along local +Z, so put children at negative local Z (-0.005 and smaller) to sit between the panel and the viewer. A world-space canvas with scale 0.001 makes one canvas unit equal one millimeter, so a 300 x 80 button is 0.3 m x 0.08 m. Do sizes and gaps in the same unit.

### Example

~~~lua
local function slot_position(col, row, cols, pitch_x, pitch_y, top_y)
  local x = (col - (cols - 1) / 2) * pitch_x
  local y = top_y - row * pitch_y
  return vec3(x, y, -0.005)
end

local button_w, button_h, gap, padding = 0.3, 0.08, 0.02, 0.03
local cols, rows = 2, 4
local pitch_x = button_w + gap
local pitch_y = button_h + gap
local panel_w = cols * pitch_x + 2 * padding
local panel_h = rows * pitch_y + 2 * padding
local top_y = panel_h / 2 - padding - button_h / 2
~~~

### Reference table

Name | Type | Formula
--- | --- | ---
pitch_x | number | button_width + gap
pitch_y | number | button_height + gap
panel height | number | rows * pitch_y + 2 * padding
panel width | number | cols * pitch_x + 2 * padding
top_y | number | panel_height / 2 - padding - button_height / 2

## Facing the player

~~~text
LookRotation(target - camera)
~~~

Text and canvases read correctly from the side opposite their forward direction, so aim them away from the camera. `LookRotation(target - camera)` is right. `LookRotation(camera - target)` mirrors the text. Zero the `y` component to keep the panel upright and skip the update when the vector is close to zero.

### Example

~~~lua
local quaternion_class = find_class("UnityEngine.Quaternion")

local function face_away_from(root_transform, camera_transform)
  local direction = root_transform.position - camera_transform.position
  direction.y = 0
  if direction:length() < 0.001 then return end
  root_transform.rotation = quaternion_class.LookRotation(direction:normalized(), vec3(0, 1, 0))
end
~~~

## In front of a hand

~~~text
origin + forward * d + up * h
~~~

Take the source transform and move along its own forward and up axes. Never add raw world offsets. If the hand transform comes back nil, print the `class_name` of the candidate object and look for a child named like the controller or anchor. Do not fall back to the world origin, the menu would spawn at 0,0,0 and look invisible.

### Example

~~~lua
local function point_in_front(source_transform, forward_distance, up_offset)
  local origin = source_transform.position
  local forward = source_transform.forward
  local up = source_transform.up
  return origin + forward * forward_distance + up * up_offset
end
~~~

## Hit test

~~~text
InverseTransformPoint(world_point)
~~~

Convert the touch point into panel space and compare it against the button rectangle. Keep `depth` between 0.02 and 0.04 for a finger poke, smaller values miss fast hands.

### Example

~~~lua
local function button_hit(panel_transform, world_point, center, half_w, half_h, depth)
  local local_point = panel_transform:InverseTransformPoint(world_point)
  return math.abs(local_point.x - center.x) <= half_w
    and math.abs(local_point.y - center.y) <= half_h
    and math.abs(local_point.z - center.z) <= depth
end
~~~

## Reading the game first

~~~text
workflow
~~~

Read before you write. The order below avoids most trial and error.

- Call `find_class("Namespace.Class", "Assembly-CSharp.dll")` and `:dump()` the classes that matter. Read the real field names and types.

- Look for the singleton or player class first: `Instance`, `Player`, `Manager`, `LocalPlayer`.

- Read a value and print it before you write to it.

- Hook one method, log its arguments, and build the feature from what you saw.

- Keep each mod in its own module that returns `enable`, `disable` and `update`.

### Example

~~~lua
local player_class = find_class("GorillaLocomotion.Player", "Assembly-CSharp.dll")
print(player_class:dump())

for _, field in ipairs(player_class:list_fields()) do
  print(field.name, field.type) -- Example: health  System.Int32
end

local instance = player_class.Instance
if is_valid(instance) then
  print(instance.maxJumpSpeed)
end
~~~

