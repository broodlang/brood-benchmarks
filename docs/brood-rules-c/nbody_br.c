#include "br.h"
static const double dt = 0.01;
#define F(v, k) as_f(nth(v, k))
/* newvel: answers a fresh [vx vy vz], as the Brood source does */
__attribute__((noinline)) static V newvel(V b, int64_t i, V vx, V vy, V vz) {
  long fuel = 128;
  double ax = as_f(vx), ay = as_f(vy), az = as_f(vz);
  for (int64_t j = 0; j < 5; j++) {
    if (j != i) {
      V bi = nth(b, i), bj = nth(b, j);
      double dx = F(bi, 0) - F(bj, 0), dy = F(bi, 1) - F(bj, 1), dz = F(bi, 2) - F(bj, 2);
      double dsq = dx * dx + dy * dy + dz * dz, dist = sqrt(dsq), mag = dt / (dsq * dist), mj = F(bj, 6);
      ax -= dx * mj * mag; ay -= dy * mj * mag; az -= dz * mj * mag;
    }
    POLL();
  }
  V r = mk_vec(3); Vec *rv = vp(r); rv->e[0] = mk_f(ax); rv->e[1] = mk_f(ay); rv->e[2] = mk_f(az); return r;
}
__attribute__((noinline)) static V advance_body(V b, int64_t i) {
  V bi = nth(b, i);
  V nv = newvel(b, i, nth(bi, 3), nth(bi, 4), nth(bi, 5));
  double nvx = F(nv, 0), nvy = F(nv, 1), nvz = F(nv, 2);
  V r = mk_vec(7); Vec *rv = vp(r);
  rv->e[0] = mk_f(F(bi, 0) + dt * nvx); rv->e[1] = mk_f(F(bi, 1) + dt * nvy); rv->e[2] = mk_f(F(bi, 2) + dt * nvz);
  rv->e[3] = mk_f(nvx); rv->e[4] = mk_f(nvy); rv->e[5] = mk_f(nvz); rv->e[6] = nth(bi, 6);
  return r;
}
static V advance(V b) {
  V r = mk_vec(5); Vec *rv = vp(r);
  for (int i = 0; i < 5; i++) rv->e[i] = advance_body(b, i);
  return r;
}
/* a collection: the only root is the bodies vector; copy it and its rows to the other space */
static V collect(V b) {
  slab_n = 0; Vec *old[5]; for (int i = 0; i < 5; i++) old[i] = vp(vp(b)->e[i]);
  char *t = nur; nur = other; other = t; nur_top = nur; nur_end = nur + NURSERY;
  V r = mk_vec(5); Vec *rv = vp(r);
  for (int i = 0; i < 5; i++) { V row = mk_vec(7); memcpy(vp(row)->e, old[i]->e, 7 * sizeof(V)); rv->e[i] = row; }
  return r;
}
int main(void) {
  long n = bench_n(50000); nursery_init();
  const double PI = 3.141592653589793, SM = 4 * PI * PI, DPY = 365.24;
  double init[5][7] = {
    {0, 0, 0, 0, 0, 0, SM},
    {4.84143144246472090e+00, -1.16032004402742839e+00, -1.03622044471123109e-01, 1.66007664274403694e-03 * DPY, 7.69901118419740425e-03 * DPY, -6.90460016972063023e-05 * DPY, 9.54791938424326609e-04 * SM},
    {8.34336671824457987e+00, 4.12479856412430479e+00, -4.03523417114321381e-01, -2.76742510726862411e-03 * DPY, 4.99852801234917238e-03 * DPY, 2.30417297573763929e-05 * DPY, 2.85885980666130812e-04 * SM},
    {1.28943695621391310e+01, -1.51111514016986312e+01, -2.23307578892655734e-01, 2.96460137564761618e-03 * DPY, 2.37847173959480950e-03 * DPY, -2.96589568540237556e-05 * DPY, 4.36624404335156298e-05 * SM},
    {1.53796971148509165e+01, -2.59193146099879641e+01, 1.79258772950371181e-01, 2.68067772490389322e-03 * DPY, 1.62824170038242295e-03 * DPY, -9.51592254519715870e-05 * DPY, 5.15138902046611451e-05 * SM}};
  double px = 0, py = 0, pz = 0;
  for (int i = 0; i < 5; i++) { px += init[i][3] * init[i][6]; py += init[i][4] * init[i][6]; pz += init[i][5] * init[i][6]; }
  init[0][3] = -px / SM; init[0][4] = -py / SM; init[0][5] = -pz / SM;
  V b = mk_vec(5);
  for (int i = 0; i < 5; i++) { V row = mk_vec(7); for (int k = 0; k < 7; k++) vp(row)->e[k] = mk_f(init[i][k]); vp(b)->e[i] = row; }
  long fuel = 128;
  size_t per_step = 6 * sizeof(Vec) + (5 + 5 * 7 + 5 * 3) * sizeof(V);
  for (long s = 0; s < n; s++) { if (nursery_full(per_step)) b = collect(b); b = advance(b); POLL(); }
  double e = 0;
  for (int i = 0; i < 5; i++) { V bi = nth(b, i); double vx = F(bi, 3), vy = F(bi, 4), vz = F(bi, 5); e += 0.5 * F(bi, 6) * (vx * vx + vy * vy + vz * vz); }
  for (int i = 0; i < 5; i++) for (int j = i + 1; j < 5; j++) {
    V bi = nth(b, i), bj = nth(b, j);
    double dx = F(bi, 0) - F(bj, 0), dy = F(bi, 1) - F(bj, 1), dz = F(bi, 2) - F(bj, 2);
    e -= F(bi, 6) * F(bj, 6) / sqrt(dx * dx + dy * dy + dz * dz);
  }
  printf("%lld\n", (long long)floor(e * 1e9 + 0.5));
}
