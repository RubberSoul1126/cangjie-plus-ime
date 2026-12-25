-- Rime Cangjie 3 wildcard key handler v1.04.
-- Space / Enter commit the selected wildcard Chinese character.
-- Punctuation confirms it and is then passed to Rime.
-- Letters EXTEND the known suffix; unlike v1.02, they do NOT auto-commit.
-- A second * or z is rejected (one wildcard per query).
local M = {}

local function selected_wildcard(env)
  local ctx = env.engine.context
  local cand = ctx:get_selected_candidate()
  if not cand and not ctx.composition:empty() then
    local seg = ctx.composition:back()
    if seg and seg.menu then
      cand = seg:get_candidate_at(seg.selected_index or 0)
    end
  end
  if cand and cand.type == 'wildcard' and cand.text and cand.text ~= '' then
    return cand
  end
  return nil
end

local function finish(env, show_roots)
  local ctx = env.engine.context
  local cand = selected_wildcard(env)
  if cand then
    require('cj_committed_roots').remember(ctx, cand, show_roots)
    local ok_p, pred = pcall(require, 'cj_predict_linux')
    if ok_p and pred then
      if show_roots == false then
        if pred.suppress then pred.suppress(ctx) end
      else
        if pred.remember then pred.remember(ctx, cand.text) end
      end
    end
    env.engine:commit_text(cand.text)
    if ctx:get_option('prediction') then
      local rec = ctx.commit_history:back()
      if rec then rec.type = cand.type end
    end
  end
  -- Clear incomplete/invalid queries instead of committing raw roman letters
  -- or the ellipsis that is used as a visual hint.
  ctx:clear()
  return cand ~= nil
end

function M.func(key, env)
  if key:release() then return 2 end
  local ctx = env.engine.context
  if ctx:get_option('ascii_mode') then return 2 end
  local input = ctx.input or ''
  local prefix, suffix = input:match('^([a-y]+)[z%*]([a-y]*)$')
  if not prefix then return 2 end
  local modified = key:ctrl() or key:alt() or key:super()
  if modified then return 2 end

  local ch = key.keycode
  local repr = key:repr()
  if repr == 'Return' or repr == 'KP_Enter' or
      ch == 0xff0d or ch == 0xff8d or ch == 0x20 then
    finish(env)
    return 1
  end

  -- Do not allow another wildcard while a wildcard query is already active.
  -- (Shift+8 produces '*' on a typical US keyboard.)
  if ch == 0x2a or ch == 0x7a or ch == 0x5a then return 1 end

  -- Numbers are used to select a candidate. Never select the placeholder.
  if ch >= 48 and ch <= 57 then
    if #suffix == 0 or not selected_wildcard(env) then return 1 end
    return 2
  end

  -- A further root may extend the known suffix, e.g. yrzb -> yrzbn.
  -- The user confirms the chosen character with Space / Enter / a digit.
  if (ch >= 97 and ch <= 121) or (ch >= 65 and ch <= 89) then
    return 2
  end

  -- A non-letter punctuation key confirms the current highlighted candidate
  -- and is then processed as normal punctuation by Rime.
  if ch >= 33 and ch <= 126 then
    finish(env, false)
    return 2
  end

  -- BackSpace / Escape / arrow keys keep Rime's standard editing/navigation.
  return 2
end
return M
