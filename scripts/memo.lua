-- Мемоизация: подменяет повторные вызовы чистых методов готовым ответом.
-- Если on_call возвращает значение, интерпретатор НЕ выполняет тело
-- метода, а берёт это значение как результат вызова.
-- fib(24) без расширения — ~150 000 вызовов Fib.fib, с ним — 25.
local PURE = { ["Fib.fib"] = true }
local cache = {}

local function key(call)
  return call.class .. "." .. call.method .. "(" .. table.concat(call.args, ",") .. ")"
end

return {
  on_start = function() cache = {} end,
  on_call = function(call)
    if PURE[call.class .. "." .. call.method] then
      return cache[key(call)]   -- nil, если ещё не считали
    end
  end,
  on_return = function(call, result)
    if PURE[call.class .. "." .. call.method] then
      cache[key(call)] = result
    end
  end,
}
