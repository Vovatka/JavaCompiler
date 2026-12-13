FROM ubuntu:24.04

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      g++ cmake make flex bison pkg-config liblua5.4-dev \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . .
RUN rm -rf build && cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
 && cmake --build build -j

# По умолчанию: демо-программа с расширением, меняющим вывод.
CMD ["./build/Compiler", "examples/fib.minijava", "/tmp/out", "--ext", "scripts/pretty_print.lua"]
