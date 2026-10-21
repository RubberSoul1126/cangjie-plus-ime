-- Experimental Microsoft Cangjie-like Space handling for Rime.
-- No changes are made to the dictionary or Rime global config.
local M = {}

function M.init(env)
  env.waiting = false
  env.saved_input = nil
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
local function commit_selected_candidate(env)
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
  env.engine:commit_text(cand.text)
  ctx:clear()
  env.waiting = false
  env.saved_input = nil
  return true
end

function M.func(key, env)
  if key:release() then return 2 end

  local ctx = env.engine.context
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
  if not modified and (ch == 0x2e or ch == 0x2c) then
    if commit_selected_candidate(env) then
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
