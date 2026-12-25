-- Experimental Microsoft Cangjie-like Space handling for Rime.
-- No changes are made to the dictionary or Rime global config.
local M = {}
local prediction_contexts = setmetatable({}, {__mode = "k"})
local shared_prediction = nil
local syncing_prediction = false
local prediction_config_path = rime_api.get_user_data_dir() .. "/cj_prediction_state.yaml"
local prediction_config = Config(prediction_config_path)

local function sync_prediction(enabled)
  shared_prediction = enabled
  syncing_prediction = true
  for _, ctx in pairs(prediction_contexts) do
    if ctx:get_option("prediction") ~= enabled then
      ctx:set_option("prediction", enabled)
    end
  end
  syncing_prediction = false
  -- Fcitx's touchscreen menu changes options directly through the API.
  -- Keep its preference in a dedicated file, including across restarts.
  prediction_config:set_bool("enabled", enabled)
  if not prediction_config:save_to_file(prediction_config_path) then
    log.warning("Unable to save Cangjie prediction preference")
  end
end

local function dismiss_prediction_menu(ctx)
  local comp = ctx.composition
  if ctx.input ~= "" or comp:empty() or not comp:back():has_tag("prediction") then
    return false
  end
  -- A mode switch ends the prediction context. The empty raw record
  -- prevents the native predictor from recreating the dismissed menu.
  ctx.commit_history:push("raw", "")
  ctx:clear()
  return true
end

function M.init(env)
  env.waiting = false
  env.saved_input = nil
  env.mode_connection = env.engine.context.option_update_notifier:connect(
    function(ctx, name)
      if name == "prediction" and not syncing_prediction then
        sync_prediction(ctx:get_option("prediction"))
      end
      local entering_english = name == "ascii_mode" and ctx:get_option("ascii_mode")
      local disabling_prediction = name == "prediction" and not ctx:get_option("prediction")
      if not entering_english and not disabling_prediction then return end

      if dismiss_prediction_menu(ctx) and entering_english and not ctx:get_option("ascii_mode") then
        -- Clearing a temporary inline-ASCII composition can reset its mode.
        ctx:set_option("ascii_mode", true)
      end
    end)

  local ctx = env.engine.context
  prediction_contexts[env] = ctx
  if shared_prediction == nil then
    -- Enable prediction on first use and honor an explicitly saved off state.
    local saved_prediction = prediction_config:get_bool("enabled")
    if saved_prediction == nil then
      saved_prediction = Switcher(env.engine).user_config:get_bool("var/option/prediction")
    end
    shared_prediction = saved_prediction ~= false
  end
  ctx:set_option("prediction", shared_prediction)
end

function M.fini(env)
  prediction_contexts[env] = nil
  if env.mode_connection then
    env.mode_connection:disconnect()
    env.mode_connection = nil
  end
  if next(prediction_contexts) == nil then
    shared_prediction = nil
  end
end

local function exact_candidate_count(ctx)
  if not ctx:has_menu() then return 0 end
  local comp = ctx.composition
  if comp:empty() then return 0 end
  local seg = comp:back()
  if not seg or not seg.menu then return 0 end
  -- Ask Rime to load enough candidates to distinguish true duplicates
  -- from prefix completions shown while typing.
  local n = seg.menu:prepare(32)
  local count = 0
  for i = 0, n - 1 do
    local cand = seg:get_candidate_at(i)
    if cand and (cand.type == "table" or cand.type == "user_table" or cand.type == "uniquified") then
      count = count + 1
      if count >= 2 then return count end
    end
  end
  return count
end

-- Explicitly commit the highlighted candidate text, not the raw preedit.
-- context:commit() follows Rime's composition commit path and can commit code
-- instead of Chinese text when a custom waiting state is used.
local function commit_selected_candidate(env, allow_prediction)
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
  if not cand or not cand.text or cand.text == "" then
    -- Never fall through to express_editor and leak the raw Cangjie code.
    return false
  end
  require("cj_input_roots").remember(ctx, cand)
  env.engine:commit_text(cand.text)
  -- Direct commits are recorded as "raw" by Rime. Preserve the candidate
  -- type so next-word prediction can use this Chinese commit on ctx:clear().
  if ctx:get_option("prediction") then
    -- A punctuation key will be processed next. Mark the boundary before
    -- clearing so a fresh prediction menu cannot consume that same key.
    ctx.commit_history:back().type = allow_prediction == false and "punct" or cand.type
  end
  ctx:clear()
  env.waiting = false
  env.saved_input = nil
  return true
end

function M.func(key, env)
  if key:release() then return 2 end

  local ctx = env.engine.context
  -- Clear on Shift-down, before ascii_composer handles Shift-up. This avoids
  -- its inline-ASCII reset and Right Shift's commit_text selection behavior.
  if not key:ctrl() and not key:alt() and not key:super() and
      (key.keycode == 0xffe1 or key.keycode == 0xffe2) then
    dismiss_prediction_menu(ctx)
  end
  if ctx:get_option("ascii_mode") or not ctx:is_composing() then
    env.waiting = false
    env.saved_input = nil
    return 2
  end

  local code = ctx.input
  local ch = key.keycode
  local modified = key:ctrl() or key:alt() or key:super()

  if env.waiting and code ~= env.saved_input then
    env.waiting = false
    env.saved_input = nil
  end

  -- v1.02: Enter must also commit the highlighted Chinese character when
  -- the user has NOT pressed Space yet. This handles inline preview of
  -- complete codes (e.g. 已 / 己) while a completion menu is still open.
  -- Do not intercept Enter without an actual selected Chinese candidate.
  if not env.waiting and not modified and
      (key:repr() == "Return" or key:repr() == "KP_Enter"
       or ch == 0xff0d or ch == 0xff8d) then
    if commit_selected_candidate(env) then
      return 1  -- prevent express_editor from committing raw Cangjie letters
    end
  end

  -- Rime's default key_binder uses period to page forward whenever there
  -- is a menu, and comma to page back on later pages. Treat both as normal
  -- punctuation: first commit the highlighted character, then let Rime's
  -- punctuation handler process the same key after the menu is cleared.
  -- This applies whether or not the first Space was pressed.
  if not modified and (ch == 0x2e or ch == 0x2c or ch == 0x01003002) then
    local cand = ctx:get_selected_candidate()
    if code == "" and cand and cand.type == "prediction" then
      ctx.commit_history:back().type = "punct"
      ctx:clear()
      return 2
    end
    if commit_selected_candidate(env, false) then
      return 2  -- kNoop: continue to punctuator, with no candidate menu
    end
  end

  if env.waiting then
    -- Enter confirms the selected Chinese character, without a newline.
    if not modified and (key:repr() == "Return" or key:repr() == "KP_Enter"
        or ch == 0xff0d or ch == 0xff8d) then
      commit_selected_candidate(env)
      return 1  -- consume Enter; do not submit a chat message yet
    end

    -- A second Space confirms the selected Chinese character.
    if not modified and ch == 0x20 then
      commit_selected_candidate(env)
      return 1
    end

    -- Confirm the Chinese character, then let Rime process the new key.
    if not modified and ((ch >= 65 and ch <= 90)
        or (ch >= 97 and ch <= 122)
        or (ch >= 33 and ch <= 126 and not (ch >= 48 and ch <= 57))) then
      if commit_selected_candidate(env) then
        return 2
      end
      return 1  -- no valid candidate: prevent raw code from leaking
    end

    -- Numeric candidate selection is handled by Rime's selector.
    if not modified and ch >= 48 and ch <= 57 then
      env.waiting = false
      env.saved_input = nil
      return 2
    end

    -- Editing/cancel keys use Rime's built-in behavior.
    if key:repr() == "Escape" or key:repr() == "BackSpace" then
      env.waiting = false
      env.saved_input = nil
    end
    return 2
  end

  -- Do not intercept Space unless the current code has real homographs.
  if not modified and ch == 0x20 and exact_candidate_count(ctx) >= 2 then
    env.waiting = true
    env.saved_input = code
    return 1
  end

  return 2
end

return M
