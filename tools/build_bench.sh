#!/usr/bin/env bash
# Builds bench/c/bench.cpp into out/bench/bench: Clever's C (`clever c --require-noabort`),
# simdjson 5.2.0's amalgamation and yyjson 0.12.0, all with clang $CFLAGS (-O3 -mcpu=native).
set -euo pipefail
cd "$(dirname "$0")/.."
export CLEVER_TV=${CLEVER_TV:-strict}
CFLAGS=${CFLAGS:--O3 -mcpu=native}
mkdir -p out/bench
tools/build_refs.sh
req=--require-noabort; [[ ${EXPERIMENT:-0} == 1 ]] && req=""
tools/clever.sh c json/json.clv $req -o out/bench/clever_json.c > out/bench/noabort.log 2>&1 || { cat out/bench/noabort.log; exit 1; }
tools/clever.sh header json/json.clv -o out/bench/clever_json.h
extra=""; grep -q clever_json_write out/bench/clever_json.h && extra="-DCLEVER_JSON_HAS_WRITE"
clang $CFLAGS -c out/bench/clever_json.c -o out/bench/clever_json.o
clang++ -std=c++20 $CFLAGS $extra -Ideps/simdjson/singleheader -Ideps/yyjson/src -Iout/bench bench/c/bench.cpp \
  out/bench/clever_json.o out/ref/simdjson.o out/ref/yyjson.o -o out/bench/bench
