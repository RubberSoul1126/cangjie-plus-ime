-- Ignore Caps Lock for Cangjie roots while retaining normal English capitals.
local M = {}

function M.func(key, env)
  if env.engine.context:get_option("ascii_mode") then return 2 end
  -- Swallow both Caps events so the highlighted candidate stays selected.
  if key.keycode == 0xffe5 then return 1 end
  if key:release() then return 2 end
  if not key:caps() or key:ctrl() or key:alt() or key:super() then return 2 end
  local code = key.keycode
  if code >= 65 and code <= 90 then code = code + 32 end

  -- Remove LockMask from navigation and selection keys as well as letters.
  local normalized = KeyEvent(code, key.modifier & ~2)
  return env.engine:process_key(normalized) and 1 or 0
end

return M
