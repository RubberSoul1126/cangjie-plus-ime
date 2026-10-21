-- Experimental * wildcard lookup over the EXACT cangjie.3-ms source dictionary.
-- Each '*' matches zero or more code letters. Results show the original code.
-- Deliberately separate from ordinary lookup: no changes to regular ranking.
local M = {}

local function load_entries()
  local path = rime_api.get_user_data_dir() .. "\\cangjie.3-ms.dict.yaml"
  local f = io.open(path, "rb")
  if not f then
    -- In case of a forward-slash path returned by another Rime build.
    path = rime_api.get_user_data_dir() .. "/cangjie.3-ms.dict.yaml"
    f = io.open(path, "rb")
  end
  if not f then return nil end

  local entries = {}
  local data_section = false
  for line in f:lines() do
    if data_section then
      -- The source dictionary declares `columns: [code, text, notes]`.
      local code, char = line:match("^([a-z]+)\t([^\t\r\n]+)")
      if code and char and #code <= 5 then
        entries[#entries + 1] = {code, char}
      end
    elseif line:match("^%.%.%.%s*$") then
      data_section = true
    end
  end
  f:close()
  return entries
end

function M.init(env)
  env.entries = load_entries()
end

function M.func(input, seg, env)
  if not input:find("*", 1, true) then return end
  if not input:match("^[a-z*]+$") then return end
  if not env.entries then return end

  if input == "*" then
    -- Keep the wildcard query alive while waiting for a known root.
    yield(Candidate("wildcard_hint", seg.start, seg._end, "*", "請繼續輸入已知字根"))
    return
  end

  local pattern = "^" .. input:gsub("%*", "[a-z]*") .. "$"
  local shown = 0
  local limit = 2000
  for _, entry in ipairs(env.entries) do
    local code, char = entry[1], entry[2]
    if code:match(pattern) then
      yield(Candidate("wildcard", seg.start, seg._end, char, "〔" .. code .. "〕"))
      shown = shown + 1
      if shown >= limit then break end
    end
  end
end

return M
