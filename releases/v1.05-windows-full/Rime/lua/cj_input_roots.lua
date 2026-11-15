-- Show the currently typed Cangjie keys as radicals next to the first candidate.
-- Display only. Does not change candidate text, ranking, keyboard handling, or dictionary.
local radicals = {
  a = "日", b = "月", c = "金", d = "木", e = "水", f = "火", g = "土",
  h = "竹", i = "戈", j = "十", k = "大", l = "中", m = "一", n = "弓",
  o = "人", p = "心", q = "手", r = "口", s = "尸", t = "廿", u = "山",
  v = "女", w = "田", x = "難", y = "卜", z = "符",
}

local function show_roots(input, env)
  local code = env.engine.context.input or ""
  local label = nil
  -- Wildcard candidates already show the full matched roots; do not
  -- prepend the typed wildcard code (e.g. 卜符弓 for yzn) to first result.
  -- Normal Cangjie and ZX symbol-code hints are unchanged.
  if not code:match("^[a-y]+[z%*][a-y]*$") and
      code:match("^[a-z]+$") then
    label = "〔" .. code:gsub("[a-z]", radicals) .. "〕"
  end

  local first = true
  for cand in input:iter() do
    if first and label then
      local old_comment = cand.comment or ""
      cand.comment = label .. (old_comment ~= "" and (" " .. old_comment) or "")
    end
    first = false
    yield(cand)
  end
end

return show_roots
