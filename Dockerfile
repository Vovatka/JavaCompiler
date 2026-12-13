FROM ubuntu:24.04

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      g++ cmake make flex libfl-dev bison pkg-config liblua5.4-dev \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY . .

RUN rm -rf build parser.cpp scanner.cpp location.hh parser.gv \
 && cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
 && cmake --build build -j

ENV PROGRAM=examples/fib.minijava \
    EXT=scripts/pretty_print.lua

CMD ./build/Compiler "$PROGRAM" /tmp/out --ext "$EXT" --watch
