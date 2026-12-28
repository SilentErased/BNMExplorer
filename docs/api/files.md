# Network and data

[Open this topic in the browser](https://silenterased.github.io/BNMExplorer/#ref/http_request)

Use the workspace for local files. When loading remote data, check the HTTP result before decoding the body or replacing a saved file.

## http.request

~~~text
http.request(options) -> response
~~~

Blocking request. It blocks the calling thread for up to the timeout, and on the main thread that freezes the game. Use the async versions in anything that runs per frame.

A successful response is `{ok = true, status, body, headers`} with lowercased header names. A failed connection is `{ok = false, error, error_code`}. A default User-Agent of `LuaBNM` is always sent.

TLS certificate verification is disabled by default for HTTP and HTTPS requests. Call `http.set_ssl_verify(true)` to enable server certificate and hostname verification. A request can override the global setting with its `verify` field; use `http.set_ca_file(path)` to provide a PEM bundle when verification is enabled.

### Example

~~~lua
http.set_ssl_verify(true)

local response = http.request({
  url = "https://example.com/api/log",
  method = "POST",
  headers = { Authorization = "Bearer token" },
  body = json.encode({ name = "lua", hp = 100 }),
  content_type = "application/json",
  timeout = 5
})

if response.ok then
  print(response.status, response.body) -- HTTP status followed by the response body
else
  print(response.error, response.error_code) -- Failure message and transport code
end
~~~

### Reference table

Field | Type | Notes
--- | --- | ---
url | string | Required, http:// or https://
method | string | GET (default), POST, PUT, DELETE, PATCH, HEAD, OPTIONS
headers | table | Table of strings
body | string | Request body
content_type | string | Default application/octet-stream
timeout | number | Seconds, default 10
follow_redirects | boolean | Default true
verify | boolean | Per-request certificate check override
ca_file | string | Per-request PEM bundle

## http.get / http.post

~~~text
http.get(url, [headers], [timeout]) -> response
http.post(url, [body], [headers], [content_type]) -> response
~~~

Shortcuts over `http.request`. A string body in `http.post` defaults the content type to `application/json`.

### Example

~~~lua
http.set_ssl_verify(true)
local r = http.get("https://raw.githubusercontent.com/some/repo/main/sounds.txt")
if r.ok then print(#r.body) end

local r2 = http.post("http://example.com/api/log", json.encode({ name = "Lua", hp = 100 }))
if r2.ok then
  local data = json.decode(r2.body)
  print(data and data.name)
end
~~~

## http.get_async / post_async / request_async

~~~text
http.get_async(url, callback)
http.post_async(url, body, callback)
http.request_async(options, callback)
~~~

Async versions never block. They return `true` right away and `callback(response)` runs from the scheduler pump with the same response table. Errors before anything is sent (bad URL, https without OpenSSL) raise immediately. An error inside the callback prints `AsyncCallbackError: ...`.

### Example

~~~lua
http.get_async("http://example.com/big.json", function(r)
  if not r.ok then
    print("download failed", r.error)
    return
  end
  local data, err = json.decode(r.body)
  if not data then print("bad json", err) return end
  print("got", #r.body, "bytes")
end)
~~~

## http.set_ssl_verify / set_ca_file

~~~text
http.set_ssl_verify([enabled]) -> boolean
http.set_ca_file([path]) -> boolean
~~~

`set_ssl_verify` gets or sets the global certificate-verification default, which is disabled initially. Pass `true` to enable verification. `set_ca_file` points verification at a PEM bundle; relative paths resolve inside the workspace. Call it with no argument to clear.

### Example

~~~lua
http.set_ssl_verify(true)
http.set_ca_file("cacert.pem")
print(http.set_ssl_verify()) -- Current certificate verification setting
~~~

## json.encode / json.decode

~~~text
json.encode(value) -> string
json.decode(text) -> value, error
~~~

`encode` turns sequential numeric keys into arrays and string keys into objects. A nil value drops the key, functions and userdata raise an error, so avoid nil holes in arrays. `decode` makes arrays 1-based and turns null into nil. Bad input returns nil plus an error message. `json.stringify` and `json.parse` are aliases.

### Example

~~~lua
local text = json.encode({ name = "lua", scores = { 10, 20, 30 }, alive = true })
print(text) -- A JSON object. Key order can vary.

local data, err = json.decode(text)
if not data then
  print("bad json", err)
  return
end
print(data.name, data.scores[2]) -- lua  20
~~~

**On failure** If decoding fails, read the second return value before accessing fields. Use dense arrays or objects with string keys when encoding.

## fs.*

~~~text
fs.list([dir])   fs.read(path)   fs.write(path, data)   fs.exists(path)   fs.size(path)   fs.delete(path)   fs.mkdir(path)   fs.absolute(path)   fs.rename(from, to)
~~~

### Workspace paths

The workspace holds files of any type: .lua scripts, .png textures, .json data, raw .bin blobs. Paths are workspace-relative, separated with `/`, case sensitive and cannot contain `..`.

- `fs.list` returns an array of `{path, name, dir, lua, size`}.

- `fs.read` returns raw bytes up to 64 MiB or nil and an error. Paths reject embedded zero bytes.

- `fs.rename` moves a file or directory to an unused workspace path. It returns true or nil and an error.

- `fs.write` writes bytes and creates parent folders. Workspace supports multi-file upload, drag and drop and moving files by entering their destination path. The browser uploads in 512 KiB chunks. Use Download for large files. In-memory ZIP operations allow 4096 files and 64 MiB total.

- `fs.size` raises an error when the file is missing. fs.absolute resolves an existing workspace entry without following symlinks. Invalid paths fail. Keep the workspace separate from game files.

### Example

~~~lua
for _, entry in ipairs(fs.list()) do
  print(entry.path, entry.size) -- Workspace path and size in bytes
end

fs.mkdir("data")
fs.write("data/state.json", json.encode({ level = 3 }))

if fs.exists("data/state.json") then
  local state = json.decode(fs.read("data/state.json"))
  print(state.level, fs.size("data/state.json")) -- 3 followed by the file size in bytes
end

print(fs.absolute("data/state.json")) -- Full path to the saved file
if not fs.exists("data/archive.json") then
  assert(fs.rename("data/state.json", "data/archive.json"))
end
~~~

**On failure** Use a workspace-relative path with no link or parent segments. Use Download if a file is too large to open in memory.

## base64

~~~text
base64.encode(data) -> string
base64.decode(text) -> string
~~~

Standard base64. `decode` stops at padding and ignores invalid characters.

### Example

~~~lua
local encoded = base64.encode("hello")
print(encoded, base64.decode(encoded)) -- aGVsbG8=  hello
~~~

## string.pack / string.unpack

~~~text
string.pack(fmt, ...) -> string
string.unpack(fmt, data, [init]) -> value..., next_position
~~~

Lua 5.1 has no binary packing, so LuaBNM adds it. The same functions exist as `pack.pack` and `pack.unpack`. `unpack` returns every decoded value and then the next byte position, which you pass as `init` to continue reading.

Read a file, a network response or a memory block with `unpack`, and build binary data for `fs.write`, `memory.write_bytes` or `make_float_array` with `pack`.

### Example

~~~lua
local header = string.pack("<I4fH", 123, 60.0, 2)
local a, b, c, next_pos = string.unpack("<I4fH", header)
print(a, b, c, next_pos) -- 123  60  2  11

local floats = string.pack("<fff", 0.5, -1, 2.25)
local array = make_float_array(floats)
print(table.concat(to_table(array), " ")) -- 0.5 -1 2.25
~~~

### Reference table

Char | Size | Meaning
--- | --- | ---
< | endian | Little endian, the default
> | endian | Big endian
x | pad | One zero byte
b / B | 1 byte | Signed / unsigned
h / H | 2 bytes | Signed / unsigned
i / I | 4 bytes | Or i3, I5 style for 1 to 8 bytes
l / L | 8 bytes | Signed / unsigned
f | 4 bytes | Float
d | 8 bytes | Double
s | 4 + n bytes | 4-byte length, then the string bytes

**On failure** Check the byte order and field widths. Integer formats reject fractional and out-of-range values.

## bit

~~~text
bit.band(a, ...)  bit.bor(a, ...)  bit.bxor(a, ...)
bit.lshift(v, n)  bit.rshift(v, n)  bit.arshift(v, n)  bit.bnot(v)
~~~

Bitwise operations on 64-bit values. Results come back as doubles, so precision holds up to 2^53. `rshift` is logical, `arshift` is arithmetic.

### Example

~~~lua
local flags = bit.band(bit.bor(0x1, 0x4), 0xFF)
print(flags, bit.rshift(0x80, 3), bit.bxor(5, 3)) -- 5  16  6
~~~

## Read app data

~~~text
game_data_dir() -> string
list_dir([path]) -> table
file_exists(path) -> boolean
read_file(path, [max_bytes]) -> string
~~~

Paths are relative to the game data root or absolute under an allowed app root. Entries have name, dir and size. read_file returns binary data. Invalid paths or denied reads can raise errors.

### Example

~~~lua
print(game_data_dir()) -- Root used for relative game files
for _,entry in ipairs(list_dir()) do
  if not entry.dir and file_exists(entry.name) then
    print(entry.name, #read_file(entry.name,64)) -- File name and number of bytes read
    break
  end
end
~~~

