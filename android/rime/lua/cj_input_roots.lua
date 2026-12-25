-- Android candidate roots in the preedit, including the last committed character.
local M = {}
local reverse_db
local echo_property = "cj_root_echo"
local pending_property = "cj_root_echo_pending"
local radicals = {
  a = "日", b = "月", c = "金", d = "木", e = "水", f = "火", g = "土",
  h = "竹", i = "戈", j = "十", k = "大", l = "中", m = "一", n = "弓",
  o = "人", p = "心", q = "手", r = "口", s = "尸", t = "廿", u = "山",
  v = "女", w = "田", x = "難", y = "卜", z = "符",
}

local function candidate_label(cand, input)
  if not cand or utf8.len(cand.text) ~= 1 then return "" end
  local codes = reverse_db:lookup(cand:get_genuine().text)
  local prefix, suffix = input:match("^([a-y]+)[z%*]([a-y]*)$")
  local fallback
  for code in codes:gmatch("[a-z]+") do
    fallback = fallback or code
    local matches = code:sub(1, #input) == input
    if prefix then
      matches = #code >= #prefix + #suffix and
        code:sub(1, #prefix) == prefix and code:sub(#code - #suffix + 1) == suffix
    end
    if matches then
      return cand.text .. "〔" .. code:gsub("[a-z]", radicals) .. "〕"
    end
  end
  if fallback then
    return cand.text .. "〔" .. fallback:gsub("[a-z]", radicals) .. "〕"
  end
  local ok, ext = pcall(require, "cj_extended")
  if ok and ext then
    local ext_codes = nil
    local is_rev = input:sub(1, 1) == "`"
    if is_rev and ext.lookup_codes_any then
      ext_codes = ext.lookup_codes_any(cand:get_genuine().text)
    elseif ext.lookup_codes then
      ext_codes = ext.lookup_codes(cand:get_genuine().text)
    end
    if ext_codes then
      local ext_fallback
      for _, code in ipairs(ext_codes) do
        ext_fallback = ext_fallback or code
        local matches = (not is_rev) and (code:sub(1, #input) == input)
        if prefix then
          matches = #code >= #prefix + #suffix and
            code:sub(1, #prefix) == prefix and code:sub(#code - #suffix + 1) == suffix
        end
        if matches then
          return cand.text .. "〔" .. code:gsub("[a-z]", radicals) .. "〕"
        end
      end
      if ext_fallback then
        local suffix_tag = is_rev and "（擴）" or ""
        return cand.text .. "〔" .. ext_fallback:gsub("[a-z]", radicals) .. suffix_tag .. "〕"
      end
    end
  end
  return ""
end

-- The two existing explicit commit handlers bypass Context.commit_notifier.
function M.remember(ctx, cand)
  local label = ""
  if cand and cand.type ~= "punct" then
    label = candidate_label(cand, ctx.input or "")
  end
  ctx:set_property(echo_property, label)
  ctx:set_property(pending_property, label ~= "" and "1" or "")
end

local function show_echo(ctx)
  local label = ctx:get_property(echo_property)
  if ctx.input ~= "" then
    ctx:set_property(echo_property, "")
    ctx:set_property(pending_property, "")
    return
  end
  if label == "" or ctx:get_option("ascii_mode") then return end
  local comp = ctx.composition
  if comp:empty() then
    if ctx:get_property(pending_property) ~= "1" then
      -- An external reset/hide should also be able to dismiss the old hint.
      ctx:set_property(echo_property, "")
      return
    end
    -- A zero-length, candidate-free segment carries a display-only prompt.
    -- The processor removes it before the next key reaches the normal handlers.
    local seg = Segment(0, 0)
    seg.tags = Set({"phony", "cj_root_echo"})
    seg.prompt = label
    comp:push_back(seg)
  else
    local seg = comp:back()
    if seg:has_tag("prediction") or seg:has_tag("cj_root_echo") then
      seg.prompt = label
    end
  end
  ctx:set_property(pending_property, "")
end

local function clear_echo(ctx)
  ctx:set_property(echo_property, "")
  ctx:set_property(pending_property, "")
  local comp = ctx.composition
  if comp:empty() then return false end
  local seg = comp:back()
  if seg:has_tag("cj_root_echo") then
    ctx.commit_history:push("raw", "")
    ctx:clear()
    return true
  end
  if seg:has_tag("prediction") then seg.prompt = "" end
  return false
end

function M.init(env)
  reverse_db = reverse_db or ReverseDb("build/cangjie.reverse.bin")
  local ctx = env.engine.context
  env.commit_connection = ctx.commit_notifier:connect(function(context)
    local cand = context:get_selected_candidate()
    if cand and cand.text == context:get_commit_text() then
      M.remember(context, cand)
    else
      context:set_property(echo_property, "")
      context:set_property(pending_property, "")
    end
  end)
  env.update_connection = ctx.update_notifier:connect(show_echo)
  env.option_connection = ctx.option_update_notifier:connect(function(context, name)
    if name == "ascii_mode" and context:get_option("ascii_mode") then
      clear_echo(context)
    end
  end)
end

function M.fini(env)
  env.commit_connection:disconnect()
  env.update_connection:disconnect()
  env.option_connection:disconnect()
end

local function dismiss_prediction(ctx)
  local comp = ctx.composition
  if ctx.input ~= "" or comp:empty() or not comp:back():has_tag("prediction") then
    return false
  end
  ctx:set_property(echo_property, "")
  ctx:set_property(pending_property, "")
  ctx.commit_history:push("raw", "")
  ctx:clear()
  return true
end

function M.processor(key, env)
  if key:release() then return 2 end
  local ctx = env.engine.context
  local ch = key.keycode
  local modified = key:ctrl() or key:alt() or key:super()
  if not modified and ch == 0xffc9 then
    -- F12 is sent by the Android ?123 macro key to clear idle prediction/echo
    -- without disturbing an active Cangjie composition.
    if not ctx.composition:empty() and ctx.composition:back():has_tag("cj_root_echo") then
      clear_echo(ctx)
    else
      dismiss_prediction(ctx)
    end
    return 1
  end
  local repr = key:repr()
  local is_enter = repr == "Return" or repr == "KP_Enter"
      or ch == 0xff0d or ch == 0xff8d
  local is_non_letter_char = (ch >= 33 and ch <= 126
      and not (ch >= 65 and ch <= 90)
      and not (ch >= 97 and ch <= 122))
      or (ch >= 0xffaa and ch <= 0xffbd)
      or ch >= 0x01000000
  local removed_echo = false
  if not ctx.composition:empty() and ctx.composition:back():has_tag("cj_root_echo") then
    removed_echo = clear_echo(ctx)
  elseif not modified and (ch == 0x20 or ch == 0xff08 or is_enter or is_non_letter_char)
      and dismiss_prediction(ctx) then
    return 2
  elseif (ch >= 33 and ch <= 126 and not (ch >= 48 and ch <= 57)) or
      ch == 0xff08 or ch == 0xff1b or ch == 0xffff or
      ch == 0xffe1 or ch == 0xffe2 then
    clear_echo(ctx)
  end
  if removed_echo and ch == 0xff1b then return 1 end
  return 2
end

function M.func(input, env)
  local ctx = env.engine.context
  local code = ctx.input or ""
  local is_cangjie = code:match("^[a-z]+$") or code:match("^[a-y]+%*[a-y]*$")
  for cand in input:iter() do
    if is_cangjie and cand.type ~= "wildcard_hint" then
      local label = candidate_label(cand, code)
      if label ~= "" then
        -- Each candidate supplies its own full code as the highlight changes.
        cand:get_genuine().preedit = code .. "\t " .. label
        -- A blank override works with older Lua bindings that inherit empty
        -- comments. Android's CandidateItemUi ignores blank comments entirely.
        cand = ShadowCandidate(cand, cand.type, cand.text, " ")
      end
    end
    yield(cand)
  end
end

return M
