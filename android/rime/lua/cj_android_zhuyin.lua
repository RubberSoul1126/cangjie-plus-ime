-- Android touchscreen Zhuyin reverse-lookup module for Cangjie+ (Fcitx5 Android FX).
-- Triggered directly by Unicode Bopomofo keysyms sent from __layer__:zhuyin (0x01003105..0x01003129
-- and tone keysyms ˊ ˇ ˋ ˙), so keyboard layer and Rime state can NEVER get out of sync.
local M = {}

local reverse_db

local roots = {
  a = "日", b = "月", c = "金", d = "木", e = "水", f = "火", g = "土",
  h = "竹", i = "戈", j = "十", k = "大", l = "中", m = "一", n = "弓",
  o = "人", p = "心", q = "手", r = "口", s = "尸", t = "廿", u = "山",
  v = "女", w = "田", x = "難", y = "卜", z = "符",
}

-- Unicode Bopomofo keysym (0x01000000 + codepoint) -> Daqian ASCII key
local UNICODE_TO_DAQIAN = {
  [0x01003105] = "1", -- ㄅ
  [0x01003106] = "q", -- ㄆ
  [0x01003107] = "a", -- ㄇ
  [0x01003108] = "z", -- ㄈ
  [0x01003109] = "2", -- ㄉ
  [0x0100310a] = "w", -- ㄊ
  [0x0100310b] = "s", -- ㄋ
  [0x0100310c] = "x", -- ㄌ
  [0x0100310d] = "e", -- ㄍ
  [0x0100310e] = "d", -- ㄎ
  [0x0100310f] = "c", -- ㄏ
  [0x01003110] = "r", -- ㄐ
  [0x01003111] = "f", -- ㄑ
  [0x01003112] = "v", -- ㄒ
  [0x01003113] = "5", -- ㄓ
  [0x01003114] = "t", -- ㄔ
  [0x01003115] = "g", -- ㄕ
  [0x01003116] = "b", -- ㄖ
  [0x01003117] = "y", -- ㄗ
  [0x01003118] = "h", -- ㄘ
  [0x01003119] = "n", -- ㄙ
  [0x01003127] = "u", -- ㄧ
  [0x01003128] = "j", -- ㄨ
  [0x01003129] = "m", -- ㄩ
  [0x0100311a] = "8", -- ㄚ
  [0x0100311b] = "i", -- ㄛ
  [0x0100311c] = "k", -- ㄜ
  [0x0100311d] = ",", -- ㄝ
  [0x0100311e] = "9", -- ㄞ
  [0x0100311f] = "o", -- ㄟ
  [0x01003120] = "l", -- ㄠ
  [0x01003121] = ".", -- ㄡ
  [0x01003122] = "0", -- ㄢ
  [0x01003123] = "p", -- ㄣ
  [0x01003124] = ";", -- ㄤ
  [0x01003125] = "/", -- ㄥ
  [0x01003126] = "-", -- ㄦ
}

local UNICODE_TONE_TO_DAQIAN = {
  [0x010002c9] = " ", -- ˉ (一聲)
  [0x010002ca] = "6", -- ˊ (二聲)
  [0x010002c7] = "3", -- ˇ (三聲)
  [0x010002cb] = "4", -- ˋ (四聲)
  [0x010002d9] = "7", -- ˙ (輕聲)
}

local DAQIAN_TO_ZHUYIN = {
  ["1"] = "ㄅ", ["q"] = "ㄆ", ["a"] = "ㄇ", ["z"] = "ㄈ",
  ["2"] = "ㄉ", ["w"] = "ㄊ", ["s"] = "ㄋ", ["x"] = "ㄌ",
  ["e"] = "ㄍ", ["d"] = "ㄎ", ["c"] = "ㄏ", ["r"] = "ㄐ",
  ["f"] = "ㄑ", ["v"] = "ㄒ", ["5"] = "ㄓ", ["t"] = "ㄔ",
  ["g"] = "ㄕ", ["b"] = "ㄖ", ["y"] = "ㄗ", ["h"] = "ㄘ",
  ["n"] = "ㄙ", ["u"] = "ㄧ", ["j"] = "ㄨ", ["m"] = "ㄩ",
  ["8"] = "ㄚ", ["i"] = "ㄛ", ["k"] = "ㄜ", [","] = "ㄝ",
  ["9"] = "ㄞ", ["o"] = "ㄟ", ["l"] = "ㄠ", ["."] = "ㄡ",
  ["0"] = "ㄢ", ["p"] = "ㄣ", [";"] = "ㄤ", ["/"] = "ㄥ",
  ["-"] = "ㄦ", [" "] = "ˉ", ["6"] = "ˊ", ["3"] = "ˇ",
  ["4"] = "ˋ", ["7"] = "˙",
}

local DAQIAN_TONE = { [" "] = true, ["6"] = true, ["3"] = true, ["4"] = true, ["7"] = true }

local function format_zhuyin(raw)
  local parts = {}
  for i = 1, #raw do
    local c = raw:sub(i, i)
    parts[#parts + 1] = DAQIAN_TO_ZHUYIN[c] or c
  end
  return table.concat(parts)
end

local function lookup_cangjie_label(cand)
  if not cand or utf8.len(cand.text) ~= 1 then return "" end
  local genuine = cand:get_genuine().text
  if reverse_db then
    local codes = reverse_db:lookup(genuine)
    for code in codes:gmatch("[a-z]+") do
      return cand.text .. "〔" .. code:gsub("[a-z]", roots) .. "〕"
    end
  end
  local ok, ext = pcall(require, "cj_extended")
  if ok and ext and ext.lookup_codes_any then
    local ext_codes = ext.lookup_codes_any(genuine)
    if ext_codes and ext_codes[1] then
      return cand.text .. "〔" .. ext_codes[1]:gsub("[a-z]", roots) .. "（擴）〕"
    end
  end
  return ""
end

local function commit_highlighted(env)
  local ctx = env.engine.context
  local cand = ctx:get_selected_candidate()
  if not cand then
    local comp = ctx.composition
    if not comp:empty() then
      local seg = comp:back()
      if seg and seg.menu then
        cand = seg:get_candidate_at(seg.selected_index or 0)
      end
    end
  end
  if not cand or not cand.text or cand.text == "" or cand.type == "zhuyin_hint" then
    return false
  end
  local ok, ir = pcall(require, "cj_input_roots")
  if ok and ir and ir.remember then
    ir.remember(ctx, cand)
  end
  env.engine:commit_text(cand.text)
  if ctx:get_option("prediction") then
    local rec = ctx.commit_history:back()
    if rec then rec.type = cand.type end
  end
  ctx:clear()
  return true
end

local processor = {}

function processor.init(env)
  reverse_db = reverse_db or ReverseDb("build/cangjie.reverse.bin")
end

function processor.func(key, env)
  if key:release() then return 2 end
  local ctx = env.engine.context
  if ctx:get_option("ascii_mode") then return 2 end

  local ch = key.keycode
  local modified = key:ctrl() or key:alt() or key:super()
  if modified then return 2 end

  local input = ctx.input or ""
  local in_rev = input:sub(1, 1) == "`"

  -- Any Unicode Bopomofo body key starts (or extends) Zhuyin reverse lookup automatically.
  local body_key = UNICODE_TO_DAQIAN[ch]
  if body_key then
    if not in_rev then
      if input ~= "" then
        -- Finish or clear any stray non-Zhuyin composition before starting Zhuyin lookup.
        ctx:clear()
      end
      ctx:push_input("`" .. body_key)
    else
      local body = input:sub(2)
      local has_tone = #body >= 2 and DAQIAN_TONE[body:sub(-1)] == true
      if has_tone then
        -- Replace completed tone query when user starts typing a new Zhuyin symbol.
        ctx:clear()
        ctx:push_input("`" .. body_key)
      else
        ctx:push_input(body_key)
      end
    end
    return 1
  end

  -- Unicode tone keys (ˊ ˇ ˋ ˙ ˉ) only apply when Zhuyin symbols have already been entered.
  local tone_key = UNICODE_TONE_TO_DAQIAN[ch]
  if tone_key then
    if in_rev then
      local body = input:sub(2)
      if #body > 0 then
        local has_tone = #body >= 2 and DAQIAN_TONE[body:sub(-1)] == true
        if has_tone then
          -- Allow changing the tone directly without needing BackSpace first.
          ctx.input = "`" .. body:sub(1, -2) .. tone_key
        else
          ctx:push_input(tone_key)
        end
      end
      return 1
    end
    return 1 -- Swallow stray tone press when idle on Zhuyin keyboard.
  end

  if not in_rev then
    return 2
  end

  local body = input:sub(2)
  local has_tone = #body >= 2 and DAQIAN_TONE[body:sub(-1)] == true

  -- Escape cancels Zhuyin reverse lookup cleanly (e.g. when tapping 倉 / ?123).
  if ch == 0xff1b then
    ctx:clear()
    return 1
  end

  -- BackSpace deletes one Zhuyin symbol; deleting the last symbol clears cleanly.
  if ch == 0xff08 then
    if #body <= 1 then
      ctx:clear()
      return 1
    end
    return 2
  end

  -- Space: if no tone yet, enters first tone (ˉ); if tone already entered, commits #1 candidate.
  if ch == 0x20 then
    if #body == 0 then
      ctx:clear()
      return 1
    end
    if not has_tone then
      ctx:push_input(" ")
    else
      if not commit_highlighted(env) then
        ctx:clear()
      end
    end
    return 1
  end

  -- Enter commits the highlighted candidate (or clears if none).
  if ch == 0xff0d or ch == 0xff8d or key:repr() == "Return" or key:repr() == "KP_Enter" then
    if not commit_highlighted(env) then
      ctx:clear()
    end
    return 1
  end

  return 2
end

local filter = {}

function filter.init(env)
  reverse_db = reverse_db or ReverseDb("build/cangjie.reverse.bin")
end

function filter.func(input, env)
  local ctx = env.engine.context
  local code = ctx.input or ""
  local in_rev = code:sub(1, 1) == "`" and #code > 1
  if not in_rev then
    for cand in input:iter() do
      yield(cand)
    end
    return
  end

  local zhuyin_text = format_zhuyin(code:sub(2))
  local yielded_any = false
  for cand in input:iter() do
    yielded_any = true
    local label = lookup_cangjie_label(cand)
    if label ~= "" then
      cand:get_genuine().preedit = "〔注音〕 " .. zhuyin_text .. "  " .. label
    else
      cand:get_genuine().preedit = "〔注音〕 " .. zhuyin_text
    end
    -- Keep Android's horizontal 8-item candidate bar clean (Chinese chars only).
    yield(ShadowCandidate(cand, cand.type, cand.text, " "))
  end

  if not yielded_any then
    local hint = Candidate("zhuyin_hint", 0, #code, "", "〔注音〕 " .. zhuyin_text)
    hint.preedit = "〔注音〕 " .. zhuyin_text
    yield(hint)
  end
end

M.processor = processor
M.filter = filter
return M
