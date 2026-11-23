# clever-json: design

A JSON (RFC 8259) validator, minifier, parser, query engine, string unescaper, number
parser and serializer, written in Clever after simdjson's two-stage design. Every export is
`@noabort(strict)`: no trap site after optimization, no allocation, no stack check, no host
call. The caller provides every buffer. This file covers the modules, the buffers, what
the parser accepts, how the code stays total, and what is proven versus tested.

## Provenance

The parser started as `bench/json/json.clv` of the cleverlang repository (commit 1e23a4d5),
the same author's simdjson-design benchmark. That code was correct against an independent
model, but it was not `@noabort`: 403 trap sites were left after optimization. Measured
here before any change (bench/results/2026-11-23-baseline-copy.txt), against simdjson
5.2.0's DOM parse, Clever time / simdjson time:

| file | validate | minify | parse |
|---|---|---|---|
| twitter | 1.025 | 1.033 | 1.334 |
| canada | 0.760 | 0.650 | 1.345 |
| citm_catalog | 0.971 | 1.047 | 1.263 |
| gsoc-2018 | 0.810 | 0.799 | 1.181 |

This repository makes that code total, adds the missing pieces, and measures it against
four libraries: simdjson, yyjson, serde_json and sonic-rs. The missing pieces are exact
doubles for long numbers, rejection of lone surrogates and out-of-range numbers, a query
engine, a standalone unescaper and number parser, and a serializer. NOTICE gives the
attributions (simdutf's UTF-8 tables, simdjson's stage 1 formulas).

## Modules (package `json`)

| file | what |
|---|---|
| `chars.clv` | constants, character tables (`TERM`, `HEX`), error codes |
| `utf8.clv` | UTF-8 validation of 64-byte blocks (the simdutf lookup algorithm) |
| `stage1.clv` | the block masks (structural, whitespace, quotes, escapes, inside of strings) and the index of token starts |
| `grammar.clv` | literals and the number grammar, for the validator |
| `validate.clv` | stage 2 without a tape |
| `minify.clv` | stage 1's masks only: whitespace outside strings dropped, 8 bytes per table lookup |
| `strings.clv` | string copy with unescaping, `\u` escapes, surrogate pairs |
| `number.clv` | numbers: integers, Eisel-Lemire, the exact path past 19 digits |
| `tape.clv` | stage 2 with a tape |
| `query.clv` | navigation over the tape: object member by key, array element by index, JSON Pointer (RFC 6901) |
| `write.clv` | the serializer: a tape back to minified JSON |
| `json.clv` | the C ABI exports |

## Buffers instead of allocation

Every export takes its buffers from the caller and checks their sizes. A buffer that is too
small is an error result, never a trap. The sizes are functions of the input length, and
each has an export, so the C caller and the wasm caller never compute them by hand.

| buffer | type | size | used by |
|---|---|---|---|
| `idx` | `U32` | len + 320 | validate, parse |
| `stack` | `U64` | 2048 | validate, parse |
| `tape` | `U64` | 2 len + 4 | parse |
| `strs` | `U8` | 2 len + 64 | parse |
| padding after the input | `U8` | 64 | parse (`buf.len >= len + 64`, like simdjson's `padded_string`) |
| `out` | `U8` | len + 320 | minify |

Inputs are shorter than 2 GiB - 64 bytes, so token offsets fit a `U32`. The slack (320
entries, 64 bytes) lets fixed-size views take one check per block in place of one per store.

## What is accepted

RFC 8259 §2 to §8 exactly, with these choices where the RFC leaves room. Each choice was
made from a table of JSONTestSuite's `i_` cases and extra edge cases run through all four
libraries (tests/policy.md has it):

| input | clever-json | simdjson | yyjson | serde_json | sonic-rs |
|---|---|---|---|---|---|
| a number whose double overflows (`1e400`) | reject | reject | reject | reject | reject |
| an integer beyond 64 bits | the nearest double | reject | double | double | double |
| underflow (`1e-400`) | 0 or the subnormal | same | same | same | same |
| a lone surrogate escape (`"\ud800"`) | reject | reject | reject | reject | reject |
| a UTF-8 BOM | reject (§8.1) | accept | reject | reject | reject |
| nesting deeper than 1024 | reject | reject | accept | reject past 128 | reject past its own limit |
| invalid UTF-8 anywhere | reject | reject | reject | reject | reject |

Numbers: an integer token that fits I64, or U64 for one above I64's range, is kept exactly.
Any other number becomes the nearest double, rounded to nearest with ties to even. A
significand of at most 19 digits goes through Eisel-Lemire, which is exact for those
(Mushtak and Lemire 2023). A longer one goes through the exact path: its first 19 digits
are truncated, then Eisel-Lemire runs on the truncation and on the truncation plus one. If
both give the same double, that double is the answer. Otherwise a big-decimal comparison
against the halfway point decides, as simdjson and fast_float do.

## Total on untrusted input

`@noabort(strict)` is checked by `clever prove` and by `clever c --require-noabort` on every
build. `tools/sites.py` must find no trap site, and `tests/noabort.expect` pins the
obligation lines. The patterns used, each one a clean error return or a check that clang
folds or hoists, are listed below as the slices land.

## What is proven, what is tested

Filled in per law as the slices land; `tests/tested_laws.txt` lists the laws that are
tested and not proven.

## Wasm

Both routes: `clever wasm` (LLVM, SIMD128) and `clever wasm --direct` (Clever's own emitter,
scalar). The gate runs both under `node --no-maglev` on the corpus. In the first
measurement on the copied code, validate ran at 0.13 to 0.17 GB/s by the LLVM route and 0.25
to 0.33 GB/s by `--direct` (native: 2.5 to 8 GB/s). Fixing that is its own slice.
