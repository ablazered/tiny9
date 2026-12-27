-- JSON data is stored in the save area after the 256 dget/dset bytes. Files in the game folder are read-only.
local E = require("pd_engine")
local playdate = require("pd_core")
local assets = require("pd_assets")
local json = {}
_G.json = json
playdate.json = json
local fmt, floor, concat, type = string.format, math.floor, table.concat, type
local enc
local ESC = { ['"'] = '\\"', ["\\"] = "\\\\", ["\n"] = "\\n", ["\r"] = "\\r", ["\t"] = "\\t" }
local function esc(s) return '"' .. string.gsub(s, '[%c"\\]', function(c) return ESC[c] or fmt("\\u%04x", string.byte(c)) end) .. '"' end
function enc(v, out)
  local t = type(v)
  if t == "string" then out[#out + 1] = esc(v)
  elseif t == "number" then out[#out + 1] = (v == floor(v) and v > -2e9 and v < 2e9) and fmt("%d", v) or fmt("%.9g", v)
  elseif t == "boolean" or t == "nil" then out[#out + 1] = tostring(v)
  elseif t == "table" then
    local n, count = #v, 0
    for _ in pairs(v) do count = count + 1 end
    if count == n and n > 0 then
      out[#out + 1] = "["
      for i = 1, n do if i > 1 then out[#out + 1] = "," end enc(v[i], out) end
      out[#out + 1] = "]"
    elseif count == 0 then out[#out + 1] = "[]"
    else
      out[#out + 1] = "{"
      local first = true
      for k, x in pairs(v) do
        if type(x) ~= "function" and type(x) ~= "userdata" then
          if not first then out[#out + 1] = "," end
          first = false
          out[#out + 1] = esc(tostring(k)); out[#out + 1] = ":"; enc(x, out)
        end
      end
      out[#out + 1] = "}"
    end
  else out[#out + 1] = "null" end
end
function json.encode(v) local out = {}; enc(v, out); return concat(out) end
json.encodePretty = json.encode
local function decode(s, i)
  i = string.find(s, "%S", i)
  local c = string.sub(s, i, i)
  if c == "{" then
    local t = {}
    i = string.find(s, "%S", i + 1)
    if string.sub(s, i, i) == "}" then return t, i + 1 end
    while true do
      local k; k, i = decode(s, i)
      i = string.find(s, ":", i, true)
      local v; v, i = decode(s, i + 1)
      t[k] = v
      i = string.find(s, "[,}]", i)
      if string.sub(s, i, i) == "}" then return t, i + 1 end
      i = i + 1
    end
  elseif c == "[" then
    local t, n = {}, 0
    i = string.find(s, "%S", i + 1)
    if string.sub(s, i, i) == "]" then return t, i + 1 end
    while true do
      local v; v, i = decode(s, i)
      n = n + 1; t[n] = v
      i = string.find(s, "[,%]]", i)
      if string.sub(s, i, i) == "]" then return t, i + 1 end
      i = i + 1
    end
  elseif c == '"' then
    local out, j = {}, i + 1
    while true do
      local a = string.find(s, '["\\]', j)
      out[#out + 1] = string.sub(s, j, a - 1)
      if string.sub(s, a, a) == '"' then return concat(out), a + 1 end
      local e = string.sub(s, a + 1, a + 1)
      if e == "u" then out[#out + 1] = utf8.char(tonumber(string.sub(s, a + 2, a + 5), 16)); j = a + 6
      else out[#out + 1] = (e == "n" and "\n") or (e == "t" and "\t") or (e == "r" and "\r") or e; j = a + 2 end
    end
  elseif string.sub(s, i, i + 3) == "true" then return true, i + 4
  elseif string.sub(s, i, i + 4) == "false" then return false, i + 5
  elseif string.sub(s, i, i + 3) == "null" then return nil, i + 4 end
  local num = string.match(s, "^-?%d+%.?%d*[eE]?[%+%-]?%d*", i)
  return tonumber(num), i + #num
end
function json.decode(s) local ok, v = pcall(decode, s, 1); if ok then return v end return nil, "bad json" end

local OFF = 256
local files = {}
do
  local ok, head = pcall(E.save_get, OFF, 7)
  if ok and head and string.sub(head, 1, 3) == "PD1" then
    local len = string.unpack("<I4", head, 4)
    local ok2, body = pcall(E.save_get, OFF + 7, len)
    if ok2 and body then files = json.decode(body) or {} end
  end
end
local function persist()
  local body = json.encode(files)
  E.save_put(OFF, "PD1" .. string.pack("<I4", #body) .. body)
end
local ds = {}
playdate.datastore = ds
function ds.write(t, name, pretty) files["d:" .. (name or "data")] = json.encode(t); persist() end
function ds.read(name) local s = files["d:" .. (name or "data")]; return s and json.decode(s) end
function ds.delete(name) files["d:" .. (name or "data")] = nil; persist() end
function ds.writeImage() end
function ds.readImage() return nil end

local file = {}
playdate.file = file
local function content(path)
  local own = files["f:" .. path]
  if own then return own end
  local blob = assets.files[path]
  if blob then return tostring(E.data(blob):sub(1, -1)) end
end
file.kFileRead, file.kFileWrite, file.kFileAppend = "r", "w", "a"
function file.exists(path) return content(path) ~= nil end
function file.isdir() return false end
function file.mkdir() return true end
function file.delete(path) files["f:" .. path] = nil; persist(); return true end
function file.getSize(path) local c = content(path); return c and #c end
function file.listFiles(dir)
  local r = {}
  dir = (dir == "/" or dir == "") and "" or string.gsub(dir, "/?$", "/")
  for p in pairs(assets.files) do if string.sub(p, 1, #dir) == dir and not string.find(string.sub(p, #dir + 1), "/") then r[#r + 1] = string.sub(p, #dir + 1) end end
  return r
end
local F = {}
F.__index = F
function file.open(path, mode)
  mode = mode or "r"
  local c = content(path)
  if mode == "r" and not c then return nil, "No such file" end
  local f = setmetatable({ path = path, mode = mode, buf = mode == "a" and (c or "") or mode == "w" and "" or nil, data = c, pos = 1 }, F)
  return f
end
function F:readline()
  if self.pos > #self.data then return nil end
  local e = string.find(self.data, "\n", self.pos, true)
  local line = string.sub(self.data, self.pos, (e or #self.data + 1) - 1)
  self.pos = (e or #self.data) + 1
  return (string.gsub(line, "\r$", ""))
end
function F:read(n) local s = string.sub(self.data, self.pos, self.pos + n - 1); self.pos = self.pos + n; return s end
function F:write(s) self.buf = self.buf .. tostring(s); return #tostring(s) end
function F:flush() files["f:" .. self.path] = self.buf; persist() end
function F:close() if self.buf then self:flush() end end
function F:seek(off) self.pos = off + 1 end
function F:tell() return self.pos - 1 end
function file.readlines(path) local f = file.open(path); local r = {}; if f then for l in function() return f:readline() end do r[#r + 1] = l end end return r end
function file.run() end
function json.decodeFile(f) local path = type(f) == "string" and f or f.path; local c = content(path); return c and json.decode(c) end
function json.encodeToFile(path, pretty, v) if type(pretty) ~= "boolean" then v = pretty end files["f:" .. path] = json.encode(v); persist() end
return ds
