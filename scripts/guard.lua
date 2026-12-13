-- Защита от бесконечной рекурсии: останавливает программу MiniJava,
-- если глубина вызовов превысила LIMIT. Программа завершится с
-- "Runtime error: остановлено расширением: ...", а не упадёт по стеку.
local LIMIT = 500

return {
  on_call = function(call)
    if call.depth > LIMIT then
      minijava.abort(string.format("глубина рекурсии > %d в %s.%s (строка %d)",
                                   LIMIT, call.class, call.method, call.line))
    end
  end,
}
