// yyjson for bench/wasm: read (immutable DOM) and write, from a caller buffer.
#include "yyjson.h"
#include <stdlib.h>
static yyjson_doc *last;
unsigned char *yy_alloc(size_t n) { return malloc(n); }
size_t yy_read(const char *p, size_t n) {
  if (last) yyjson_doc_free(last);
  last = yyjson_read(p, n, 0);
  return last ? yyjson_doc_get_read_size(last) : 0;
}
size_t yy_roundtrip(const char *p, size_t n) {
  size_t r = yy_read(p, n), len = 0;
  if (!r) return 0;
  char *o = yyjson_write(last, 0, &len);
  free(o);
  return len;
}
