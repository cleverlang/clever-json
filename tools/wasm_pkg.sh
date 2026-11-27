#!/usr/bin/env bash
# The wasm build's package: json/ with the files of wasm/ in place of json/'s namesakes
# (stage 1 and UTF-8 validation by SIMD128 compares instead of table lookups and a
# carry-less product), in out/wasm/json. Prints its entry file.
#   tools/wasm_pkg.sh
set -euo pipefail
cd "$(dirname "$0")/.."
d=out/wasm/json
rm -rf "$d"; mkdir -p "$d"
cp json/*.clvr json/clever.toml "$d/"
cp wasm/*.clvr "$d/"
echo "$d/json.clvr"
