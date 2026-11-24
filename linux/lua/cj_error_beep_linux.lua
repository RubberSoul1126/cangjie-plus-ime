-- Traditional Cangjie v1.06: invalid-code warning on Linux.
-- Uses PulseAudio/PipeWire's paplay instead of the Windows DLL.
-- Wraps the native speller so other key processors remain unchanged.

local M = {}

local sound_command =
  '/usr/bin/paplay /usr/share/sounds/freedesktop/stereo/dialog-error.oga >/dev/null 2>&1 &'

local function is_root_key(key)
  if key:release() or key:ctrl() or key:alt() or key:super() then
    return false
  end
  local code = key.keycode
  return (code >= 65 and code <= 90) or (code >= 97 and code <= 122)
end

local function is_wildcard_query(input)
  return input:match('^[a-y]+[z%*]') ~= nil
end

function M.init(env)
  env.speller = Component.Processor(env.engine, '', 'speller')
end

function M.fini(env)
  env.speller = nil
end

function M.func(key, env)
  local context = env.engine.context
  local before = context.input or ''
  local should_watch = not context:get_option('ascii_mode')
    and is_root_key(key)
    and not is_wildcard_query(before)

  local result = env.speller:process_key_event(key)

  if should_watch and result == 1 and (context.input or '') == '' then
    -- Play in the background; do not block keyboard input.
    pcall(os.execute, sound_command)
  end

  return result
end

return M
