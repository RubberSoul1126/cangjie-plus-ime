-- Linux may deliver uppercase key symbols without a Caps Lock modifier.
local M = {}

function M.func(key, env)
  if env.engine.context:get_option("ascii_mode") then return 2 end
  if key.keycode == 0xffe5 then return 1 end
  if key:release() or key:ctrl() or key:alt() or key:super() then return 2 end

  local code = key.keycode
  local modifiers = key.modifier
  local caps = math.floor(modifiers / 2) % 2 == 1
  local uppercase = code >= 65 and code <= 90
  if not caps and not uppercase then return 2 end
  if uppercase then code = code + 32 end

  -- The 2023 Lua plugin accepts KeyEvent(string), not KeyEvent(code, mask).
  local normalized = key:repr():gsub("Lock%+", "")
  if uppercase then
    normalized = normalized:sub(1, -2) .. string.char(code)
  end
  return env.engine:process_key(KeyEvent(normalized)) and 1 or 0
end

return M
