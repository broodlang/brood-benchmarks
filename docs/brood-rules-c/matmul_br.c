#include "br.h"
static V n_, b_, a_;
__attribute__((noinline)) static V dot(V rowa, V j, V k, V acc) {
  long fuel = 128;
  for (;;) {
    int64_t kk = as_int(k), nn = as_int(n_);
    if (kk >= nn) return acc;
    int64_t x = as_int(nth(rowa, kk));
    int64_t y = as_int(nth(nth(b_, kk), as_int(j)));
    acc = mk_int(add(as_int(acc), mul(x, y)));
    k = mk_int(add(kk, 1));
    POLL();
  }
}
__attribute__((noinline)) static V jloop(V rowa, V j, V acc) {
  long fuel = 128;
  for (;;) {
    if (as_int(j) >= as_int(n_)) return acc;
    acc = mk_int(add(as_int(acc), as_int(dot(rowa, j, mk_int(0), mk_int(0)))));
    j = mk_int(add(as_int(j), 1));
    POLL();
  }
}
static V build(long n, int which) {
  V o; o.tag = T_VEC; Vec *ov = malloc(sizeof(Vec) + n * sizeof(V)); ov->len = n; o.p = ov; o.aux = handle(ov);
  for (long i = 0; i < n; i++) {
    Vec *r = malloc(sizeof(Vec) + n * sizeof(V)); r->len = n;
    for (long j = 0; j < n; j++) r->e[j] = mk_int(which ? (i * j) % 100 : (i + j) % 100);
    ov->e[i].tag = T_VEC; ov->e[i].p = r; ov->e[i].aux = handle(r);
  }
  return o;
}
int main(void) {
  long n = bench_n(175); n_ = mk_int(n); a_ = build(n, 0); b_ = build(n, 1);
  V acc = mk_int(0);
  for (int64_t i = 0; i < n; i++) acc = mk_int(add(as_int(acc), as_int(jloop(nth(a_, i), mk_int(0), mk_int(0)))));
  printf("%ld\n", as_int(acc) % 1000000007);
}
