-- Cangjie+ Daqian Zhuyin (標準注音) reverse lookup module.
-- Triggered by backtick (`) when idle:
--   1. Lone ` immediately shows a clean 〔反查倉頡字根〕 prompt (blank label, no punct menu).
--      Pressing ` a second time commits a literal backtick (`).
--   2. Phase 1 (before tone, unlocked): live candidates appear with ⇧1..⇧5 labels.
--      - All 37 Daqian Zhuyin keys and 5 tone keys (Space=ˉ, 6=ˊ, 3=ˇ, 4=ˋ, 7=˙) type Zhuyin.
--      - Shift+1..9 (or Numpad 1..9) immediately select a candidate on the current page.
--      - Enter immediately commits the highlighted candidate.
--      - Down / Tab lock into Phase 2 (1..5 selection mode) without requiring a tone.
--   3. Phase 2 (after tone, or locked via Down / Tab): labels switch to 1..5.
--      - Main-row 1..9, Shift+1..9, and Numpad 1..9 immediately select candidates.
--      - Space / Enter commit the highlighted candidate with root echo.
--      - -/= and PageUp/Down page candidates; Up/Down move highlight.
--      - BackSpace unlocks (if locked without tone) or deletes the tone key back to Phase 1.
--   4. Filter: annotates 30K extended-layer characters with Cangjie 3 roots plus （擴）,
--      and prepends live Zhuyin symbols (e.g. 〔ㄨㄛˇ〕) to candidate #1.
local M = {}

local roots = {
  a = "日", b = "月", c = "金", d = "木", e = "水", f = "火", g = "土",
  h = "竹", i = "戈", j = "十", k = "大", l = "中", m = "一", n = "弓",
  o = "人", p = "心", q = "手", r = "口", s = "尸", t = "廿", u = "山",
  v = "女", w = "田", x = "難", y = "卜", z = "符",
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

local function format_zhuyin(raw)
  local parts = {}
  for i = 1, #raw do
    local c = raw:sub(i, i)
    parts[#parts + 1] = DAQIAN_TO_ZHUYIN[c] or c
  end
  return table.concat(parts)
end

local DAQIAN_BODY = {}
for c in ("1qaz2wsxedcrfv5tgbyhnujm8ik,9ol.0p;/-"):gmatch(".") do
  DAQIAN_BODY[c] = true
end

local DAQIAN_TONE = { [" "] = true, ["6"] = true, ["3"] = true, ["4"] = true, ["7"] = true }

local SHIFT_DIGIT_MAP = {
  [0x21] = 1, -- !
  [0x40] = 2, -- @
  [0x23] = 3, -- #
  [0x24] = 4, -- $
  [0x25] = 5, -- %
  [0x5e] = 6, -- ^
  [0x26] = 7, -- &
  [0x2a] = 8, -- *
  [0x28] = 9, -- (
}

local SHIFT_LABELS = { "⇧1", "⇧2", "⇧3", "⇧4", "⇧5", "⇧6", "⇧7", "⇧8", "⇧9", "⇧0" }
local BLANK_LABELS = { " ", " ", " ", " ", " ", " ", " ", " ", " ", " " }

local function apply_alt_labels(env, mode)
  if env.alt_label_mode == mode then return end
  local cfg = env.engine and env.engine.schema and env.engine.schema.config
  if not cfg or not ConfigList or not ConfigValue then return end
  local ok = pcall(function()
    local lst = ConfigList()
    if mode == "shift" then
      for _, v in ipairs(SHIFT_LABELS) do
        lst:append(ConfigValue(v).element)
      end
    elseif mode == "blank" then
      for _, v in ipairs(BLANK_LABELS) do
        lst:append(ConfigValue(v).element)
      end
    end
    cfg:set_item("menu/alternative_select_labels", lst.element)
  end)
  if ok then
    env.alt_label_mode = mode
  end
end

local function has_real_candidates(ctx)
  local comp = ctx.composition
  if comp:empty() then return false end
  local seg = comp:back()
  if not seg or not seg.menu then return false end
  seg.menu:prepare(1)
  local cand = seg:get_candidate_at(0)
  return cand ~= nil and cand.type ~= "zhuyin_hint" and cand.text ~= ""
end

local function sync_labels(env, ctx)
  local input = ctx.input or ""
  if input:sub(1, 1) ~= "`" then
    env.select_locked = false
    apply_alt_labels(env, "none")
    return
  end
  local body = input:sub(2)
  if #body == 0 then
    env.select_locked = false
    apply_alt_labels(env, "blank")
    return
  end
  local has_tone = #body >= 2 and DAQIAN_TONE[body:sub(-1)] == true
  if not has_real_candidates(ctx) then
    apply_alt_labels(env, "blank")
  elseif has_tone or env.select_locked then
    apply_alt_labels(env, "none")
  else
    apply_alt_labels(env, "shift")
  end
end

local function shifted_or_numpad_digit(key)
  local ch_code = key.keycode
  if ch_code >= 0xffb1 and ch_code <= 0xffb9 then
    return ch_code - 0xffb0
  end
  if key:shift() then
    if ch_code >= 0x31 and ch_code <= 0x39 then
      return ch_code - 0x30
    end
    return SHIFT_DIGIT_MAP[ch_code]
  end
  return nil
end

local function dismiss_idle_menus(ctx)
  local comp = ctx.composition
  if ctx.input == "" and not comp:empty() then
    local seg = comp:back()
    if seg:has_tag("prediction") or seg:has_tag("cj_root_hint") then
      ctx.commit_history:push("raw", "")
      ctx:clear()
    end
  end
end

local function commit_candidate(env, cand)
  local ctx = env.engine.context
  if not cand or not cand.text or cand.text == "" or cand.type == "zhuyin_hint" then
    return false
  end
  env.select_locked = false
  local ok, cr = pcall(require, "cj_committed_roots")
  if ok and cr and cr.remember then
    cr.remember(ctx, cand, true)
  end
  local ok_p, pred = pcall(require, "cj_predict_linux")
  if ok_p and pred and pred.remember then
    pred.remember(ctx, cand.text)
  end
  env.engine:commit_text(cand.text)
  if ctx:get_option("prediction") then
    local rec = ctx.commit_history:back()
    if rec then rec.type = cand.type end
  end
  ctx:clear()
  return true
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
  return commit_candidate(env, cand)
end

local function select_on_current_page(env, pos_1based)
  local ctx = env.engine.context
  local comp = ctx.composition
  if comp:empty() then return false end
  local seg = comp:back()
  if not seg or not seg.menu then return false end
  local page_size = env.engine.schema.page_size or 5
  if pos_1based < 1 or pos_1based > page_size then return false end
  local page_no = math.floor((seg.selected_index or 0) / page_size)
  local target_idx = page_no * page_size + (pos_1based - 1)
  seg.menu:prepare(target_idx + 1)
  local cand = seg:get_candidate_at(target_idx)
  return commit_candidate(env, cand)
end

local function page_prev(env)
  local ctx = env.engine.context
  local comp = ctx.composition
  if comp:empty() then return end
  local seg = comp:back()
  if not seg then return end
  local page_size = env.engine.schema.page_size or 5
  local cur = seg.selected_index or 0
  if cur >= page_size then
    seg.selected_index = math.floor(cur / page_size - 1) * page_size
  end
end

local function page_next(env)
  local ctx = env.engine.context
  local comp = ctx.composition
  if comp:empty() then return end
  local seg = comp:back()
  if not seg or not seg.menu then return end
  local page_size = env.engine.schema.page_size or 5
  local cur = seg.selected_index or 0
  local next_start = (math.floor(cur / page_size) + 1) * page_size
  if seg.menu:prepare(next_start + 1) > next_start then
    seg.selected_index = next_start
  end
end

local processor = {}

function processor.init(env)
  env.alt_label_mode = "none"
  env.select_locked = false
  local ctx = env.engine.context
  env.update_conn = ctx.update_notifier:connect(function(c)
    sync_labels(env, c)
  end)
end

function processor.fini(env)
  if env.update_conn then
    env.update_conn:disconnect()
    env.update_conn = nil
  end
  apply_alt_labels(env, "none")
end

function processor.func(key, env)
  if key:release() then return 2 end
  local ctx = env.engine.context
  if ctx:get_option("ascii_mode") then return 2 end

  local ch_code = key.keycode
  local modified = key:ctrl() or key:alt() or key:super()
  local input = ctx.input or ""

  -- Enter Zhuyin reverse lookup on unmodified backtick (` = 0x60) when idle.
  -- Shift+~ sends 0x7e (~) and continues to produce full-width ～ normally.
  if input == "" then
    env.select_locked = false
    if not modified and not key:shift() and ch_code == 0x60 then
      dismiss_idle_menus(ctx)
      ctx:push_input("`")
      return 1
    end
    return 2
  end

  if input:sub(1, 1) ~= "`" then
    env.select_locked = false
    return 2
  end

  -- Inside Zhuyin reverse lookup mode (`...):
  if modified then return 2 end

  -- Escape cancels reverse lookup cleanly.
  if ch_code == 0xff1b then
    env.select_locked = false
    ctx:clear()
    return 1
  end

  local body = input:sub(2)
  local has_tone = #body >= 2 and DAQIAN_TONE[body:sub(-1)] == true

  -- BackSpace: if locked into selection without tone, unlock back to Phase 1;
  -- otherwise let express_editor delete one key (deleting tone returns to Phase 1, deleting ` exits).
  if ch_code == 0xff08 then
    if env.select_locked and not has_tone then
      env.select_locked = false
      sync_labels(env, ctx)
      return 1
    end
    env.select_locked = false
    return 2
  end

  -- Double-tapping ` with no Zhuyin entered outputs a literal backtick (`).
  if #body == 0 and not key:shift() and ch_code == 0x60 then
    env.select_locked = false
    ctx:clear()
    env.engine:commit_text("`")
    return 1
  end

  -- Enter commits the highlighted candidate (or cancels if still on empty hint).
  if ch_code == 0xff0d or ch_code == 0xff8d or key:repr() == "Return" or key:repr() == "KP_Enter" then
    env.select_locked = false
    if #body == 0 or not commit_highlighted(env) then
      ctx:clear()
    end
    return 1
  end

  -- Shift+1..9 and Numpad 1..9 immediately select candidates in BOTH Phase 1 and Phase 2.
  if #body > 0 then
    local quick_pos = shifted_or_numpad_digit(key)
    if quick_pos then
      select_on_current_page(env, quick_pos)
      return 1
    end
  end

  local in_select_mode = has_tone or env.select_locked

  if not in_select_mode then
    -- Phase 1: typing Zhuyin symbols & tone (labels show ⇧1..⇧5).
    -- Down (0xff54) or Tab (0xff09) locks into Phase 2 (1..5 selection) without requiring a tone.
    if #body > 0 and not key:shift() and (ch_code == 0xff54 or ch_code == 0xff09) and has_real_candidates(ctx) then
      env.select_locked = true
      if ch_code == 0xff54 then
        local comp = ctx.composition
        if not comp:empty() then
          local seg = comp:back()
          if seg and seg.menu then
            local next_idx = (seg.selected_index or 0) + 1
            if seg.menu:prepare(next_idx + 1) > next_idx then
              seg.selected_index = next_idx
            end
          end
        end
      end
      sync_labels(env, ctx)
      return 1
    end
    -- '=' (not a Daqian key) pages forward even in Phase 1.
    if #body > 0 and not key:shift() and ch_code == 0x3d then
      page_next(env)
      return 1
    end
    if ch_code == 0x20 then
      if #body > 0 then
        ctx:push_input(" ")
      end
      return 1
    end
    if ch_code >= 0x21 and ch_code <= 0x7e and not key:shift() then
      local c = string.char(ch_code):lower()
      if DAQIAN_BODY[c] then
        ctx:push_input(c)
        return 1
      end
      if #body > 0 and DAQIAN_TONE[c] then
        ctx:push_input(c)
        return 1
      end
    end
    return 2
  else
    -- Phase 2: tone entered or selection-locked (labels show 1..5).
    -- Space commits highlighted candidate; 1..9 select on current page; -/= page.
    if ch_code == 0x20 then
      if not commit_highlighted(env) then
        env.select_locked = false
        ctx:clear()
      end
      return 1
    end
    if not key:shift() and ch_code >= 0x31 and ch_code <= 0x39 then
      local pos = ch_code - 0x30
      select_on_current_page(env, pos)
      return 1
    end
    if not key:shift() and ch_code == 0x2d then
      page_prev(env)
      return 1
    end
    if not key:shift() and ch_code == 0x3d then
      page_next(env)
      return 1
    end
    return 2
  end
end

local translator = {}

function translator.init(env) end

function translator.func(input, seg, env)
  if input == "`" and seg:has_tag("reverse_lookup") then
    yield(Candidate("zhuyin_hint", seg.start, seg._end, "", "〔反查倉頡字根〕"))
  end
end

local filter = {}

function filter.init(env) end

function filter.func(input, env)
  local ctx = env.engine.context
  local code = ctx.input or ""
  local is_lone_prefix = code == "`"
  local in_rev = code:sub(1, 1) == "`" and #code > 1
  local zhuyin_label = in_rev and ("〔" .. format_zhuyin(code:sub(2)) .. "〕") or nil
  local ext = nil
  if in_rev then
    local ok, mod = pcall(require, "cj_extended")
    if ok then ext = mod end
  end

  local first = true
  local yielded_any = false
  for cand in input:iter() do
    if is_lone_prefix then
      if cand.type == "zhuyin_hint" then
        yielded_any = true
        yield(cand)
      end
    else
      if in_rev and cand.type ~= "zhuyin_hint" then
        if (cand.comment == nil or cand.comment == "") and
            utf8.len(cand.text) == 1 and ext and ext.lookup_codes_any then
          local ext_codes = ext.lookup_codes_any(cand:get_genuine().text)
          if ext_codes and ext_codes[1] then
            cand.comment = ext_codes[1]:gsub("[a-z]", roots) .. "（擴）"
          end
        end
        if first and zhuyin_label then
          local old_comment = cand.comment or ""
          cand.comment = zhuyin_label .. (old_comment ~= "" and (" " .. old_comment) or "")
        end
        first = false
      end
      yielded_any = true
      yield(cand)
    end
  end

  -- Keep typed Zhuyin visible even for partial/unmatched key sequences (e.g. ㄅㄉ).
  if in_rev and not yielded_any and zhuyin_label then
    yield(Candidate("zhuyin_hint", 0, #code, "", zhuyin_label))
  end
end

M.processor = processor
M.translator = translator
M.filter = filter
return M
