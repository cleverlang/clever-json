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

This is Round 3 (the code of the commit that adds these numbers). Round 3 set out to beat
simdjson and yyjson on DOM parse and to close the wasm gap. **It closed most of the wasm
gap and did not beat either library on native parse.**

- **WebAssembly: 3.4 to 15 times faster than Round 2 (9 to 15 on twitter and
  citm_catalog, 3.4 to 7.4 on canada), near yyjson's emscripten build on two of three
  files.** The SIMD128 module parses twitter at 1.61 GB/s against yyjson's
  1.67 (1.04x its time; Round 2: 12.7x) and citm_catalog at 2.00 against 2.38 (1.19x;
  Round 2: 15x). canada stays 2.2x behind (0.69 against 1.54), and roundtrip is 1.05x to
  1.84x behind. The `--direct` module did not change (0.17 to 0.35 GB/s). Section
  "WebAssembly" has the table and the four causes that were fixed.
- **Native parse: still slower than simdjson on every file (1.11x to 1.37x its time), and
  than yyjson on five of six (1.05x to 1.52x; gsoc-2018 is 0.92).** Round 3's native
  changes measured 0.5 to 2.5% faster in alternating A/B runs on five files and 1% slower on
  canada (below). The ratios to simdjson in this table moved by -0.07 to +0.05 from
  Round 2's re-timed run, which is inside this session's noise.
- The host was loaded: the load average was 8.5 to 11.7 during the native runs, from work
  outside the host lock, against 3 to 5 in Round 2. The reference libraries' own timings
  moved by up to 9% between the two runs below, and canada's Round 2 parse row (0.67 GB/s,
  1.41 in Round 2's published run) is an outlier of that load, not a regression of Round 2.
- Counts, Round 3's run: against simdjson 8 faster / 9 tie / 7 slower; against yyjson
  7 / 0 / 11; against serde_json 17 / 1 / 0; against sonic-rs 13 / 1 / 4.

## Native results

Run of 2026-11-24 01:34:23, load average 11.7 at the start and 8.6 at the end, simdjson's `arm64` kernel, 11 rounds per row, compiler 1e23a4d5 0fac8f23a1bfae03.

### parse

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 3.73 | 4.79 | 4.41 | 0.60 | 2.78 | 1.29 | 1.18 | **0.16** | **0.75** |
| `citm_catalog` | 1,727,204 | 4.51 | 5.31 | 4.74 | 0.92 | 3.40 | 1.18 | 1.05 | **0.20** | **0.76** |
| `canada` | 2,251,051 | 1.32 | 1.75 | 2.01 | 0.58 | 1.78 | 1.33 | 1.52 | **0.44** | 1.35 |
| `gsoc-2018` | 3,327,831 | 5.10 | 5.68 | 4.67 | 1.68 | 6.29 | 1.11 | **0.92** | **0.33** | 1.23 |
| `github_events` | 65,132 | 4.35 | 5.55 | 4.74 | 0.84 | 3.51 | 1.28 | 1.09 | **0.19** | **0.81** |
| `twitterescaped` | 562,408 | 2.26 | 3.11 | 3.30 | 0.46 | 2.31 | 1.37 | 1.46 | **0.21** | 1.02 |

### validate

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 4.94 | 4.87 | 4.53 | 2.31 | 2.04 | 0.99 | **0.92** | **0.47** | **0.41** |
| `citm_catalog` | 1,727,204 | 5.45 | 5.39 | 4.68 | 2.25 | 2.67 | 0.99 | **0.86** | **0.41** | **0.49** |
| `canada` | 2,251,051 | 2.13 | 1.77 | 2.00 | 2.11 | 1.95 | **0.83** | **0.94** | 0.99 | **0.92** |
| `gsoc-2018` | 3,327,831 | 7.34 | 5.77 | 4.68 | 4.69 | 4.45 | **0.79** | **0.64** | **0.64** | **0.61** |
| `github_events` | 65,132 | 5.51 | 5.58 | 4.70 | 2.51 | 2.18 | 1.01 | **0.85** | **0.46** | **0.40** |
| `twitterescaped` | 562,408 | 2.96 | 3.10 | 3.29 | 1.77 | 1.03 | 1.05 | 1.11 | **0.60** | **0.35** |

### minify

| file | bytes | Clever GB/s | simdjson GB/s | vs simdjson |
|---|---|---|---|---|
| `twitter` | 631,515 | 13.69 | 14.05 | 1.03 |
| `citm_catalog` | 1,727,204 | 13.37 | 13.91 | 1.04 |
| `canada` | 2,251,051 | 20.72 | 13.44 | **0.65** |
| `gsoc-2018` | 3,327,831 | 16.95 | 13.81 | **0.81** |
| `github_events` | 65,132 | 14.57 | 14.20 | 0.97 |
| `twitterescaped` | 562,408 | 17.21 | 10.87 | **0.63** |

### roundtrip

| file | bytes | Clever GB/s | simdjson GB/s | yyjson GB/s | serde_json GB/s | sonic-rs GB/s | vs simdjson | vs yyjson | vs serde_json | vs sonic-rs |
|---|---|---|---|---|---|---|---|---|---|---|
| `twitter` | 631,515 | 2.32 | 2.07 | 2.90 | 0.49 | 1.71 | **0.89** | 1.25 | **0.21** | **0.74** |
| `citm_catalog` | 1,727,204 | 2.85 | 2.55 | 3.58 | 0.77 | 2.09 | **0.89** | 1.26 | **0.27** | **0.73** |
| `canada` | 2,251,051 | 0.65 | 0.68 | 0.95 | 0.42 | 0.78 | 1.05 | 1.47 | **0.65** | 1.20 |
| `gsoc-2018` | 3,327,831 | 3.06 | 3.15 | 2.67 | 1.01 | 3.71 | 1.03 | **0.87** | **0.33** | 1.21 |
| `github_events` | 65,132 | 2.33 | 2.17 | 2.85 | 0.54 | 1.77 | **0.93** | 1.22 | **0.23** | **0.76** |
| `twitterescaped` | 562,408 | 1.44 | 1.39 | 1.79 | 0.35 | 1.27 | 0.97 | 1.24 | **0.24** | **0.89** |

Clever's time over the other library's; **bold**: Clever faster by more than 5%; within 5%: a tie.

| against | Clever faster | tie | Clever slower |
|---|---|---|---|
| simdjson | 8 | 9 | 7 |
| yyjson | 7 | 0 | 11 |
| serde_json | 17 | 1 | 0 |
| sonic-rs | 13 | 1 | 4 |

The raw samples are in `bench/results/2026-11-24-round3.json`. Round 2's own run is in
`bench/results/2026-11-23-round2.json`, Round 1's in `2026-11-23-final.json`.

## Round 2 to Round 3

Round 2 is commit cd9b856. Its package (`out/r2pkg`, a copy of its json/) was built by the
same compiler into the same bench (`PKG=out/r2pkg OUT=out/bench-r2 tools/build_bench.sh`)
and timed by `bench/run.py --cbench out/bench-r2/bench` just before Round 3's run. The raw
samples are in `bench/results/2026-11-24-round2-retimed.json` and
`bench/results/2026-11-24-round3.json`; `bench/compare.py ... 2 3` makes the table. Under
this load the R3 / R2 column is mostly noise. The per-run ratios to simdjson and yyjson
are the fairer comparison, and the A/B table after it is the measurement of the changes.

Round 2 (`cd9b856 (Round 2)`) and Round 3 (`Round 3`), timed one after the other: load average 8.5 to 11.7 and 11.7 to 8.6.

| file | op | Round 2 GB/s | Round 3 GB/s | R3 / R2 time | vs simdjson R2 | vs simdjson R3 | vs yyjson R2 | vs yyjson R3 |
|---|---|---|---|---|---|---|---|---|
| `twitter` | parse | 3.54 | 3.73 | **0.95** | 1.24 | 1.29 | 1.19 | 1.18 |
| `citm_catalog` | parse | 4.29 | 4.51 | 0.95 | 1.24 | 1.18 | 1.10 | 1.05 |
| `canada` | parse | 0.67 | 1.32 | **0.51** | 1.40 | 1.33 | 1.72 | 1.52 |
| `gsoc-2018` | parse | 4.83 | 5.10 | **0.95** | 1.11 | 1.11 | 0.95 | 0.92 |
| `github_events` | parse | 4.10 | 4.35 | **0.94** | 1.30 | 1.28 | 1.10 | 1.09 |
| `twitterescaped` | parse | 2.39 | 2.26 | 1.06 | 1.37 | 1.37 | 1.46 | 1.46 |
| `twitter` | validate | 4.76 | 4.94 | 0.96 | 0.98 | 0.99 | 0.91 | 0.92 |
| `citm_catalog` | validate | 5.50 | 5.45 | 1.01 | 0.96 | 0.99 | 0.86 | 0.86 |
| `canada` | validate | 1.25 | 2.13 | **0.59** | 0.77 | 0.83 | 1.01 | 0.94 |
| `gsoc-2018` | validate | 7.30 | 7.34 | 0.99 | 0.75 | 0.79 | 0.63 | 0.64 |
| `github_events` | validate | 5.39 | 5.51 | 0.98 | 1.00 | 1.01 | 0.84 | 0.85 |
| `twitterescaped` | validate | 3.19 | 2.96 | 1.08 | 1.01 | 1.05 | 1.08 | 1.11 |
| `twitter` | minify | 13.03 | 13.69 | 0.95 | 1.05 | 1.03 |  |  |
| `citm_catalog` | minify | 13.08 | 13.37 | 0.98 | 1.05 | 1.04 |  |  |
| `canada` | minify | 13.87 | 20.72 | **0.67** | 0.68 | 0.65 |  |  |
| `gsoc-2018` | minify | 16.03 | 16.95 | **0.95** | 0.85 | 0.81 |  |  |
| `github_events` | minify | 13.88 | 14.57 | 0.95 | 1.00 | 0.97 |  |  |
| `twitterescaped` | minify | 19.07 | 17.21 | 1.11 | 0.68 | 0.63 |  |  |
| `twitter` | roundtrip | 2.25 | 2.32 | 0.97 | 0.89 | 0.89 | 1.25 | 1.25 |
| `citm_catalog` | roundtrip | 2.61 | 2.85 | **0.92** | 0.94 | 0.89 | 1.29 | 1.26 |
| `canada` | roundtrip | 0.62 | 0.65 | 0.96 | 0.96 | 1.05 | 1.38 | 1.47 |
| `gsoc-2018` | roundtrip | 2.89 | 3.06 | **0.94** | 1.05 | 1.03 | 0.88 | 0.87 |
| `github_events` | roundtrip | 2.40 | 2.33 | 1.03 | 0.90 | 0.93 | 1.20 | 1.22 |
| `twitterescaped` | roundtrip | 1.63 | 1.44 | 1.14 | 0.94 | 0.97 | 1.28 | 1.24 |

| against | Round 2 faster / tie / slower | Round 3 faster / tie / slower |
|---|---|---|
| simdjson | 9 / 9 / 6 | 8 / 9 / 7 |
| yyjson | 6 / 1 / 11 | 7 / 0 / 11 |
| serde_json | 17 / 0 / 1 | 17 / 1 / 0 |
| sonic-rs | 12 / 1 / 5 | 13 / 1 / 4 |

What changed in the native code, measured by alternating builds of the package (min of 9
rounds per file, each build's time over Round 2's; `abn.sh`-style runs of `bench time
clever parse`, the four builds and simdjson and yyjson in rotation, load average 8 to 15):

| change | twitter | citm | canada | gsoc | github_events | twitterescaped | kept |
|---|---|---|---|---|---|---|---|
| the scope's count and tape index in one word (`scope`: count << 32 \| index), one register fewer in stage 2 | 0.995 | 0.991 | 0.978 | 1.000 | 0.998 | 0.998 | yes |
| and a comma right after a value read before the close loop | 0.980 | 0.984 | 1.012 | 0.997 | 0.985 | 0.993 | yes |
| and the prefix xor by six shifts instead of PMULL (simdjson 5.2's arm64 kernel does this; a second run, its ratio to the row above times that row's) | 0.980 | 0.977 | 1.007 | 0.988 | 0.976 | 0.984 | yes |
| sentinel indexes after the end, so stage 2 drops two `i < n` tests per step | 1.473 | 1.359 | 1.003 | 1.102 | 1.376 | 1.337 | no |

The sentinel change removed work and cost up to 47%; clang reorganized the inlined string
copy around it. It is the same lesson as Round 2's: in one 3,600-line function, the
register allocation decides more than the instruction count.

What was profiled (Instruments, `xctrace`, leaf samples of `bench time clever parse`):

- **twitter:** stage 1 is 45% of the samples. Its hottest instruction (11%) is the store
  of the fourth index pair, which waits on the index writer's eight-step chain of
  `s & (s - 1)`, behind the movemask and PMULL latency of the block. In stage 2 the
  count, the strings offset and the step counter are spilled and reloaded each step, and
  five register copies run at every step's entry.
- **canada:** the number path. The two hottest loads are `POW10[c]` in the digit runs:
  the count of digits comes from a load, a SWAR test and a count, and the multiplier is a
  table load that waits on it; then the `min(c, len - p)` clamp.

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
Medians of 7 rounds of 10 calls (`MODULES=... bench/wasm/run.sh 10 7`); GB/s. Round 2's
SIMD128 module (`git show cd9b856:dist/clever_json.simd.wasm`) ran in the same session. The
raw output is in `bench/results/2026-11-24-round3-wasm.txt`.

| file | op | Clever LLVM (SIMD128), Round 2 | Clever LLVM (SIMD128), Round 3 | Clever `--direct` | yyjson (emscripten) | `JSON.parse` | Round 3 SIMD128 / yyjson time |
|---|---|---|---|---|---|---|---|
| twitter | validate | 0.12 | **1.88** | 0.31 | | | |
| twitter | parse | 0.13 | **1.61** | 0.24 | 1.67 | 1.06 | 1.04 |
| twitter | roundtrip | 0.13 | **1.15** | 0.20 | 1.21 | | 1.05 |
| canada | validate | 0.14 | **1.03** | 0.26 | | | |
| canada | parse | 0.13 | **0.69** | 0.23 | 1.54 | 0.65 | 2.24 |
| canada | roundtrip | 0.11 | **0.38** | 0.17 | 0.64 | | 1.68 |
| citm_catalog | validate | 0.16 | **2.33** | 0.35 | | | |
| citm_catalog | parse | 0.16 | **2.00** | 0.30 | 2.38 | 1.25 | 1.19 |
| citm_catalog | roundtrip | 0.15 | **1.48** | 0.27 | 2.71 | | 1.84 |

The LLVM route now builds from the wasm package (`tools/wasm_pkg.sh`: json/ with wasm/'s
files in place of their namesakes), with `CLEVER_WASM_CFLAGS="-O3 -fno-slp-vectorize
-fno-vectorize"`. Four things made Round 2's module slow, and each was measured on
twitter's parse as it was fixed (one run each, GB/s, on the loaded host): 0.085 at the start
of the session.

1. **Table lookups.** `lookup16` has no SIMD128 branch in the C helper and ran lane by
   lane through memory; `clmulLo` ran its 64-step reference loop. wasm/stage1.clv
   classifies by compares and wasm/utf8.clv validates UTF-8 by compares (the range check
   that came before the lookup algorithm); the prefix xor is six shifts. With item 2:
   0.085 to 1.08.
2. **The bitmasks.** clang's vectorizers merged a block's four 16-lane `i8x16.bitmask`es
   into one 64-lane mask that wasm32 lowers with 64 `extract_lane`s (1,576 of them in
   Round 2's module, 8 now). Turning them off changed little on its own; it was needed for
   the rest to show.
3. **Bitmasks that are rarely needed.** The backslash mask and the control-character
   mask are made only when an any-lane test (`v128.any_true`) finds one in the block. 1.08
   to 1.19.
4. **`ctz` and `clz`.** Clever's wasm legalization expands both into a six-step binary
   search before clang sees the C. The index writer counts trailing zeros 8 to 16 times
   per block. bits.clv's de Bruijn forms (a multiply and a 64-entry table) are cheaper, and
   LLVM recognizes the trailing-zero one and emits `i64.ctz` (401 of them in the module).
   1.19 to 1.54.

The `--direct` module is built from json/ as before: it scalarizes every vector, so the
compares only slowed it (0.21 to 0.16 GB/s on twitter's parse), and a word-at-a-time stage 1
and string copy for it are not written. canada stays slow: its stage 1 alone takes 1.0 ms
of the SIMD128 module's 3.3, against 1.5 ms for yyjson's whole parse, and its number path
runs 2 to 3 times slower than natively (`mulHi` is four 64-bit multiplies on wasm32; `clz`
is the smeared de Bruijn form, which LLVM does not turn back into `i64.clz`).

## What still costs speed

- **Native parse, every file (1.11x to 1.37x simdjson).** About half stage 1, half stage 2
  on twitter (profile above).
  - Stage 1's per-block NEON work is simdjson's (the same five movemasks, table classify,
    and now the same shift prefix xor). The difference is in the index writer (simdjson
    5.2 bit-reverses once per block and writes four indexes first; Clever has no
    bit-reverse primitive, and Round 2's emulation of it lost) and in register pressure
    from stage 2, which clang inlines into the same function.
  - Stage 2 spills its loop state. Removing work from it moved register allocation by
    more than the work removed (the sentinel row above).
- **canada parse (1.33x simdjson, 1.52x yyjson).** The digit runs' dependency chain: load,
  SWAR test, count, a table load of the power of ten, then the multiply.
- **Roundtrip against yyjson (1.22x to 1.47x on five files).** Unchanged from Round 2;
  Round 3 did not touch the writer.
- **WebAssembly.** canada parse (2.2x) and citm_catalog roundtrip (1.8x) against yyjson,
  and the `--direct` module throughout (5 to 8 times slower than the SIMD128 one).

## Before this repository

The copied code, measured here first (`bench/results/2026-11-23-baseline-copy.txt`), had
403 trap sites and the same parse ratios within 3%. Its numbers beyond 19 digits were left
as text and its lone surrogates were accepted; both are fixed here.
