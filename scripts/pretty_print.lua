-- Меняет то, как печатает System.out.println.
-- Попробуйте: поменять префикс, перевести True/False на русский,
-- вернуть nil — тогда вывод снова станет обычным.
local count = 0

return {
  on_start = function() count = 0 end,
  on_print = function(value, type)
    count = count + 1
    if type == "bool" then
      return string.format("[%d] %s", count, value and "боб" or "не нормас")
    end
    return string.format("[%d] = %d", count, value)
  end,
}
