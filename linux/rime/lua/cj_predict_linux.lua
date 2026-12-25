-- Pure-Lua next-word predictor for Cangjie+ Linux (Rime >= 1.10, no librime-predict required).
-- Lazily loads lua/cj_predict_tw.tsv ONLY when the F4 `prediction` switch is ON.
-- Mirrors Windows/Android Taiwan conversational prediction ranking and F4 toggle behavior.
local M = {}

local loaded = false
local predict_map = nil

local head_prop = "cj_predict_head"
local pending_prop = "cj_predict_pending"
local suppress_prop = "cj_predict_suppress"

local function try_open(filename)
  local base = rime_api.get_user_data_dir()
  return io.open(base .. "/lua/" .. filename, "rb")
      or io.open(base .. "\\lua\\" .. filename, "rb")
end

local function ensure_loaded()
  if loaded then return predict_map ~= nil end
  loaded = true
  local f = try_open("cj_predict_tw.tsv")
  if not f then return false end

  predict_map = {}
  for line in f:lines() do
    line = line:gsub("\r$", "")
    if line ~= "" and line:sub(1, 1) ~= "#" then
      local tab = line:find("\t", 1, true)
      if tab then
        local head = line:sub(1, tab - 1)
        local rest = line:sub(tab + 1)
        if head ~= "" and rest ~= "" then
          local items = {}
          for w in rest:gmatch("[^\t]+") do
            items[#items + 1] = w
          end
          if #items > 0 then
            predict_map[head] = items
          end
        end
      end
    end
  end
  f:close()
  return true
end

local function last_utf8_char(s)
  if not s or s == "" then return "" end
  local last_pos = nil
  for p in utf8.codes(s) do
    last_pos = p
  end
  if not last_pos then return "" end
  return s:sub(last_pos)
end

local function is_cjk_char(ch)
  if not ch or ch == "" then return false end
  local cp = utf8.codepoint(ch)
  if not cp then return false end
  return (cp >= 0x3400 and cp <= 0x9FFF) or (cp >= 0xF900 and cp <= 0xFAFF) or (cp >= 0x20000 and cp <= 0x2FA1F)
end

local function lookup_predictions(text)
  if not text or text == "" or not ensure_loaded() then return nil end
  local direct = predict_map[text]
  if direct then return direct end
  local tail = last_utf8_char(text)
  if tail ~= "" and tail ~= text then
    return predict_map[tail]
  end
  return nil
end

local function reset_pending(ctx)
  ctx:set_property(head_prop, "")
  ctx:set_property(pending_prop, "")
end

function M.suppress(ctx)
  if not ctx then return end
  ctx:set_property(suppress_prop, "1")
  reset_pending(ctx)
end

function M.remember(ctx, text)
  if not ctx or not ctx:get_option("prediction") or ctx:get_option("ascii_mode") then
    reset_pending(ctx)
    return
  end
  if ctx:get_property(suppress_prop) == "1" then
    ctx:set_property(suppress_prop, "")
    reset_pending(ctx)
    return
  end
  if not text or text == "" or not is_cjk_char(last_utf8_char(text)) then
    reset_pending(ctx)
    return
  end
  ctx:set_property(head_prop, text)
  ctx:set_property(pending_prop, "1")
end

local function has_prediction_menu(ctx)
  local comp = ctx.composition
  return ctx.input == "" and not comp:empty() and comp:back():has_tag("prediction")
end

local function dismiss_menu(ctx)
  reset_pending(ctx)
  if has_prediction_menu(ctx) then
    ctx.commit_history:push("raw", "")
    ctx:clear()
    return true
  end
  return false
end

local function show_predictions(ctx)
  if ctx.input ~= "" or ctx:get_option("ascii_mode") or not ctx:get_option("prediction") then
    reset_pending(ctx)
    return
  end
  if not ctx.composition:empty() then
    ctx:set_property(pending_prop, "")
    return
  end
  if ctx:get_property(pending_prop) ~= "1" then
    return
  end
  ctx:set_property(pending_prop, "")
  local head = ctx:get_property(head_prop)
  ctx:set_property(head_prop, "")
  if head == "" then return end

  local items = lookup_predictions(head)
  if not items or #items == 0 then return end

  local seg = Segment(0, 0)
  seg.tags = Set({"phony", "prediction"})
  seg.menu = Menu()
  seg.menu:add_translation(Translation(function()
    for _, word in ipairs(items) do
      yield(Candidate("prediction", 0, 0, word, ""))
    end
  end))
  seg.menu:prepare(5)
  ctx.composition:push_back(seg)
end

local function commit_prediction_candidate(env, cand)
  local ctx = env.engine.context
  if not cand or not cand.text or cand.text == "" then return false end
  local ok, cr = pcall(require, "cj_committed_roots")
  if ok and cr and cr.remember then
    cr.remember(ctx, cand, true)
  end
  env.engine:commit_text(cand.text)
  M.remember(ctx, cand.text)
  ctx:clear()
  return true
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
  return commit_prediction_candidate(env, cand)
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

local function move_selection(env, delta)
  local ctx = env.engine.context
  local comp = ctx.composition
  if comp:empty() then return end
  local seg = comp:back()
  if not seg or not seg.menu then return end
  local cur = seg.selected_index or 0
  local target = cur + delta
  if target < 0 then return end
  if seg.menu:prepare(target + 1) > target then
    seg.selected_index = target
  end
end

function M.init(env)
  local ctx = env.engine.context
  env.commit_conn = ctx.commit_notifier:connect(function(context)
    if not context:get_option("prediction") or context:get_option("ascii_mode") then
      context:set_property(suppress_prop, "")
      reset_pending(context)
      return
    end
    if context:get_property(suppress_prop) == "1" then
      context:set_property(suppress_prop, "")
      reset_pending(context)
      return
    end
    local cand = context:get_selected_candidate()
    if cand and (cand.type == "punct" or cand.type == "cj_root_hint" or cand.type == "zhuyin_hint") then
      reset_pending(context)
      return
    end
    local committed = context:get_commit_text() or ""
    if committed == "" or not is_cjk_char(last_utf8_char(committed)) then
      reset_pending(context)
      return
    end
    context:set_property(head_prop, committed)
    context:set_property(pending_prop, "1")
  end)

  env.update_conn = ctx.update_notifier:connect(function(context)
    show_predictions(context)
  end)

  env.option_conn = ctx.option_update_notifier:connect(function(context, name)
    if (name == "prediction" and not context:get_option("prediction")) or
        (name == "ascii_mode" and context:get_option("ascii_mode")) then
      dismiss_menu(context)
    end
  end)
end

function M.fini(env)
  if env.commit_conn then env.commit_conn:disconnect(); env.commit_conn = nil end
  if env.update_conn then env.update_conn:disconnect(); env.update_conn = nil end
  if env.option_conn then env.option_conn:disconnect(); env.option_conn = nil end
end

function M.func(key, env)
  if key:release() then return 2 end
  local ctx = env.engine.context
  if not has_prediction_menu(ctx) then return 2 end

  local ch = key.keycode
  local modified = key:ctrl() or key:alt() or key:super()
  if modified then
    dismiss_menu(ctx)
    return 2
  end

  -- Escape dismisses prediction menu cleanly.
  if ch == 0xff1b then
    dismiss_menu(ctx)
    return 1
  end

  -- Space or Enter commits the highlighted prediction candidate.
  if ch == 0x20 or ch == 0xff0d or ch == 0xff8d or key:repr() == "Return" or key:repr() == "KP_Enter" then
    local comp = ctx.composition
    local seg = comp:back()
    local cand = seg and seg.menu and seg:get_candidate_at(seg.selected_index or 0)
    if commit_prediction_candidate(env, cand) then
      return 1
    end
    dismiss_menu(ctx)
    return 2
  end

  -- 1..9 or Numpad 1..9 selects a prediction on the current page.
  if not key:shift() then
    local pos = nil
    if ch >= 0x31 and ch <= 0x39 then
      pos = ch - 0x30
    elseif ch >= 0xffb1 and ch <= 0xffb9 then
      pos = ch - 0xffb0
    end
    if pos then
      if select_on_current_page(env, pos) then
        return 1
      end
      dismiss_menu(ctx)
      return 2
    end
  end

  -- Navigation and paging within predictions.
  if ch == 0x2d or ch == 0xff55 then -- '-' or Page_Up
    page_prev(env)
    return 1
  end
  if ch == 0x3d or ch == 0xff56 then -- '=' or Page_Down
    page_next(env)
    return 1
  end
  if ch == 0xff52 then -- Up
    move_selection(env, -1)
    return 1
  end
  if ch == 0xff54 then -- Down
    move_selection(env, 1)
    return 1
  end

  -- Any other key (Cangjie letters, punctuation, BackSpace, F4, Shift, etc.):
  -- dismiss prediction menu and let Rime process the key normally.
  dismiss_menu(ctx)
  return 2
end

return M
