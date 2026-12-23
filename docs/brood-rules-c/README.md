# Brood's rules, in C

Three rows written in C under the rules a Brood program runs by, to separate what the
representation costs from what the code the JIT emits costs. Written 2026-12-23 for brood's
ADR-1008; `docs/compute-frontier.md` in brood has the reading.

Kept from Brood (`br.h`): a 24-byte tagged value, vectors reached through a slab of handles,
a tag check on every typed read, a bounds check on every element read, checked integer
arithmetic, immutable vectors (`nbody` builds a fresh one per body per step, in a bump
nursery), and a reduction counter polled every 128 passes of a loop.

Not kept: how tier-1 lays any of that out in machine code. gcc does that part, and gcc is a
stronger optimizer than Cranelift, so these are a ceiling for Brood's rules and not a forecast.

```bash
for row in loop matmul nbody; do
  gcc -O2 -march=native -std=gnu11 -Wall -o ${row}_br ${row}_br.c -lm
done
python3 margin.py   # needs perf, an installed brood, and the C and .NET rows built
```

`margin.py` runs each row at two sizes and divides the difference in instructions by the
difference in work, so startup and warm-up cancel. On whklat, 2026-12-23, against brood
0.61.0 (`ad71a398d` as it then was):

| | Brood | these programs | .NET | C |
|---|---|---|---|---|
| `loop`, per pass | 29.2 | 7.1 | 5.0 | 2.0 |
| `matmul`, per inner step | 140.9 | 33.3 | 10.1 | 8.1 |
| `nbody`, per pair interaction | 1265 | 130 | 66 | 36 |

The harness does not run these: they are not a language column.
