#include "br.h"
static V n_;
__attribute__((noinline)) static V loop_acc(V i, V acc) {
  long fuel = 128;
  for (;;) {
    int64_t ii = as_int(i);
    if (ii >= as_int(n_)) return acc;
    acc = mk_int(add(as_int(acc), ii)); i = mk_int(add(ii, 1));
    POLL();
  }
}
int main(void) { n_ = mk_int(bench_n(30000000)); printf("%ld\n", as_int(loop_acc(mk_int(0), mk_int(0)))); }
