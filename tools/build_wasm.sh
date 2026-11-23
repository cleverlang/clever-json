#!/usr/bin/env bash
# Builds the two wasm modules: out/wasm/clever_json.wasm (`clever wasm`, the LLVM route,
# SIMD128) and out/wasm/clever_json.direct.wasm (`clever wasm --direct`, Clever's own
# emitter), both with every @noabort obligation required.
set -euo pipefail
cd "$(dirname "$0")/.."
export CLEVER_TV=${CLEVER_TV:-strict}
mkdir -p out/wasm
tools/clever.sh wasm json/json.clv --require-noabort -o out/wasm/clever_json.wasm > out/wasm/llvm.log 2>&1 || { cat out/wasm/llvm.log; exit 1; }
tools/clever.sh wasm json/json.clv --require-noabort --direct -o out/wasm/clever_json.direct.wasm > out/wasm/direct.log 2>&1 || { cat out/wasm/direct.log; exit 1; }
