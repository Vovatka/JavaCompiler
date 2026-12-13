# Mini-Java + Lua-расширения

Интерпретатор подмножества Java на C++17 (flex + bison). Поведение интерпретатора можно менять Lua-скриптами без перекомпиляции.

Подробная документация: [`doc/LuaExtensions.docx`](doc/LuaExtensions.docx).

## Сборка

Зависимости (Arch): `sudo pacman -S --needed base-devel cmake flex bison lua pkgconf`

```bash
cmake -S . -B build
cmake --build build -j
```

Если после обновления кода сборка падает на `FlexLexer` / `yyFlexLexer`, удалите старые сгенерированные файлы:
`rm -rf build scanner.cpp parser.cpp location.hh parser.gv` и соберите заново.

## Запуск

```bash
./build/Compiler examples/fib.minijava out                                         # без расширений
./build/Compiler examples/fib.minijava out --ext scripts/pretty_print.lua          # с расширением
./build/Compiler examples/fib.minijava out --ext scripts/pretty_print.lua --watch  # с перезапуском при правках
./run_all_test.sh                                                                   # тесты
```

`out` — файл, куда печатается дерево разбора. Расширения — в `scripts/`.

## Docker

```bash
docker compose up --build
```

Запускает `examples/fib.minijava` с `scripts/pretty_print.lua` в режиме `--watch`; правки в `scripts/` и `examples/` видны без пересборки.

## Что поменять, чтобы увидеть изменение

Запустите с `--watch`, поменяйте формат строки в `scripts/pretty_print.lua` и сохраните: программа сразу перезапустится с новым выводом.

## Как загружается расширение

Каждый `.lua`-файл загружается в отдельный `lua_State` (`luaL_loadfile` + `lua_pcall`) и возвращает таблицу хуков. Интерпретатор вызывает их через `lua_pcall` перед/после вызова метода и перед печатью (`Extensions/ExtensionManager.cpp`, `Visitors/ExecuteVisitor.cpp`). Подробно — в документации.
