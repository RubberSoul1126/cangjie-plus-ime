-- Show the last committed character's full roots in Weasel's candidate window.
local M = {}
local reverse_db
local label_property = "cj_committed_roots"
local pending_property = "cj_committed_roots_pending"
local radicals = {
  a = "日", b = "月", c = "金", d = "木", e = "水", f = "火", g = "土",
  h = "竹", i = "戈", j = "十", k = "大", l = "中", m = "一", n = "弓",
  o = "人", p = "心", q = "手", r = "口", s = "尸", t = "廿", u = "山",
  v = "女", w = "田", x = "難", y = "卜", z = "符",
}

local function reset_label(ctx)
  ctx:set_property(label_property, "")
  ctx:set_property(pending_property, "")
end

local function candidate_label(ctx, cand)
  if not cand or cand.type == "punct" or utf8.len(cand.text) ~= 1 then return "" end
  local input = ctx.input or ""
  local prefix, suffix = input:match("^([a-y]+)[z%*]([a-y]*)$")
  local fallback
  for code in reverse_db:lookup(cand:get_genuine().text):gmatch("[a-z]+") do
    fallback = fallback or code
    local matches = code:sub(1, #input) == input
    if prefix then
      matches = #code >= #prefix + #suffix and code:sub(1, #prefix) == prefix and
        code:sub(#code - #suffix + 1) == suffix
    end
    if matches then
      return cand.text .. "〔" .. code:gsub("[a-z]", radicals) .. "〕"
    end
  end
  if fallback then return cand.text .. "〔" .. fallback:gsub("[a-z]", radicals) .. "〕" end
  local ok, ext = pcall(require, "cj_extended")
  if ok and ext and ext.lookup_codes then
    local ext_codes = ext.lookup_codes(cand:get_genuine().text)
    if ext_codes then
      local ext_fallback
      for _, code in ipairs(ext_codes) do
        ext_fallback = ext_fallback or code
        local matches = code:sub(1, #input) == input
        if prefix then
          matches = #code >= #prefix + #suffix and code:sub(1, #prefix) == prefix and
            code:sub(#code - #suffix + 1) == suffix
        end
        if matches then
          return cand.text .. "〔" .. code:gsub("[a-z]", radicals) .. "〕"
        end
      end
      if ext_fallback then
        return cand.text .. "〔" .. ext_fallback:gsub("[a-z]", radicals) .. "〕"
      end
    end
  end
  return ""
end

function M.remember(ctx, cand, enabled)
  if enabled == false then
    reset_label(ctx)
    return
  end
  local label = candidate_label(ctx, cand)
  ctx:set_property(label_property, label)
  ctx:set_property(pending_property, label ~= "" and "1" or "")
end

local function show_hint(ctx)
  if ctx.input ~= "" then
    reset_label(ctx)
    return
  end
  local label = ctx:get_property(label_property)
  if label == "" or ctx:get_option("ascii_mode") then return end
  if ctx.composition:empty() then
    if ctx:get_property(pending_property) ~= "1" then
      reset_label(ctx)
      return
    end
    local seg = Segment(0, 0)
    seg.tags = Set({"phony", "cj_root_hint"})
    seg.menu = Menu()
    seg.menu:add_translation(Translation(function()
      -- Empty candidate text keeps the displayed roots out of committed text.
      yield(Candidate("cj_root_hint", 0, 0, "", label))
    end))
    seg.menu:prepare(1)
    ctx.composition:push_back(seg)
  end
  ctx:set_property(pending_property, "")
end

local function clear_hint(ctx)
  reset_label(ctx)
  if not ctx.composition:empty() and ctx.composition:back():has_tag("cj_root_hint") then
    ctx.commit_history:push("raw", "")
    ctx:clear()
    return true
  end
  return false
end

function M.init(env)
  reverse_db = reverse_db or ReverseDb("build/cangjie.reverse.bin")
  env.normal_select_keys = env.engine.schema.select_keys
  local ctx = env.engine.context
  env.commit_connection = ctx.commit_notifier:connect(function(context)
    local cand = context:get_selected_candidate()
    if cand and cand.type == "cj_root_hint" then
      reset_label(context)
      context.commit_history:push("raw", "")
    elseif cand and cand.text == context:get_commit_text() then
      M.remember(context, cand)
    else
      reset_label(context)
    end
  end)
  env.update_connection = ctx.update_notifier:connect(function(context)
    show_hint(context)
    local comp = context.composition
    if not comp:empty() and comp:back():has_tag("cj_root_hint") then
      -- Schema.select_keys belongs to this session. A blank first label also
      -- prevents Weasel from supplying its fallback numeric label.
      env.engine.schema.select_keys = " "
    else
      env.engine.schema.select_keys = env.normal_select_keys
    end
  end)
  env.option_connection = ctx.option_update_notifier:connect(function(context, name)
    if name == "ascii_mode" and context:get_option("ascii_mode") then
      clear_hint(context)
    end
  end)
end

function M.fini(env)
  env.commit_connection:disconnect()
  env.update_connection:disconnect()
  env.option_connection:disconnect()
  env.engine.schema.select_keys = env.normal_select_keys
end

function M.func(key, env)
  if key:release() then return 2 end
  local removed = clear_hint(env.engine.context)
  if removed and key.keycode == 0xff1b then return 1 end
  return 2
end

return M
