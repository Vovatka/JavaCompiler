-- Печатает дерево вызовов методов MiniJava в stderr.
-- MAX_DEPTH ограничивает глубину, иначе fib(24) напечатает 75 000 строк.
local MAX_DEPTH = 3

local function fmt_args(call)
  local parts = {}
  for i, v in ipairs(call.args) do
    parts[#parts + 1] = (call.arg_names[i] or "?") .. "=" .. tostring(v)
  end
  return table.concat(parts, ", ")
end

return {
  on_call = function(call)
    if call.depth < MAX_DEPTH then
      minijava.log(string.rep("  ", call.depth) .. "-> " .. call.class .. "."
                   .. call.method .. "(" .. fmt_args(call) .. ")  строка "
                   .. call.line)
    end
  end,
  on_return = function(call, result)
    if call.depth < MAX_DEPTH then
      minijava.log(string.rep("  ", call.depth) .. "<- " .. call.method
                   .. " = " .. tostring(result))
    end
  end,
}
