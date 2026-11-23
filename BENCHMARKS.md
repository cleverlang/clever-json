# Benchmarks

clever-json against simdjson 5.2.0, yyjson 0.12.0, serde_json 1.0.150 and sonic-rs 0.5.11,
on an Apple M5 Max (macOS 27.3). Every row is here: wins, ties and losses.

## Method

- **Builds.** Clever's C (`clever c --require-noabort`, the pinned compiler in
  `deps/clever/COMMIT`), simdjson's amalgamation and yyjson are built from source by the
  same clang with `-O3 -mcpu=native` and timed in one process (`bench/c/bench.cpp`).
  simdjson's runtime dispatch picks its `arm64` kernel. serde_json and sonic-rs are built
  with `cargo --release`, fat LTO, one codegen unit and `-C target-cpu=native`, timed in
  `bench/rust`. serde_json uses its default features: without `float_roundtrip` its float
  parsing is faster and not always correctly rounded. The differential tests use
  `float_roundtrip`; the timings don't.
- **Samples.** One sample is a fresh process that times about 40 ms of calls on one file,
  after checking that every call gives the same result. Each row runs 12 rounds. The order
  of the libraries rotates every round, the first round is discarded, and a library's time
  is its median over the other 11. Ratios are Clever's time over the other library's:
  below 1, Clever is faster. Within 5% counts as a tie. The host lock is held throughout,
  and the load average is recorded.
- **Buffers.** Clever's buffers, simdjson's parser and yyjson's pool allocator are
  allocated once, outside the timed loop. serde_json and sonic-rs allocate per call, as
  their APIs do.

## What is compared

| op | clever-json | simdjson | yyjson | serde_json | sonic-rs |
|---|---|---|---|---|---|
| parse | `clever_json_parse`: a tape with unescaped strings and parsed numbers | `dom::parser::parse` | `yyjson_read_opts` (immutable DOM) | `from_slice::<Value>` | `from_slice::<Value>` |
| validate | `clever_json_validate`: no tape | the DOM parse: simdjson has no validator that does less (On Demand validates only what is read) | `yyjson_read_opts` | `from_slice::<IgnoredAny>` (checks the whole text, builds nothing) | the same |
| minify | `clever_json_minify` | `simdjson::minify` (neither validates; identical output) | none | none | none |
| roundtrip | parse, then `clever_json_write` | DOM parse, then `simdjson::to_string` | `yyjson_read_opts`, then `yyjson_write_opts` | `from_slice::<Value>`, then `to_vec` | the same |

Validate is like for like only against serde_json's and sonic-rs's `IgnoredAny`: simdjson's
and yyjson's numbers here are full DOM parses. Roundtrip outputs: Clever's and yyjson's
are identical on every file here (the same digest).

## Summary

- **Against serde_json:** Clever is faster on 17 of 18 rows, 2 to 6 times on parse; the
  other row (canada roundtrip, 0.92) is a tie.
- **Against sonic-rs:** faster on 13 rows, a tie on 1, slower on 4. It loses on canada
  parse and roundtrip and on gsoc-2018 parse and roundtrip.
- **Against simdjson:** faster on 7 rows, a tie on 8, slower on 9.
  - Minify is faster on canada, gsoc-2018 and twitterescaped (0.66 to 0.81) and a tie on
    the other three.
  - Validate is faster on canada and gsoc-2018. It is a tie on the rest, against
    simdjson's DOM parse.
  - **Parse loses on every file, 1.15x to 1.40x.**
- **Against yyjson:** faster on 5 rows, a tie on 2, slower on 11. **Parse loses on five of
  six files (1.11x to 1.58x)**; it ties on gsoc-2018. Roundtrip loses on five (1.23x to
  2.02x).
- **WebAssembly:** a loss, 6 to 12 times yyjson's emscripten build (below).

## Native results

### parse

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 3.94 | 5.31 | 4.89 | 0.66 | 3.05 | 1.35 | 1.24 | **0.17** | **0.77** |
| `citm_catalog` | 1,727,204 | 4.61 | 5.90 | 5.11 | 1.01 | 3.73 | 1.28 | 1.11 | **0.22** | **0.81** |
| `canada` | 2,251,051 | 1.39 | 1.93 | 2.20 | 0.64 | 1.99 | 1.38 | 1.58 | **0.46** | 1.43 |
| `gsoc-2018` | 3,327,831 | 5.39 | 6.17 | 5.12 | 1.82 | 6.94 | 1.15 | 0.95 | **0.34** | 1.29 |
| `github_events` | 65,132 | 4.38 | 5.89 | 4.97 | 0.86 | 3.71 | 1.35 | 1.14 | **0.20** | **0.85** |
| `twitterescaped` | 562,408 | 2.62 | 3.68 | 3.89 | 0.55 | 2.72 | 1.40 | 1.48 | **0.21** | 1.04 |

### validate

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 5.18 | 5.30 | 4.92 | 2.43 | 2.17 | 1.02 | **0.95** | **0.47** | **0.42** |
| `citm_catalog` | 1,727,204 | 5.92 | 5.94 | 5.10 | 2.48 | 2.86 | 1.00 | **0.86** | **0.42** | **0.48** |
| `canada` | 2,251,051 | 2.30 | 1.93 | 2.20 | 2.23 | 2.05 | **0.84** | 0.96 | 0.97 | **0.89** |
| `gsoc-2018` | 3,327,831 | 7.81 | 6.16 | 5.13 | 5.09 | 4.82 | **0.79** | **0.66** | **0.65** | **0.62** |
| `github_events` | 65,132 | 5.76 | 5.90 | 4.98 | 2.65 | 2.29 | 1.02 | **0.86** | **0.46** | **0.40** |
| `twitterescaped` | 562,408 | 3.50 | 3.67 | 3.87 | 1.97 | 1.12 | 1.05 | 1.11 | **0.56** | **0.32** |

### minify

| file | bytes | Clever GB/s | simdjson GB/s | vs simdjson |
|---|---|---|---|---|
| `twitter` | 631,515 | 14.93 | 15.43 | 1.03 |
| `citm_catalog` | 1,727,204 | 14.78 | 15.40 | 1.04 |
| `canada` | 2,251,051 | 22.15 | 14.51 | **0.66** |
| `gsoc-2018` | 3,327,831 | 18.74 | 15.20 | **0.81** |
| `github_events` | 65,132 | 15.52 | 15.45 | 1.00 |
| `twitterescaped` | 562,408 | 22.22 | 14.65 | **0.66** |

### roundtrip

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 2.44 | 2.20 | 3.11 | 0.51 | 1.84 | **0.90** | 1.27 | **0.21** | **0.75** |
| `citm_catalog` | 1,727,204 | 2.94 | 2.81 | 3.87 | 0.84 | 2.30 | 0.95 | 1.32 | **0.29** | **0.78** |
| `canada` | 2,251,051 | 0.50 | 0.74 | 1.01 | 0.46 | 0.87 | 1.47 | 2.02 | **0.92** | 1.73 |
| `gsoc-2018` | 3,327,831 | 3.14 | 3.40 | 2.81 | 1.06 | 3.94 | 1.08 | **0.89** | **0.34** | 1.25 |
| `github_events` | 65,132 | 2.60 | 2.43 | 3.19 | 0.62 | 2.05 | **0.93** | 1.23 | **0.24** | **0.79** |
| `twitterescaped` | 562,408 | 1.79 | 1.75 | 2.32 | 0.43 | 1.63 | 0.98 | 1.30 | **0.24** | **0.91** |

Clever's time over the other library's; **bold**: Clever faster by more than 5%; within 5%: a tie.

| against | Clever faster | tie | Clever slower |
|---|---|---|---|
| simdjson | 7 | 8 | 9 |
| yyjson | 5 | 2 | 11 |
| serde_json | 17 | 1 | 0 |
| sonic-rs | 13 | 1 | 4 |

The raw samples are in `bench/results/2026-11-23-final.json`; an earlier run
(`2026-11-23-run1.json`) agrees within 3% on every row except twitterescaped parse and
roundtrip, which the escape-run change in between improved.

## WebAssembly

`node --no-maglev` (Node 24.14, V8). Clever's two modules (`dist/`) against yyjson built by
emscripten 7.0 with `-O3 -msimd128` (`bench/wasm/yy.c`), and V8's own `JSON.parse` as a
reference point. `JSON.parse` builds JavaScript objects, so it is not like for like.
Medians of 5 rounds of 10 calls (`bench/wasm/bench.mjs`, `bench/wasm/yy.mjs`); GB/s. The
raw output is in `bench/results/2026-11-23-wasm.txt`.

| file | op | Clever LLVM (SIMD128) | Clever `--direct` | yyjson (emscripten) | `JSON.parse` |
|---|---|---|---|---|---|
| twitter | validate | 0.14 | 0.30 | | |
| twitter | parse | 0.14 | 0.24 | 1.84 | 1.15 |
| twitter | roundtrip | 0.14 | 0.20 | 1.36 | |
| canada | validate | 0.15 | 0.26 | | |
| canada | parse | 0.14 | 0.23 | 1.72 | 0.70 |
| canada | roundtrip | 0.11 | 0.16 | 0.70 | |
| citm_catalog | validate | 0.17 | 0.34 | | |
| citm_catalog | parse | 0.17 | 0.30 | 1.61 | 1.39 |
| citm_catalog | roundtrip | 0.16 | 0.27 | 1.63 | |

Stage 1 is almost all of the time (on twitter, 4.5 of 4.6 ms by the LLVM route). It is
written in 64-byte vectors. The LLVM route lowers `laneMask` lane by lane (1,536
`i8x16.extract_lane_u` in the module) and `clmulLo` by its constant-time reference loop.
`--direct` scalarizes every vector. A word-at-a-time stage 1 for wasm would need `@native`,
which cleverlang reserves for its standard library, so both routes run the vector code.

## What still costs speed

- **Parse, every file (1.15x to 1.40x simdjson).** This is the copied design's stage 2:
  per token, the checked read of the token start (`byteAt`), the tape room test, and the
  stack count update. cleverlang's bench/json README measured the same code shape at 1.4x
  simdjson's micro-ops before any of this. Making the code total added about 2%.
- **canada parse (1.38x simdjson, 1.58x yyjson) and roundtrip (2.0x yyjson).** These are
  number paths. Parse uses Eisel-Lemire with checked bounds. The writer uses Schubfach's
  three 128-bit products and five trailing-zero divisions per double, where yyjson uses one
  product.
- **Validate on canada** went from 0.76 (the copied code) to 0.84 of simdjson's time. The
  bisection is in docs/DESIGN.md.

## Before this repository

The copied code, measured here first (`bench/results/2026-11-23-baseline-copy.txt`), had
403 trap sites and the same parse ratios within 3%. Its numbers beyond 19 digits were left
as text and its lone surrogates were accepted; both are fixed here.
