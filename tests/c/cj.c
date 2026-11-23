// clever-json from C: the gate's driver.
//
//   cj validate BATCH    per document: `OK` or `ERR <code>` (clever_json_validate)
//   cj canon BATCH       per document: the parse in tests/ref/refs.cpp's canonical form
//   cj minify BATCH      per document: `OK <hex of the output>` or `ERR <code>`
//   cj -f MODE FILE...   the same, one document per file, the line prefixed "FILE "
//
// BATCH: documents, each a u32 LE length then the bytes. Every document is copied so that
// it ends where an inaccessible page starts (for the parse, its 64 bytes of padding end
// there, filled with junk), so a read past what a call was given faults, sanitizer or not.
// Every buffer is exactly the size the *_size exports give.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "clever_json.h"

typedef struct { uint8_t *base, *data; size_t total; } guarded;

// n bytes that end where an inaccessible page starts
static guarded guard(size_t n) {
  size_t page = (size_t)sysconf(_SC_PAGESIZE);
  size_t pages = (n + page - 1) / page + 1;
  guarded g;
  g.total = (pages + 1) * page;
  g.base = mmap(NULL, g.total, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
  if (g.base == MAP_FAILED || mprotect(g.base + pages * page, page, PROT_NONE)) exit(2);
  g.data = g.base + pages * page - n;
  return g;
}
static void unguard(guarded g) { munmap(g.base, g.total); }

typedef struct { char *p; size_t n, cap; } sbuf;
static void put(sbuf *s, const char *t, size_t n) {
  if (s->n + n + 1 > s->cap) {
    s->cap = (s->n + n + 1) * 2;
    s->p = realloc(s->p, s->cap);
    if (!s->p) exit(2);
  }
  memcpy(s->p + s->n, t, n);
  s->n += n;
  s->p[s->n] = 0;
}
static void puts_(sbuf *s, const char *t) { put(s, t, strlen(t)); }
static void hex(sbuf *s, const uint8_t *p, size_t n) {
  static const char *H = "0123456789abcdef";
  for (size_t i = 0; i < n; i++) { char t[2] = {H[p[i] >> 4], H[p[i] & 15]}; put(s, t, 2); }
}

static void do_validate(sbuf *o, const uint8_t *doc, size_t n) {
  guarded g = guard(n);
  memcpy(g.data, doc, n);
  size_t in = clever_json_idx_size(n), sn = clever_json_stack_size();
  uint32_t *idx = malloc(in * 4);
  uint64_t *stack = malloc(sn * 8);
  uint64_t r = clever_json_validate(g.data, n, idx, in, stack, sn);
  char t[32];
  if (r == 0) puts_(o, "OK"); else { snprintf(t, sizeof t, "ERR %" PRIu64, r); puts_(o, t); }
  free(idx); free(stack); unguard(g);
}

static void do_minify(sbuf *o, const uint8_t *doc, size_t n) {
  guarded g = guard(n);
  memcpy(g.data, doc, n);
  size_t mn = clever_json_minify_size(n);
  uint8_t *out = malloc(mn);
  uint64_t r = clever_json_minify(g.data, n, out, mn);
  char t[32];
  if (clever_json_is_error(r)) { snprintf(t, sizeof t, "ERR %" PRIu64, clever_json_error_code(r)); puts_(o, t); }
  else { puts_(o, "OK "); hex(o, out, r); }
  free(out); unguard(g);
}

// ---- the tape in canonical form ----
#define KIND(w) ((uint8_t)((w) >> 56))
#define PAY(w) ((w) & 0x00FFFFFFFFFFFFFFull)

static int canon_value(sbuf *o, const uint64_t *tape, uint64_t words, uint64_t *t,
                       const uint8_t *strs, uint64_t strs_len, int key);

static int canon_str(sbuf *o, uint64_t w, const uint8_t *strs, uint64_t strs_len, char tag) {
  uint64_t at = PAY(w);
  if (at + 4 > strs_len) return 0;
  uint32_t len; memcpy(&len, strs + at, 4);
  if (at + 4 + len + 1 > strs_len || strs[at + 4 + len] != 0) return 0;
  char t[3] = {' ', tag, 0}; puts_(o, t);
  hex(o, strs + at + 4, len);
  return 1;
}

static int canon_value(sbuf *o, const uint64_t *tape, uint64_t words, uint64_t *t,
                       const uint8_t *strs, uint64_t strs_len, int key) {
  if (*t >= words) return 0;
  uint64_t w = tape[*t];
  char tb[64];
  switch (KIND(w)) {
  case 'n': puts_(o, " n"); *t += 1; return 1;
  case 't': puts_(o, " t"); *t += 1; return 1;
  case 'f': puts_(o, " f"); *t += 1; return 1;
  case '"': *t += 1; return canon_str(o, w, strs, strs_len, key ? 'k' : 's');
  case 'l': if (*t + 1 >= words) return 0; snprintf(tb, sizeof tb, " i%" PRId64, (int64_t)tape[*t + 1]); puts_(o, tb); *t += 2; return 1;
  case 'u': if (*t + 1 >= words) return 0; snprintf(tb, sizeof tb, " i%" PRIu64, tape[*t + 1]); puts_(o, tb); *t += 2; return 1;
  case 'd': if (*t + 1 >= words) return 0; snprintf(tb, sizeof tb, " d%016" PRIx64, tape[*t + 1]); puts_(o, tb); *t += 2; return 1;
  case '[': case '{': {
    int obj = KIND(w) == '{';
    uint64_t end = w & 0xFFFFFFFFull, count = (w >> 32) & 0xFFFFFF;
    if (end < *t + 2 || end > words) return 0;
    uint64_t close = tape[end - 1];
    if (KIND(close) != (obj ? '}' : ']') || PAY(close) != *t) return 0;
    snprintf(tb, sizeof tb, " %c%" PRIu64, obj ? '{' : '[', count);
    puts_(o, tb);
    uint64_t open = *t, seen = 0;
    *t += 1;
    while (*t < end - 1) {
      if (obj && !canon_value(o, tape, words, t, strs, strs_len, 1)) return 0;
      if (!canon_value(o, tape, words, t, strs, strs_len, 0)) return 0;
      seen++;
    }
    (void)open;
    if (*t != end - 1 || (count != 0xFFFFFF && seen != count)) return 0;
    *t = end;
    puts_(o, obj ? " }" : " ]");
    return 1;
  }
  default: return 0;
  }
}

static void do_canon(sbuf *o, const uint8_t *doc, size_t n) {
  size_t pad = clever_json_padding();
  guarded g = guard(n + pad);
  memcpy(g.data, doc, n);
  for (size_t k = 0; k < pad; k++) g.data[n + k] = (uint8_t)(0xA5 ^ (k * 37));
  size_t in = clever_json_idx_size(n), tn = clever_json_tape_size(n), sn = clever_json_strs_size(n),
         kn = clever_json_stack_size();
  uint32_t *idx = malloc(in * 4);
  uint64_t *tape = malloc(tn * 8), *stack = malloc(kn * 8);
  uint8_t *strs = malloc(sn);
  uint64_t r = clever_json_parse(g.data, n + pad, n, idx, in, tape, tn, strs, sn, stack, kn);
  char t[32];
  if (clever_json_is_error(r)) {
    snprintf(t, sizeof t, "ERR %" PRIu64, clever_json_error_code(r));
    puts_(o, t);
  } else {
    sbuf v = {0};
    puts_(&v, "OK");
    uint64_t at = 1;
    // the root: tape[0] = 'r' | index of the last word, tape[last] = 'r' | 0
    int ok = r >= 3 && KIND(tape[0]) == 'r' && PAY(tape[0]) == r - 1 && KIND(tape[r - 1]) == 'r' &&
             canon_value(&v, tape, r - 1, &at, strs, sn, 0) && at == r - 1;
    if (ok) put(o, v.p, v.n); else puts_(o, "BADTAPE");
    free(v.p);
  }
  free(idx); free(tape); free(stack); free(strs); unguard(g);
}

static uint8_t *slurp(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb");
  if (!f) { perror(path); exit(2); }
  fseek(f, 0, SEEK_END);
  long m = ftell(f);
  fseek(f, 0, SEEK_SET);
  uint8_t *b = malloc(m ? (size_t)m : 1);
  if (m && fread(b, 1, (size_t)m, f) != (size_t)m) exit(2);
  fclose(f);
  *n = (size_t)m;
  return b;
}

int main(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "usage: cj validate|canon|minify BATCH | cj -f MODE FILE...\n"); return 2; }
  int files = strcmp(argv[1], "-f") == 0;
  const char *mode = files ? argv[2] : argv[1];
  void (*fn)(sbuf *, const uint8_t *, size_t) =
      strcmp(mode, "validate") == 0 ? do_validate : strcmp(mode, "canon") == 0 ? do_canon
      : strcmp(mode, "minify") == 0 ? do_minify : NULL;
  if (!fn) { fprintf(stderr, "cj: unknown mode %s\n", mode); return 2; }
  sbuf o = {0};
  if (files) {
    for (int i = 3; i < argc; i++) {
      size_t n; uint8_t *b = slurp(argv[i], &n);
      o.n = 0; puts_(&o, argv[i]); puts_(&o, " ");
      fn(&o, b, n);
      fwrite(o.p, 1, o.n, stdout); fputc('\n', stdout);
      free(b);
    }
    return 0;
  }
  size_t n; uint8_t *b = slurp(argv[2], &n);
  size_t at = 0;
  while (at + 4 <= n) {
    uint32_t len; memcpy(&len, b + at, 4); at += 4;
    if (at + len > n) { fprintf(stderr, "truncated batch\n"); return 2; }
    o.n = 0;
    fn(&o, b + at, len);
    fwrite(o.p, 1, o.n, stdout); fputc('\n', stdout);
    at += len;
  }
  return 0;
}
