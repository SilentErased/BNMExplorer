assert(is_main_thread(), "Run on the Unity main thread")
local texture = assets.texture("icon.svg")
assert(is_valid(texture), "No texture")
print("Icon",texture.width,texture.height)
local function set_icon(raw_image)
    assert(raw_image and is_valid(raw_image), "Provide a live UnityEngine.UI.RawImage")
    raw_image.texture = texture
end
return set_icon
