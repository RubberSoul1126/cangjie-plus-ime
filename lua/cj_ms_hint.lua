-- Display the complete compiled Cangjie code for ordinary candidates.
-- Wildcard search candidates already contain their exact matched source code.
local M = {}

function M.init(env)
  env.lookup = ReverseLookup("cangjie")
end

function M.func(input, env)
  for cand in input:iter() do
    if cand.type ~= "wildcard" and cand.type ~= "wildcard_hint"
       and env.lookup and cand.text then
      local codes = env.lookup:lookup(cand.text)
      if codes and codes ~= "" then
        cand.comment = "〔" .. codes .. "〕"
      end
    end
    yield(cand)
  end
end

return M
