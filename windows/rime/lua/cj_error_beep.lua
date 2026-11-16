-- Cangjie 3 invalid-code sound test for v1.04.1.
-- Wraps Rime's original speller so the sound is emitted only when
-- speller/auto_clear removes an invalid ordinary Cangjie code.
local M = {}

local function file_exists(path)
  local file = io.open(path, 'rb')
  if not file then return false end
  file:close()
  return true
end

local function is_root_key(key)
  if key:release() or key:ctrl() or key:alt() or key:super() then
    return false
  end
  local ch = key.keycode
  return (ch >= 65 and ch <= 90) or (ch >= 97 and ch <= 122)
end

local function is_wildcard_query(input)
  return input:match('^[a-y]+[z%*]') ~= nil
end

local function play_error_sound(env)
  if not env.play_sound then return end

  -- The native function calls Windows PlaySound with SND_ASYNC, so this
  -- returns immediately without starting another process or waiting for the
  -- 32 ms WAV to finish.
  pcall(env.play_sound)
end

function M.init(env)
  -- Keep all of Rime's existing speller behavior, including auto_clear.
  env.speller = Component.Processor(env.engine, '', 'speller')

  local base = rime_api.get_user_data_dir()
  env.sound_module_path = base .. '\\sounds\\cj_error_sound.dll'
  env.sound_path = base .. '\\sounds\\cj_error.wav'
  env.play_sound = nil

  if file_exists(env.sound_module_path) and file_exists(env.sound_path) then
    local loader = package.loadlib(env.sound_module_path,
        'cj_play_error_sound')
    if type(loader) == 'function' then
      env.play_sound = loader
    end
  end
end

function M.fini(env)
  env.speller = nil
  env.play_sound = nil
end

function M.func(key, env)
  local ctx = env.engine.context
  local input_before = ctx.input or ''
  local should_watch = not ctx:get_option('ascii_mode') and
      is_root_key(key) and not is_wildcard_query(input_before)

  -- Let the original native speller process the key first. With
  -- speller/auto_clear: auto, an invalid code is empty on return.
  local result = env.speller:process_key_event(key)

  if should_watch and result == 1 and (ctx.input or '') == '' then
    play_error_sound(env)
  end

  return result
end

return M
