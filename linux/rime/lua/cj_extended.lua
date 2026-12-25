-- Cangjie+ extended charset translator (30K diff: BMP + CJK Ext-A, excluding 13K + supplement).
-- Lazily loads lua/cj3_extended.tsv ONLY when the F4 `extended_charset` switch is ON.
-- In default common mode (`extended_charset` OFF), this module does zero work and allocates zero data.
local M = {}

local roots = {
  a = "日", b = "月", c = "金", d = "木", e = "水", f = "火", g = "土",
  h = "竹", i = "戈", j = "十", k = "大", l = "中", m = "一", n = "弓",
  o = "人", p = "心", q = "手", r = "口", s = "尸", t = "廿", u = "山",
  v = "女", w = "田", x = "難", y = "卜", z = "符",
}

local MAX_COMPLETIONS = 20

local loaded = false
local exact_map = nil      -- code -> {char, ...}
local prefix_map = nil     -- proper prefix -> {{code=..., char=...}, ...}
local wc_buckets = nil     -- first..last -> {{code=..., char=...}, ...}
local char_codes = nil     -- char -> {code, ...}

local function try_open(filename)
  local base = rime_api.get_user_data_dir()
  return io.open(base .. "/lua/" .. filename, "rb")
      or io.open(base .. "\\lua\\" .. filename, "rb")
end

local function ensure_loaded()
  if loaded then return exact_map ~= nil end
  loaded = true
  local f = try_open("cj3_extended.tsv")
  if not f then return false end

  exact_map = {}
  prefix_map = {}
  wc_buckets = {}
  char_codes = {}

  for line in f:lines() do
    if line:sub(1, 1) ~= "#" then
      local code, ch = line:match("^([a-y]+)\t([^\t\r\n]+)")
      if code and ch and #code <= 5 then
        local ex = exact_map[code]
        if not ex then
          ex = {}
          exact_map[code] = ex
        end
        ex[#ex + 1] = ch

        local cc = char_codes[ch]
        if not cc then
          cc = {}
          char_codes[ch] = cc
        end
        cc[#cc + 1] = code

        if #code >= 2 then
          local key = code:sub(1, 1) .. code:sub(-1)
          local bucket = wc_buckets[key]
          if not bucket then
            bucket = {}
            wc_buckets[key] = bucket
          end
          bucket[#bucket + 1] = {code = code, char = ch}
        end

        for plen = 1, #code - 1 do
          local p = code:sub(1, plen)
          local plist = prefix_map[p]
          if not plist then
            plist = {}
            prefix_map[p] = plist
          end
          if #plist < MAX_COMPLETIONS then
            plist[#plist + 1] = {code = code, char = ch}
          end
        end
      end
    end
  end
  f:close()
  return true
end

function M.lookup_codes(ch)
  if not loaded or not char_codes then return nil end
  return char_codes[ch]
end

function M.lookup_codes_any(ch)
  if not ensure_loaded() then return nil end
  return char_codes[ch]
end

function M.wildcard_bucket(key)
  if not ensure_loaded() then return nil end
  return wc_buckets[key]
end

function M.init(env)
  -- Intentionally empty: lazy-load cj3_extended.tsv only if extended_charset is turned ON.
end

function M.func(input, seg, env)
  local ctx = env.engine.context
  if not ctx:get_option("extended_charset") then return end
  if not seg:has_tag("abc") then return end
  if #input < 1 or #input > 5 or not input:match("^[a-y]+$") then return end
  if not ensure_loaded() then return end

  local seen = {}

  -- Exact matches: type="table" so homograph Space handling works identically;
  -- quality=-0.5 keeps them strictly after 13K exact matches (0.0) and before completions (-1.0).
  local ex = exact_map[input]
  if ex then
    for _, ch in ipairs(ex) do
      if not seen[ch] then
        seen[ch] = true
        local cand = Candidate("table", seg.start, seg._end, ch, "")
        cand.quality = -0.5
        yield(cand)
      end
    end
  end

  -- Prefix completions: keeps ctx:has_menu() true while typing multi-code extended chars
  -- so speller/auto_clear does not clear valid extended prefixes.
  -- quality=-2.0 keeps them strictly after 13K completions (-1.0).
  local plist = prefix_map[input]
  if plist then
    for _, item in ipairs(plist) do
      if not seen[item.char] then
        seen[item.char] = true
        local rem = item.code:sub(#input + 1):gsub("[a-y]", roots)
        local cand = Candidate("completion", seg.start, seg._end, item.char, "～" .. rem)
        cand.quality = -2.0
        yield(cand)
      end
    end
  end
end

return M
