-- Считает вызовы каждого метода и печатает отчёт в конце программы.
local calls = {}
local started

return {
  on_start = function(file)
    calls = {}
    started = os.clock()
  end,
  on_call = function(call)
    local key = call.class .. "." .. call.method
    calls[key] = (calls[key] or 0) + 1
  end,
  on_finish = function(ok, err)
    minijava.log(string.format("--- профиль (%.3f с, %s) ---",
                               os.clock() - started, ok and "ok" or err))
    local keys = {}
    for k in pairs(calls) do keys[#keys + 1] = k end
    table.sort(keys, function(a, b) return calls[a] > calls[b] end)
    for _, k in ipairs(keys) do
      minijava.log(string.format("%-20s %8d вызовов", k, calls[k]))
    end
  end,
}
