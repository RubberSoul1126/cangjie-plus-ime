-- Rime Cangjie 3 wildcard translator v1.04
-- Supports PREFIX*SUFFIX and PREFIXzSUFFIX, where the gap is 0..N roots.
-- At least one known root is required on both sides; full codes are <= 5 roots.
-- The v1.02 13K index/ranking is reused unchanged.
local M = {}
local roots = {
  a='日', b='月', c='金', d='木', e='水', f='火', g='土',
  h='竹', i='戈', j='十', k='大', l='中', m='一', n='弓',
  o='人', p='心', q='手', r='口', s='尸', t='廿', u='山',
  v='女', w='田', x='難', y='卜', z='符',
}

local function try_open(filename)
  local base = rime_api.get_user_data_dir()
  return io.open(base .. '/lua/' .. filename, 'rb')
      or io.open(base .. '\\lua\\' .. filename, 'rb')
end

function M.init(env)
  env.index = {}
  local f = try_open('cj_13k_star_index.tsv')
  if not f then
    env.error = '找不到萬用碼索引檔 cj_13k_star_index.tsv'
    return
  end
  for line in f:lines() do
    if line:sub(1, 1) ~= '#' then
      local key, code, char = line:match('^([a-y][a-y])\t([a-y]+)\t([^\t\r\n]+)')
      if key and code and char then
        if not env.index[key] then env.index[key] = {} end
        local list = env.index[key]
        list[#list + 1] = {code=code, char=char}
      end
    end
  end
  f:close()
end

function M.func(input, seg, env)
  if not seg:has_tag('cj_star') then return end
  local prefix, suffix = input:match('^([a-y]+)[z%*]([a-y]*)$')
  if not prefix then return end

  if #prefix + #suffix > 5 or env.error then
    return
  end

  -- Keep the candidate window open while waiting for the first known suffix
  -- root.  The candidate text is deliberately empty, so Weasel's inline
  -- preview does not show the raw alphabetic code at the application cursor.
  -- Show the known prefix as Chinese roots, while preserving the wildcard key
  -- exactly as typed (z or *), for example: 〔萬用碼：卜z〕.
  if #suffix == 0 then
    local wildcard = input:sub(-1)
    local shown = prefix:gsub('[a-y]', roots) .. wildcard
    yield(Candidate('wildcard_hint', seg.start, seg._end, '',
      '〔萬用碼：' .. shown .. '〕'))
    return
  end

  -- First and last roots are always known. Reuse the pre-sorted v1.02 bucket.
  local key = prefix:sub(1, 1) .. suffix:sub(-1)
  local items = env.index[key] or {}
  local seen = {}

  local function emit_matches(list)
    if not list then return end
    for _, item in ipairs(list) do
      local code = item.code
      if #code <= 5 and #code >= #prefix + #suffix and
          code:sub(1, #prefix) == prefix and code:sub(-#suffix) == suffix and
          not seen[item.char] then
        seen[item.char] = true
        local radicals = code:gsub('[a-y]', roots)
        local cand = Candidate('wildcard', seg.start, seg._end,
          item.char, '〔' .. radicals .. '〕')
        -- Keep the original typed code available in Rime's composition preedit.
        -- In Weasel preview mode a highlighted *Chinese* candidate still takes
        -- priority; this property does not override the frontend preview mode.
        cand.preedit = input
        yield(cand)
      end
    end
  end

  -- Always emit common-layer matches first (MOE 4808 > top2000 freq > 13K > TW supplement).
  emit_matches(items)

  -- When F4 extended_charset is ON, append extended-layer matches strictly after common layer.
  if env.engine.context:get_option('extended_charset') then
    local ok, ext = pcall(require, 'cj_extended')
    if ok and ext and ext.wildcard_bucket then
      emit_matches(ext.wildcard_bucket(key))
    end
  end

end
return M

