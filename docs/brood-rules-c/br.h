/* "Brood rules" in C: 24-byte tagged values, every read tag- and bounds-checked, checked
   integer arithmetic, immutable vectors (an update allocates), a reduction counter polled on
   every loop back-edge. What is NOT kept: how today's tier-1 lays this out in machine code. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef struct { uint64_t tag; union { int64_t i; double f; void *p; }; uint64_t aux; } V;
_Static_assert(sizeof(V) == 24, "24-byte value");
enum { T_INT = 2, T_FLOAT = 3, T_VEC = 10 };
typedef struct { uint64_t len; V e[]; } Vec;
static Vec **slab; static uint64_t slab_n, slab_cap;
static inline uint64_t handle(Vec *v) { if (slab_n == slab_cap) { slab_cap = slab_cap ? slab_cap * 2 : 1024; slab = realloc(slab, slab_cap * sizeof *slab); } slab[slab_n] = v; return slab_n++; }
__attribute__((noinline, cold, noreturn)) static void deopt(int why) { fprintf(stderr, "deopt %d\n", why); exit(3); }
static volatile long preempts;
__attribute__((noinline, cold)) static void poll_slow(void) { preempts++; }
#define POLL() do { if (__builtin_expect(--fuel == 0, 0)) { fuel = 128; poll_slow(); } } while (0)
static inline V mk_int(int64_t x) { V v; v.tag = T_INT; v.i = x; v.aux = 0; return v; }
static inline V mk_f(double x) { V v; v.tag = T_FLOAT; v.f = x; v.aux = 0; return v; }
static inline int64_t as_int(V v) { if (__builtin_expect(v.tag != T_INT, 0)) deopt(1); return v.i; }
static inline double as_f(V v) { if (__builtin_expect(v.tag != T_FLOAT, 0)) deopt(2); return v.f; }
static inline V nth(V c, int64_t k) {
  if (__builtin_expect(c.tag != T_VEC, 0)) deopt(3);
  Vec *v = slab[c.aux];
  if (__builtin_expect((uint64_t)k >= v->len, 0)) deopt(4);
  return v->e[k];
}
static inline int64_t add(int64_t a, int64_t b) { int64_t r; if (__builtin_add_overflow(a, b, &r)) deopt(5); return r; }
static inline int64_t mul(int64_t a, int64_t b) { int64_t r; if (__builtin_mul_overflow(a, b, &r)) deopt(6); return r; }
/* a copying nursery: bump allocation, and at a collection the roots are copied out */
#define NURSERY (1 << 20)
static char *nur, *nur_top, *nur_end, *other;
static void nursery_init(void) { nur = malloc(NURSERY); other = malloc(NURSERY); nur_top = nur; nur_end = nur + NURSERY; }
static inline Vec *vp(V c) { return slab[c.aux]; }
static inline int nursery_full(size_t need) { return nur_top + need > nur_end; }
static inline V mk_vec(uint64_t n) {
  Vec *v = (Vec *)nur_top; nur_top += sizeof(Vec) + n * sizeof(V); v->len = n;
  V r; r.tag = T_VEC; r.p = v; r.aux = handle(v); return r;
}
static long bench_n(long d) { const char *e = getenv("BENCH_N"); return e ? atol(e) : d; }
