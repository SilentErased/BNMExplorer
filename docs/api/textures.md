# Texture assets

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/textures)

Put the image in Workspace. Check the decoded dimensions before assigning the texture to a material.

## Texture assets

~~~text
assets.texture(path) -> UnityEngine.Texture2D
assets.release(path)
~~~

Upload a PNG, JPEG or SVG through Workspace. On SVG upload the browser rasterizes it once at up to 512 pixels on the longest side and writes a sibling PNG, for example icon.svg.png. After ZIP import click PNG beside the SVG to create the sibling. Self-contained SVGs work best. The original XML stays in the workspace.

Call on the Unity main thread. The loader reads binary data, creates a managed byte array and calls ImageConversion.LoadImage with markNonReadable enabled. The cache uses the input path. Detach users of the texture before release. Release and reload after changes. Workspace restart, Stop or Reset attempts to dispose cached textures, so use them only for script-owned UI.

[Download examples/svg_texture.lua](https://silenterased.github.io/BNMExplorer/examples/svg_texture.lua)

### Example

~~~lua
assert(is_main_thread(), "Run on the Unity main thread")
local texture = assets.texture("icon.svg")
assert(is_valid(texture), "No texture")
print("Icon",texture.width,texture.height) -- Example: Icon  64  64
local function set_icon(raw_image)
    assert(raw_image and is_valid(raw_image), "Provide a live UnityEngine.UI.RawImage")
    raw_image.texture = texture
end
return set_icon
~~~

**On failure** If loading fails, check the workspace path and file format. Verify width and height before drawing.

