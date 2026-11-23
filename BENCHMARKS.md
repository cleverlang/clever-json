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

This is Round 2 (the code of the commit that adds these numbers). The counts are from the
table at the end of "Native results". The validate rows against simdjson and yyjson compare
Clever's validator with their full DOM parses, so they flatter Clever. Against serde_json
and sonic-rs (`IgnoredAny`) they are like for like. The host was not idle: the load average
was 4 to 5 during the run, from other work outside the host lock (below).

- **Against serde_json:** faster on all 18 rows. Parse is 2.3 to 6.3 times faster.
- **Against sonic-rs:** faster on 13, a tie on 1, slower on 4. The four are canada parse
  (1.34) and roundtrip (1.22), and gsoc-2018 parse (1.25) and roundtrip (1.23).
  twitterescaped parse is the tie (1.01).
- **Against simdjson:** faster on 8, a tie on 8, slower on 8.
  - Minify is faster on canada, gsoc-2018 and twitterescaped (0.66 to 0.79), a tie on
    twitter and github_events, and slower on citm_catalog (1.06).
  - Validate is faster on canada and gsoc-2018 (0.82, 0.76), a tie on the other four.
  - Roundtrip is faster on twitter, citm_catalog and github_events (0.87 to 0.94), a tie
    on canada (1.03, from 1.50 in Round 1) and twitterescaped, and slower on gsoc-2018
    (1.06).
  - **Parse is slower on every file, 1.15x to 1.37x.**
- **Against yyjson:** faster on 7, slower on 11.
  - Validate is faster on five files.
  - **Parse is slower on five of six (1.06x to 1.49x), and roundtrip on five (1.19x to
    1.43x).** gsoc-2018 is the exception, faster on both (0.95, 0.89).
- **WebAssembly:** a loss, 6 to 12 times slower than yyjson's emscripten build (below).

## Native results

Run of 2026-11-23 21:55:29, load average 5.0 at the start and 4.0 at the end, simdjson's `arm64` kernel, 11 rounds per row, compiler 1e23a4d5 0fac8f23a1bfae03.

### parse

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 3.82 | 5.02 | 4.66 | 0.61 | 2.90 | 1.31 | 1.22 | **0.16** | **0.76** |
| `citm_catalog` | 1,727,204 | 4.61 | 5.62 | 4.88 | 0.96 | 3.48 | 1.22 | 1.06 | **0.21** | **0.75** |
| `canada` | 2,251,051 | 1.41 | 1.84 | 2.10 | 0.62 | 1.89 | 1.31 | 1.49 | **0.44** | 1.34 |
| `gsoc-2018` | 3,327,831 | 5.27 | 6.04 | 4.99 | 1.75 | 6.56 | 1.15 | **0.95** | **0.33** | 1.25 |
| `github_events` | 65,132 | 4.54 | 5.96 | 4.98 | 0.88 | 3.71 | 1.31 | 1.10 | **0.19** | **0.82** |
| `twitterescaped` | 562,408 | 2.68 | 3.67 | 3.90 | 0.55 | 2.70 | 1.37 | 1.46 | **0.21** | 1.01 |

### validate

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 5.16 | 5.17 | 4.70 | 2.37 | 2.12 | 1.00 | **0.91** | **0.46** | **0.41** |
| `citm_catalog` | 1,727,204 | 5.69 | 5.70 | 4.89 | 2.35 | 2.66 | 1.00 | **0.86** | **0.41** | **0.47** |
| `canada` | 2,251,051 | 2.22 | 1.83 | 2.09 | 2.09 | 1.93 | **0.82** | **0.94** | **0.94** | **0.87** |
| `gsoc-2018` | 3,327,831 | 7.91 | 5.99 | 4.91 | 4.73 | 4.55 | **0.76** | **0.62** | **0.60** | **0.57** |
| `github_events` | 65,132 | 5.86 | 5.96 | 4.98 | 2.65 | 2.30 | 1.02 | **0.85** | **0.45** | **0.39** |
| `twitterescaped` | 562,408 | 3.56 | 3.67 | 3.90 | 1.96 | 1.12 | 1.03 | 1.10 | **0.55** | **0.31** |

### minify

| file | bytes | Clever GB/s | simdjson GB/s | vs simdjson |
|---|---|---|---|---|
| `twitter` | 631,515 | 14.02 | 14.58 | 1.04 |
| `citm_catalog` | 1,727,204 | 13.95 | 14.74 | 1.06 |
| `canada` | 2,251,051 | 21.05 | 13.87 | **0.66** |
| `gsoc-2018` | 3,327,831 | 18.60 | 14.65 | **0.79** |
| `github_events` | 65,132 | 15.52 | 15.32 | 0.99 |
| `twitterescaped` | 562,408 | 21.05 | 14.22 | **0.68** |

### roundtrip

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 2.42 | 2.11 | 3.06 | 0.49 | 1.81 | **0.87** | 1.26 | **0.20** | **0.75** |
| `citm_catalog` | 1,727,204 | 2.89 | 2.72 | 3.69 | 0.81 | 2.17 | **0.94** | 1.28 | **0.28** | **0.75** |
| `canada` | 2,251,051 | 0.68 | 0.70 | 0.97 | 0.44 | 0.83 | 1.03 | 1.43 | **0.64** | 1.22 |
| `gsoc-2018` | 3,327,831 | 3.18 | 3.37 | 2.82 | 1.07 | 3.92 | 1.06 | **0.89** | **0.34** | 1.23 |
| `github_events` | 65,132 | 2.67 | 2.41 | 3.18 | 0.63 | 2.06 | **0.90** | 1.19 | **0.24** | **0.77** |
| `twitterescaped` | 562,408 | 1.75 | 1.72 | 2.25 | 0.44 | 1.58 | 0.98 | 1.28 | **0.25** | **0.90** |

Clever's time over the other library's; **bold**: Clever faster by more than 5%; within 5%: a tie.

| against | Clever faster | tie | Clever slower |
|---|---|---|---|
| simdjson | 8 | 8 | 8 |
| yyjson | 7 | 0 | 11 |
| serde_json | 18 | 0 | 0 |
| sonic-rs | 13 | 1 | 4 |

The raw samples are in `bench/results/2026-11-23-round2.json`. Round 1's own run is in
`bench/results/2026-11-23-final.json` (and `2026-11-23-run1.json`).

## Round 1 to Round 2

Round 1 is commit 78e2ebe. Its package was built by the same compiler into the same bench
(`PKG=out/r1/json OUT=out/bench-r1 tools/build_bench.sh`) and re-timed by
`bench/run.py --cbench out/bench-r1/bench` just before Round 2's run, in the same session.
The raw samples are in `bench/results/2026-11-23-round1-retimed.json`.
`bench/compare.py` makes the table. The ratios to simdjson and yyjson are each run's own;
the reference libraries' timings drifted by up to 7% between the two runs, and by up to 9%
between these and Round 1's published run (taken at a load average of 2.8, against 3 to
5 here).

Round 1 (`78e2ebe (Round 1)`) and Round 2 (`Round 2`), timed one after the other: load average 3.2 to 5.0 and 5.0 to 4.0.

| file | op | Round 1 GB/s | Round 2 GB/s | R2 / R1 time | vs simdjson R1 | vs simdjson R2 | vs yyjson R1 | vs yyjson R2 |
|---|---|---|---|---|---|---|---|---|
| `twitter` | parse | 3.84 | 3.82 | 1.00 | 1.33 | 1.31 | 1.25 | 1.22 |
| `citm_catalog` | parse | 4.36 | 4.61 | **0.95** | 1.30 | 1.22 | 1.13 | 1.06 |
| `canada` | parse | 1.33 | 1.41 | **0.95** | 1.34 | 1.31 | 1.57 | 1.49 |
| `gsoc-2018` | parse | 5.12 | 5.27 | 0.97 | 1.17 | 1.15 | 0.94 | 0.95 |
| `github_events` | parse | 4.16 | 4.54 | **0.92** | 1.35 | 1.31 | 1.13 | 1.10 |
| `twitterescaped` | parse | 2.50 | 2.68 | **0.93** | 1.42 | 1.37 | 1.45 | 1.46 |
| `twitter` | validate | 4.94 | 5.16 | 0.96 | 1.03 | 1.00 | 0.95 | 0.91 |
| `citm_catalog` | validate | 5.63 | 5.69 | 0.99 | 1.00 | 1.00 | 0.87 | 0.86 |
| `canada` | validate | 2.19 | 2.22 | 0.99 | 0.83 | 0.82 | 0.96 | 0.94 |
| `gsoc-2018` | validate | 7.71 | 7.91 | 0.97 | 0.78 | 0.76 | 0.64 | 0.62 |
| `github_events` | validate | 5.49 | 5.86 | **0.94** | 1.02 | 1.02 | 0.88 | 0.85 |
| `twitterescaped` | validate | 3.31 | 3.56 | **0.93** | 1.06 | 1.03 | 1.13 | 1.10 |
| `twitter` | minify | 14.22 | 14.02 | 1.01 | 1.03 | 1.04 |  |  |
| `citm_catalog` | minify | 13.86 | 13.95 | 0.99 | 1.06 | 1.06 |  |  |
| `canada` | minify | 20.74 | 21.05 | 0.99 | 0.67 | 0.66 |  |  |
| `gsoc-2018` | minify | 17.93 | 18.60 | 0.96 | 0.82 | 0.79 |  |  |
| `github_events` | minify | 14.90 | 15.52 | 0.96 | 0.99 | 0.99 |  |  |
| `twitterescaped` | minify | 20.78 | 21.05 | 0.99 | 0.67 | 0.68 |  |  |
| `twitter` | roundtrip | 2.31 | 2.42 | 0.95 | 0.91 | 0.87 | 1.31 | 1.26 |
| `citm_catalog` | roundtrip | 2.82 | 2.89 | 0.97 | 0.93 | 0.94 | 1.32 | 1.28 |
| `canada` | roundtrip | 0.46 | 0.68 | **0.68** | 1.50 | 1.03 | 2.10 | 1.43 |
| `gsoc-2018` | roundtrip | 3.03 | 3.18 | 0.95 | 1.07 | 1.06 | 0.90 | 0.89 |
| `github_events` | roundtrip | 2.53 | 2.67 | **0.95** | 0.92 | 0.90 | 1.22 | 1.19 |
| `twitterescaped` | roundtrip | 1.69 | 1.75 | 0.96 | 0.98 | 0.98 | 1.31 | 1.28 |

**Bold** in the R2 / R1 column: Round 2 more than 5% faster. Round 1's counts here come
from its re-timed run. Its published run had 8 / 8 / 8 against simdjson and 6 / 1 / 11
against yyjson, so part of the difference between the columns is drift in the reference
timings.

| against | Round 1 faster / tie / slower | Round 2 faster / tie / slower |
|---|---|---|
| simdjson | 8 / 6 / 10 | 8 / 8 / 8 |
| yyjson | 5 / 2 / 11 | 7 / 0 / 11 |
| serde_json | 17 / 1 / 0 | 18 / 0 / 0 |
| sonic-rs | 13 / 1 / 4 | 13 / 1 / 4 |

What changed:

- **Writer (doubles).** Canada's roundtrip takes 0.68 of Round 1's time: 1.50x simdjson
  became 1.03x, and 2.10x yyjson became 1.43x.
  - Schubfach's final choice among its candidates is made by selects. That branch depends
    on the double and mispredicted.
  - A normal double's 16 or 17 digits are written as text once. The trailing zeros are
    counted on the text by one CLZ.
  - The decimal point is placed by moving the text, with no division and no second digit
    conversion.
  - Subnormals keep the general path, which now strips zeros with Dragonbox's
    multiply-and-rotate test.
- **Stage 2.** The scope being read (kind, tape index, count) is in locals, saved on the
  stack only at an open. The key flag is gone (inside an object every step starts with a
  key). Parse got 0 to 8% faster.
- **Stage 1.** The index writer tests the bits left after each eight instead of comparing
  the popcount, which LLVM had computed twice. Stage 1 alone got up to 5% faster (canada).

Each of these was measured and then reverted. Unless the row says otherwise, by
`tools/ab2.sh` (the median of 7 to 9 alternating runs of two builds), against the build
just before it:

| change | where | effect |
|---|---|---|
| separate quote and backslash masks in the string copy (no load of the found byte) | parse, by `tools/ab.sh` (ratio to simdjson, 5 rounds) | gsoc-2018 +8%, the rest within 3% |
| one 64-lane mask of backslashes and quotes (simdjson's arm64 form) | parse | +1 to +4% |
| stage 1 writes the previous block's indexes after classifying the current one (simdjson's pipelining) | stage 1 alone: canada -14%; parse: twitterescaped +9%, canada +2% | lost under parse |
| bit reversal once per block, then CLZ per index (simdjson's arm64 indexer) | stage 1 | 0 to +8% |
| prefix XOR by six shifts instead of PMULL (on top of the pipelined stage 1) | stage 1 | gsoc-2018 +11%, canada +3%, the others -1.5 to -2% |
| no index write for blocks without a token start | parse | +1 to +7% |
| fraction digits from two 8-byte loads and selects, no branch on their count | parse | canada +7% |
| `while (i < n) decreases (n - i)` instead of the step counter (with a runtime progress test for the proof) | parse | canada +5.5%, others +1 to +2% |
| number fast path forced out of line (an `out/` experiment only) | parse, 5 alternating runs | canada +2%, twitter 0% |
| writer: the open container's state in a local | roundtrip | within 1% |
| writer: string blocks tested by a lane-index compare and an any-lane test | roundtrip | within 2% |

docs/DESIGN.md has what these say about the compiler. Stage 1, stage 2 and the number and
string helpers become one C function, and its register allocation moves by several percent
with every edit.

## WebAssembly

`node --no-maglev` (Node 24.14, V8). Clever's two modules (`dist/`) against yyjson built by
emscripten 7.0 with `-O3 -msimd128` (`bench/wasm/yy.c`), and V8's own `JSON.parse` as a
reference point. `JSON.parse` builds JavaScript objects, so it is not like for like.
Medians of 5 rounds of 10 calls (`bench/wasm/run.sh`); GB/s. The raw output is in
`bench/results/2026-11-23-round2-wasm.txt` (Round 1's in `2026-11-23-wasm.txt`, within
2.5% of it on every Clever row except canada roundtrip, 0.11 to 0.12 and 0.16 to 0.17).

| file | op | Clever LLVM (SIMD128) | Clever `--direct` | yyjson (emscripten) | `JSON.parse` |
|---|---|---|---|---|---|
| twitter | validate | 0.14 | 0.31 | | |
| twitter | parse | 0.14 | 0.25 | 1.86 | 1.15 |
| twitter | roundtrip | 0.14 | 0.21 | 1.34 | |
| canada | validate | 0.15 | 0.26 | | |
| canada | parse | 0.14 | 0.23 | 1.73 | 0.56 |
| canada | roundtrip | 0.12 | 0.17 | 0.70 | |
| citm_catalog | validate | 0.17 | 0.34 | | |
| citm_catalog | parse | 0.17 | 0.30 | 1.63 | 1.40 |
| citm_catalog | roundtrip | 0.16 | 0.26 | 1.63 | |

Stage 1 is almost all of the time (on twitter, 4.5 of 4.6 ms by the LLVM route). It is
written in 64-byte vectors. The LLVM route lowers `laneMask` lane by lane (1,536
`i8x16.extract_lane_u` in the module) and `clmulLo` by its constant-time reference loop.
`--direct` scalarizes every vector. A word-at-a-time stage 1 for wasm would need `@native`,
which cleverlang reserves for its standard library, so both routes run the vector code.

## What still costs speed

- **Parse, every file (1.15x to 1.37x simdjson).** Profiles split twitter's parse about
  evenly between stage 1 and stage 2.
  - Stage 1 alone is 1.04x to 1.43x simdjson's own stage 1 (citm_catalog 1.04, canada
    1.09, gsoc-2018 1.18, twitter 1.22, github_events 1.43; medians of 5, Round 2 code).
    It is timed with the bench's `stage1` op, which calls simdjson's internals and is for
    profiling only. On twitterescaped it is 2.22x, because the standalone stage 1 also
    checks escapes; parse does not.
  - Stage 2's per-token work spills to the stack: about 30 values are live for about 26
    registers once the number and string helpers are inlined.
- **canada parse (1.31x simdjson, 1.49x yyjson).** The number path is about 72% of stage
  2's samples. Its branches predict well, as the branch-free variant above showed. It is
  bound by instruction count, part of it constants rematerialized under register
  pressure.
- **Roundtrip against yyjson (1.19x to 1.43x on five files).** On canada, `writeDouble` is
  still about 70% of the writer's samples (37% of the roundtrip's; Round 2 code). On twitter, string writing and the tape walk cost about
  93 µs, against about 71 µs for yyjson's whole writer.

## Before this repository

The copied code, measured here first (`bench/results/2026-11-23-baseline-copy.txt`), had
403 trap sites and the same parse ratios within 3%. Its numbers beyond 19 digits were left
as text and its lone surrogates were accepted; both are fixed here.
