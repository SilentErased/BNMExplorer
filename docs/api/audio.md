# Audio

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/audio_formats)

Decode a short local clip first. Check the sample rate and channel count before creating a Unity AudioClip.

## audio.formats / audio.decode

~~~text
audio.formats() -> table
audio.decode(path_or_bytes) -> table | nil, error
~~~

The mod decodes wav, ogg and mp3 natively. Every audio function takes a workspace path or the raw bytes of the whole file. Decoded output caps at 32 million samples.

`audio.decode` returns `{data, rate, channels, frames`}. `data` is a binary Lua string of interleaved little-endian float32 samples.

### Example

~~~lua
print(table.concat(audio.formats(), " ")) -- Supported audio format names

local decoded, err = audio.decode("Custom_Sounds/test.wav")
if decoded then
  print(decoded.rate, decoded.channels, decoded.frames) -- Example: 48000  2  96000 for two seconds of stereo audio
else
  print(err)
end
~~~

**On failure** If decode returns nil, log its second return value. Check the file path and verify that the bytes contain a supported audio format.

## audio.load

~~~text
audio.load(path_or_bytes, [name]) -> clip | nil, error
~~~

Creates a real `UnityEngine.AudioClip` filled with the decoded samples. It posts to the main thread and waits up to 10 seconds. During a startup freeze it errors with a timeout message, so run it after `on_game_start` or from the console.

### Example

~~~lua
local clip, err = audio.load("Custom_Sounds/test.wav", "test")
if not clip then print("load failed", err) end
~~~

**On failure** Check the codec and the returned error before using a clip.

## audio.play / audio.stop

~~~text
audio.play(clip, [options]) -> handle | nil, error
audio.stop(handle) -> boolean, error
~~~

Plays a clip on a new AudioSource. The handle is `{clip, src, go`}.

### Example

~~~lua
on_game_start(function()
  local clip, load_error = audio.load("Custom_Sounds/test.wav")
  if not clip then print("load failed", load_error) return end
  local handle, play_error = audio.play(clip, { volume = 1, loop = false, spatial_blend = 0 })
  if not handle then print("play failed", play_error) return end
  after(5, function()
    local stopped, stop_error = audio.stop(handle)
    if not stopped then print("stop failed", stop_error) end
  end)
end)
~~~

### Reference table

Option | Type | Notes
--- | --- | ---
volume | number | Default 1
loop | boolean | Default false
spatial_blend | number | Default 0, which is 2D
parent | reference | GameObject to attach the source to

**On failure** Check the clip first. If play returns nil, log the second return value before scheduling a stop.

## audio.route_to_mic / restore_mic

~~~text
audio.route_to_mic(clip, [loop]) -> boolean, error
audio.restore_mic() -> boolean, error
~~~

Plays the clip into the game voice recorder. This works on Gorilla Tag-style builds that have `GorillaTagger.Instance.myRecorder`. Other games get an error message instead of a crash.

### Example

~~~lua
local clip = audio.load("Custom_Sounds/horn.wav")
local ok, err = audio.route_to_mic(clip, false)
if not ok then print(err) end

after(4, function() audio.restore_mic() end)
~~~

**On failure** Check the codec and the returned error before using a clip.

