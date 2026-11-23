# Benchmarks

clever-json against simdjson 5.2.0, yyjson 0.12.0, serde_json 1.0.150 and sonic-rs 0.5.11,
on an Apple M5 Max (macOS 27.3). Every row is here: wins, ties and losses.

## Method

- **Builds.** Clever's C (`clever c --require-noabort`, the pinned compiler in
  `deps/clever/COMMIT`), simdjson's amalgamation and yyjson are built from source by the
  same clang with `-O3 -mcpu=native` and timed in one process (`bench/c/bench.cpp`).
  simdjson's runtime dispatch picks its `arm64` kernel. serde_json and sonic-rs are built
  with `cargo --release`, fat LTO, one codegen unit and `-C target-cpu=native`, timed in
  `bench/rust`. serde_json uses its default features. Its `float_roundtrip` feature is
  described in its Cargo.toml as "approximately 2x performance cost for parsing floats
  compared to the default best-effort precision". The differential tests use it; the
  timings don't.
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

The counts are from the table at the end of "Native results". The validate rows against
simdjson and yyjson compare Clever's validator with their full DOM parses, so they flatter
Clever; against serde_json and sonic-rs (`IgnoredAny`) they are like for like.

- **Against serde_json:** faster on 17 of 18 rows; the other is a tie. Parse is 2.2 to 6.2
  times faster.
- **Against sonic-rs:** faster on 13, a tie on 1, slower on 4: canada parse (1.41) and
  roundtrip (1.75), gsoc-2018 parse (1.30) and roundtrip (1.24).
- **Against simdjson:** faster on 8, a tie on 8, slower on 8.
  - Minify is faster on canada, gsoc-2018 and twitterescaped (0.65 to 0.80) and a tie on
    the other three.
  - Validate is faster on canada and gsoc-2018 (0.83, 0.79).
  - Roundtrip is 0.90 to 0.97 on four files, and slower on canada (1.48) and gsoc-2018
    (1.06).
  - **Parse is slower on every file, 1.16x to 1.43x.**
- **Against yyjson:** faster on 6, a tie on 1, slower on 11.
  - Validate is faster on four files.
  - **Parse is slower on five of six (1.12x to 1.57x), roundtrip on five (1.23x to 2.04x).**
    gsoc-2018 is the exception, faster on both (0.95, 0.89).
- **WebAssembly:** a loss, 6 to 12 times yyjson's emscripten build (below).

## Native results

### parse

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 3.95 | 5.36 | 4.91 | 0.65 | 3.06 | 1.36 | 1.24 | **0.16** | **0.78** |
| `citm_catalog` | 1,727,204 | 4.62 | 5.91 | 5.18 | 0.99 | 3.73 | 1.28 | 1.12 | **0.21** | **0.81** |
| `canada` | 2,251,051 | 1.41 | 1.92 | 2.20 | 0.65 | 1.98 | 1.37 | 1.57 | **0.46** | 1.41 |
| `gsoc-2018` | 3,327,831 | 5.40 | 6.26 | 5.16 | 1.82 | 7.00 | 1.16 | 0.95 | **0.34** | 1.30 |
| `github_events` | 65,132 | 4.38 | 5.98 | 5.02 | 0.87 | 3.72 | 1.36 | 1.14 | **0.20** | **0.85** |
| `twitterescaped` | 562,408 | 2.60 | 3.71 | 3.87 | 0.55 | 2.72 | 1.43 | 1.49 | **0.21** | 1.05 |

### validate

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 5.18 | 5.34 | 4.90 | 2.44 | 2.17 | 1.03 | **0.94** | **0.47** | **0.42** |
| `citm_catalog` | 1,727,204 | 5.96 | 5.91 | 5.18 | 2.51 | 2.87 | 0.99 | **0.87** | **0.42** | **0.48** |
| `canada` | 2,251,051 | 2.32 | 1.92 | 2.20 | 2.25 | 2.08 | **0.83** | **0.95** | 0.97 | **0.90** |
| `gsoc-2018` | 3,327,831 | 7.93 | 6.25 | 5.17 | 5.09 | 4.85 | **0.79** | **0.65** | **0.64** | **0.61** |
| `github_events` | 65,132 | 5.78 | 5.98 | 5.01 | 2.66 | 2.30 | 1.03 | **0.87** | **0.46** | **0.40** |
| `twitterescaped` | 562,408 | 3.54 | 3.71 | 3.86 | 1.97 | 1.12 | 1.05 | 1.09 | **0.56** | **0.32** |

### minify

| file | bytes | Clever GB/s | simdjson GB/s | vs simdjson |
|---|---|---|---|---|
| `twitter` | 631,515 | 14.97 | 15.46 | 1.03 |
| `citm_catalog` | 1,727,204 | 14.81 | 15.47 | 1.04 |
| `canada` | 2,251,051 | 22.23 | 14.51 | **0.65** |
| `gsoc-2018` | 3,327,831 | 18.95 | 15.19 | **0.80** |
| `github_events` | 65,132 | 15.54 | 15.41 | 0.99 |
| `twitterescaped` | 562,408 | 22.30 | 14.70 | **0.66** |

### roundtrip

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 2.45 | 2.21 | 3.16 | 0.52 | 1.84 | **0.90** | 1.29 | **0.21** | **0.75** |
| `citm_catalog` | 1,727,204 | 2.97 | 2.80 | 3.99 | 0.85 | 2.31 | **0.94** | 1.34 | **0.29** | **0.78** |
| `canada` | 2,251,051 | 0.50 | 0.74 | 1.01 | 0.46 | 0.87 | 1.48 | 2.04 | **0.93** | 1.75 |
| `gsoc-2018` | 3,327,831 | 3.17 | 3.36 | 2.82 | 1.07 | 3.93 | 1.06 | **0.89** | **0.34** | 1.24 |
| `github_events` | 65,132 | 2.60 | 2.44 | 3.20 | 0.62 | 2.05 | **0.94** | 1.23 | **0.24** | **0.79** |
| `twitterescaped` | 562,408 | 1.80 | 1.74 | 2.34 | 0.44 | 1.63 | 0.97 | 1.30 | **0.24** | **0.91** |

Clever's time over the other library's; **bold**: Clever faster by more than 5%; within 5%: a tie.

| against | Clever faster | tie | Clever slower |
|---|---|---|---|
| simdjson | 8 | 8 | 8 |
| yyjson | 6 | 1 | 11 |
| serde_json | 17 | 1 | 0 |
| sonic-rs | 13 | 1 | 4 |


The raw samples are in `bench/results/2026-11-23-final.json`, measured on the code of the
commit that adds this file. An earlier run (`2026-11-23-run1.json`) agrees within 2.5% on
every row except twitterescaped parse and roundtrip, which the escape-run change in between
made 1.7 and 1.5 times faster.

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

- **Parse, every file (1.16x to 1.43x simdjson).** This is the copied design's stage 2:
  per token, the checked read of the token start (`byteAt`), the tape room test, and the
  stack count update. cleverlang's bench/json README measured the same code shape at 1.4x
  simdjson's micro-ops before any of this. Making the code total added about 2%.
- **canada parse (1.37x simdjson, 1.57x yyjson) and roundtrip (2.04x yyjson).** These are
  number paths. Parse uses Eisel-Lemire with checked bounds. The writer spends three
  128-bit products (Schubfach) and up to five trailing-zero divisions per double.
- **Validate on canada** went from 0.76 (the copied code) to 0.83 of simdjson's time. The
  bisection is in docs/DESIGN.md.

## Before this repository

The copied code, measured here first (`bench/results/2026-11-23-baseline-copy.txt`), had
403 trap sites and the same parse ratios within 3%. Its numbers beyond 19 digits were left
as text and its lone surrogates were accepted; both are fixed here.
