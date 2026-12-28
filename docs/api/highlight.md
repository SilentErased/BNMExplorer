# Scene bounds

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/highlight)

Select one visible object first. Check its bounds and clear the marker before applying the same style to a larger set.

## Scene bounds

~~~text
highlight.object(game_object_or_component) -> count
highlight.box(qualified_type, [name_contains, limit, assembly]) -> count
highlight.settings([options]) -> settings
highlight.get_settings() -> settings
highlight.stop()
~~~

### Select an object

No script needed. In Scene Viewer select an object and click Highlight. In Assemblies open a class and click Highlight for up to 64 active instances, or use Instances and click Highlight beside one row. Clear highlight removes the current selection. Each new selection replaces the last. Plain managed classes without scene objects cannot be marked.

### Check the bounds

On the Unity main thread, mark active objects with orange LineRenderers. The first Renderer, Collider or child Renderer supplies world bounds. Otherwise a 30 cm marker indicates the transform origin.

The renderer prefers GUI/Text Shader with white texture and render queue 4000 for through-wall debug bounds. Other included shaders are fallbacks and may be depth-tested.

In Settings > Highlight change the width multiplier, start/end width, color and opacity, then Apply. The browser remembers applied preferences and sends them before every new highlight. Active lines update without recreation.

Lua settings accepts snake_case and camelCase keys, with width multiplier 0.1-10, widths 0-2 and RGBA channels 0-1.

### Filter a group

Search in Object Explorer, filter by name, then click 3D box. Clear boxes removes them. The default limit is 16 and the maximum is 64. Up to four markers refresh per 50 ms tick. Repeat the search after spawning new objects. Tools can save a search, copy Lua or compare name counts across snapshots. Copy TSV uses the currently filtered results.

[Download examples/highlight.lua](https://silenterased.github.io/BNMExplorer/examples/highlight.lua)

### Example

~~~lua
assert(is_main_thread(), "Run on the Unity main thread")
highlight.settings({width_multiplier=1,start_width=0.025,end_width=0.025,start_color=color(1,0.47,0.12,1),end_color=color(1,0.47,0.12,1)})
local count = highlight.box("UnityEngine.GameObject","RocketShip_Prefab",1)
print("Visible boxes",count) -- Example: Visible boxes  3
~~~

