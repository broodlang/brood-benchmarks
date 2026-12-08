# brood-benchmarks — guidance for Claude

A cross-language micro-benchmark suite: 31 programs across Brood, Clojure, Elixir,
Python, Node, Ruby, .NET and Go, run under one harness. 28 are implemented in every
language. **Go is a full column** (added 2026-09-16): every `all` row plus `spawn-live` and
`latency`, built like C — one static binary per row under `bench/go/build`, `bench/go/README.md`
records the judgement calls (panic/recover for the error rows, `iter.Seq` for `pipeline`).

**C is a partial column and a deliberate one** (added 2026-08-14): 16 of the 31 rows, as a
machine-floor reference so ratios mean "vs roughly what the hardware does" rather than "vs
the fastest managed runtime". A row opts in with the `"all+c"` sentinel rather than `"all"` —
C is *not* in `ALL`, so a missing C port is a loud absence rather than an empty cell. Two
consequences worth knowing before touching it:
- **Adding a partial column narrows the field-wide aggregate for everyone.** Both `bench/chart`
  and `bench/docs`'s `overall-numbers` intersect the rows every column implements, so C landing took
  that set 27 → 15 and moved the reference from .NET to C. Field-wide figures are therefore
  **not comparable across that date**; the per-row tables and `trend.svg` are.
- **Watch for C numbers that are too SLOW.** The first C run lost to Brood on `reduce` and
  `strings` and to Node on `primes`; all three were self-inflicted (`sprintf` format parsing,
  64-bit `idivq` where the field uses 32-bit ints, and a `volatile` pointer defeating the
  inliner). A C row that loses is a bug report about this repo's C, not a finding — see
  `bench/c/README.md`, which also records the elision audit and why there is no asm barrier.

`spawn-live` runs in five, but only **two of those five provide the same
thing** — Brood and Elixir have isolated preemptively-scheduled processes with
copying sends; Node, .NET and Python have coroutines/tasks on a shared heap, and are
included so the `cores`/`CPU·s` columns make that difference legible rather than to
claim a like-for-like comparison. `supervisor` runs only in Brood and Elixir, the two
with a runtime supervisor at all. `latency` runs in five (Ruby and Clojure ports are simply
unwritten) and is the one row reported as **percentiles**, ranked by p99 rather than by wall —
its wall is fixed by the arrival schedule, so wall says nothing about which runtime is better. See [README.md](README.md) for the full methodology.

## Running

```sh
nest run -- smoke                # does every brood row still RUN? (~7 s) — run this first
nest run -- smoke --langs all    # every port + cross-language checksums (~3 min)
nest run -- harness              # full suite → results/results.json + report.md
nest test tests/guard_test.blsp           # regression test for the corruption guard (instant)
nest run -- harness --quick      # smaller sizes, smoke test
nest run -- harness --only fib   # subset (comma-separated)
nest run -- harness --langs brood,node
nest run -- chart                # regenerate results/overview.svg from results.json
```

- **The tooling is Brood** (`src/bench/`, one module per tool, routed by `src/main.blsp`):
  `nest run -- <tool>`. It was Python until 2026-10-19; `python3` is now needed only as the
  Python column's runtime. `bench/rows` holds the benchmark table as data, which both the
  measuring half (`bench/harness`) and the reporting half (`bench/common` and the tools on
  it) read. `bench/json-out` writes the result files in the layout and key order the Python
  wrote, so a rewrite diffs only where a number moved.
- **`nest run` before brood 0.42.1 armed contracts by exporting `BROOD_CONTRACTS=1` to its
  children**, so the harness unsets it (and `RUST_BACKTRACE`) for every program it measures.
  With it inherited, quick `fib` measured 37.4 ms against 27.9 ms, and `nest stdimage` refused
  to build. 0.42.1 arms only its own process, but the harness keeps the unset so an older
  `nest` measures the same thing; any new place that starts a measured child must go through
  the harness's child environment.

- **A Brood-only column refresh MUST be the min over ≥3 interleaved harness
  invocations — one invocation is a coin flip.** This box's `powersave` governor
  parks cores at 800 MHz and boosts to ~4.2 GHz, and a harness invocation lands on
  one of (at least) two turbo plateaus and STAYS there for all of its runs — so
  best-of-N inside one invocation hides nothing, while two invocations minutes apart
  read the same row 17% apart (`regex` 119.5 vs 139.3 ms, same binary, same box,
  2026-08-31). A single-invocation refresh published exactly that coin flip as a
  "regression" and cost a multi-hour forensic chase; the code span measured +0.0%
  under `ab-bench` the whole time. Min-of-3 is the stable measurand (both binaries'
  min-of-3 agreed to 0.2%). When a row still looks moved after min-of-3, verify with
  the SAME treatment on the previous column's commit (rebuild it, PATH-override the
  harness) or brood's `scripts/ab-bench.sh --floor` — never against the published
  number alone, which was itself one sample. Concurrency rows (`NOISY`) drift several
  percent beyond even that.
  - **A PATH-override control is only a control if that binary has its std image.** brood's
    cache keeps the **four newest** `std-image-*.bin` (`stdimage.blsp` `prune`), and every
    `make install`, `make ab`, and nextest setup writes one — so in a session that builds several
    trees, the baseline binary's image is silently evicted and it loads the standard library from
    source: +24–71% on the short rows (2026-09-15, `ring` "confirmed" at +7.8% by exactly this).
    Before reading a control, `BROOD_IMAGE_TRACE=1 <that brood> --check any.blsp` must print
    `[image] install: N sections`, not `nil sections`; if it does not, rebuild the image in that
    worktree (`cargo build -p nest && scripts/build-std-image.sh`) and run the control again.

- **A just-installed binary's RSS is inflated by how its file is cached, not by the runtime**
  (2026-12-07). Straight after `make install`, brood read 55.6 MB at startup; the SAME bytes
  read 47 MB copied elsewhere and 45.5 MB once the installed file's pages were dropped and read
  back. The page cache a write leaves maps into RSS differently from the one readahead fills,
  and it moved every Brood row's memory column by up to ~10 MB — a refresh run minutes after an
  install published a "+7% base RSS" that a bisect then chased through 99 commits to nothing.
  `bench/harness`'s warmup now drops each runtime binary's cached pages first (`dd
  iflag=nocache count=0`), so this is handled; if a memory figure moves without a cause, check
  the binary the same way before bisecting.
- **`wordcount` is bimodal too** (2026-09-02): six invocations of one binary split cleanly
  63.0 / 63.0 / 63.2 against 67.1 / 67.2 / 67.5 — a 7.1% spread with no middle. It read
  +4.7% against the previous column and is not a regression. Same treatment as `regex`
  below: do not conclude a `wordcount` movement from the harness alone.

- **`regex` is the row that will not converge, and it has now cost two sessions.** Its
  documented ~17% cross-invocation swing (119.5 vs 139.3, same binary, 2026-08-31) is *not*
  fixed by min-of-3: on 2026-09-01 six full brood-only invocations of one binary all landed
  137–140 while three of the *previous* binary landed 122.4 / 143.5 / 130.0, which reads as a
  clean +11% regression and is not one. Four independent measurements said otherwise, and
  they are the ones to trust: `ab-bench --floor` −1.8% against a 0.0% floor (build-parity,
  interleaved); a direct unpinned best-of-11 with the new binary *faster* (122.1 vs 126.7);
  an interleaved `--only regex,sieve,ring` pair, new 13.4% faster; and `perf stat`
  **instructions**, 1.7434 G new vs 1.7535 G old — 0.6% *less* work, cycles overlapping.
  **So: never conclude a `regex` movement from the harness alone.** Take instruction counts
  first (nearly noise-free, minutes not tens of minutes); the wall number on this row carries
  almost no signal about the code. The published figure is left as measured rather than
  hand-picked, so expect the next refresh to swing it back.

- **A published column that has stopped describing the runtime hides regressions, and no
  other gate here can see that.** `bench/smoke` proves the rows *run* and that their checksums
  *agree*; both stay green through an arbitrarily large slowdown. On 2026-09-01 the Brood
  column was three releases stale and had a real 4–10% compute regression in it (FRONTIER.md's
  git history has the write-up). `nest run -- staleness --brood <path>` compares the commit the column
  was measured at against the binary under test; the daily workflow runs it with
  `--fail-on-version`, so a release boundary nags and ordinary pushes do not. It measures
  nothing on purpose — a timing gate on a shared CI runner cannot tell a 7% regression from
  a turbo plateau, and a gate that cries wolf gets ignored.

- **Run the cross-language gate ONCE per code change, then iterate Brood-only.** After
  editing benchmark programs, run `nest run -- smoke --langs all` **once** to establish
  that every port still runs and the checksums agree. After that, while iterating, run
  `nest run -- smoke` (Brood only) — the other columns cannot have changed if you have
  not touched them, and each cross-language pass spawns a JVM, a BEAM and a .NET host per
  row, which costs minutes for information you already have. The same holds for the full
  harness: `bench/harness` across all eight languages is a *publishing* step, not an
  iteration step. Use `--langs brood` while working.

- **`nest run -- smoke` is the gate; run it before anything else and after any brood
  upgrade.** The rows in this repo have now died wholesale *three* times from renames
  made in the brood repo — ADR-227's `sqrt` move (KI-42, two rows, three days
  unnoticed), then the v0.9.0/v0.10.0 namespacing waves (KI-44: `getenv`→`os/getenv`,
  `now-ns`→`os/now-ns`, `(table)`→`(table/new)`, `start-supervisor`/`stop-supervisor`→
  `supervisor/start`/`gen/stop`, `http/http-get`→`http/fetch`, and `require` deleted
  outright — **30 of 31 rows dead**). Brood's own migration sweeps cover its `std/`,
  `tests/`, `examples/` and `breakage/`; they cannot see this checkout. Nothing else here
  runs these programs for *correctness*.
  - It checks **two** things, and the second is the one that matters: the process exits 0,
    **and no `unbound symbol` appears in stdout or stderr**. Exit status alone is not
    enough — brood reports an unbound name as a compile-time `warning:` and only *errors*
    when the reference is evaluated, so a rename on a branch a small run never takes exits
    0, prints the right checksum, and is still broken. Verified by sabotage: a
    `(sqrt m)` added to an untaken branch of `fib` exits 0 with the right answer and the
    gate still fails it.
  - With `--langs` naming more than one language it also **compares the rows' printed
    checksums across languages** — the harness's cross-language correctness check without
    the tens of minutes of timing. That is what catches a row that runs but computes the
    wrong thing.
  - Unlike the harness, it never writes `results/` — safe to run any time.
  - `.github/workflows/smoke.yml` runs it on push/PR **and on a daily schedule**. The
    schedule is the point: the breakage always originates in the *other* repo, so a
    push-triggered gate here would not have fired for either incident. The daily job
    builds `broodlang/brood@main` and points the check at it.

- **A corrupt run now fails itself; you do not have to remember anything.** `startup` is
  subtracted from all 27 other rows, so an over-estimate of it corrupts the whole table
  rather than merely blurring it — and at the old best-of-3 default it did (2026-07-28):
  a high Elixir boot sample (197 ms against a true ~182 ms) exceeded its *wall* on six
  short rows, so `compute = max(0, wall − startup)` clamped them to `0.0 ms`, which sorts
  to **1st place** and made Brood's ratios against it nonsense (`bintree` `103×` where it
  is `12×`). Two mechanisms close that off, both in `bench/harness`:
  - `startup` now defaults to **best of `max(runs, 9)`** — it is the one measurement whose
    error propagates everywhere, so it is sampled hardest. `--startup-runs` still overrides.
  - `verify_compute_floor` fails the run (**exit 1**, named cells on stderr, a banner in
    `report.md`) if any cell's wall is at or below that language's own startup. `--quick`
    warns without failing, because its smoke-test sizes clamp by construction.
  Exposure scales with how close a runtime's boot variance is to a row's total work, so
  Elixir (~±6 ms boot, rows of 4–10 ms) is the one that bites; nothing about it is
  Elixir-specific though. `nest test tests/guard_test.blsp` pins all of this — the guard
  cannot be exercised on demand from a real run (whether one clamps is boot-sample luck),
  so it is tested against fabricated timings instead.
- The harness runs `brood` from PATH (`~/.local/bin/brood` on this machine).
  **Rebuild + reinstall it first** when benchmarking a new brood commit, and
  **always install the LEAN build** — from `../brood`:

      make install INSTALL_FEATURES='$(RUN_FEATURES)'

  `make install` alone adds `brood/dev-tools` (the REPL, `nest test`, the observer,
  the MCP server) — developer tooling that is not part of the runtime an app ships.
  The reason to install lean is **build consistency, not a measured startup cost**:
  `RUN_FEATURES` is exactly what **`make ab` measures** (see the `RUN_FEATURES`
  comment in the brood Makefile) and what `nest release` embeds, so installing lean
  puts the published cross-language numbers, the A/B numbers, and what users run on
  one build.

  Measured 2026-07-29 (same commit, best-of-9 after a boot-cache warmup, pinned):
  lean and dev-tools startup are **identical** — 10 ms / 18.8 MB each, binary 38.05
  vs 38.32 MB. The DEV_MODULES are `require`d on demand, not baked into the boot
  image, so dev-tools does *not* inflate the `startup` row or base RSS. Don't claim
  it does; the case for lean is consistency.

  This makes the installed `nest` lean too. **Verified 2026-07-30: `nest test` still runs
  fine on the lean build** — an earlier note here claimed it would not work until you
  reinstalled with the default `make install`, and that is wrong. Reinstall if you find a
  dev-tool that is genuinely absent, not on the strength of this warning.

  (Never `cargo build -p brood` — it doesn't relink the binary; see the brood
  CLAUDE.md.)
- A full run takes tens of minutes and is timing-sensitive: **don't run builds
  or other heavy work concurrently.**
- **Every harness invocation rewrites `results/results.json` + `results/report.md` — including
  `--quick` and `--only`.** So a one-row smoke test clobbers the published numbers; they are
  committed, so `git diff results/` shows it and restoring is easy, but check before you
  commit. (Walked into on 2026-08-05: a `--quick --only fib --langs brood` sanity check
  replaced a full eight-language run's results.) Use `--label X` for a run you want to keep
  separately — `results/{results,report}.<label>.*` is gitignored.
- The harness does one discarded warmup run per language before measuring. Don't
  remove it: wall is a best-of but RSS a worst-of, so without it Brood's
  build-id-keyed boot cache populates during run 1 after every rebuild and that
  cold boot (~28.5 MB vs ~19 MB warm) is published as the base-memory figure.
  `--no-warmup` reproduces the old behaviour; the report header records which.
- The run fails (non-zero) on any cross-language checksum mismatch — that means
  an implementation diverged, not a flaky run.

## Refreshing the Brood column — the runbook for when `smoke`'s staleness step goes red

The daily `smoke` workflow fails its **Staleness** step when the published Brood column was
measured at an older brood *version* than the one CI builds (`staleness --fail-on-version`).
The fix is a Brood-only re-measure, and it runs **only on the test machine, `whklat`** — the
machine every published number comes from. Never on the development desktop (`whkbus`): no
benchmark runs there at all, and a column from another box would not be comparable anyway.

```sh
# 0. Quiet box: no builds, suites or other sessions' work while this runs (tens of minutes).
cd /data/src/broodlang/brood && git pull --ff-only
make install INSTALL_FEATURES='$(RUN_FEATURES)'      # the LEAN build, literally this spelling
brood --version                                       # e.g. "brood 0.52.0 (be4836c)": note it
cd <this repo> && git pull --ff-only
nest run -- staleness --brood "$(command -v brood)" --fail-on-version   # red = stale for THIS binary

# 1. Three SEPARATE brood-only invocations, one after another (never one run with more
#    iterations: each invocation sits on one turbo plateau; see "min over >=3" above).
nest run -- harness --langs brood --label n1
nest run -- harness --langs brood --label n2
nest run -- harness --langs brood --label n3

# 2. Merge their per-row MIN into the published results. The version string must be
#    brood --version's output verbatim ("brood X.Y.Z (sha)"): staleness parses it.
nest run -- merge-brood <sha> "brood X.Y.Z (sha)" n1 n2 n3

# 3. The publish guide below, steps 1-5: chart, docs, docs --check, commit, trend, commit.
#    Commit message shape: "Brood column refresh at <sha> (X.Y.Z), on whklat — min of 3
#    interleaved brood-only invocations", body listing the rows that moved >5%.
# 4. Push; the next smoke run's Staleness step must pass (gh run list -w smoke).
```

A row that moved a lot is reported **as measured, not attributed**: confirm a real movement
with instruction counts or brood's `scripts/ab-bench.sh --floor` before writing it up
(`regex` and `wordcount` above are the usual false alarms).

## After a run — the publish guide

`results/results.json` + `results/report.md` are regenerated by the harness and committed as
the canonical numbers. Then, in this order:

```sh
nest run -- merge-brood <commit> "<version>" n1 n2 n3   # 0. brood-only refresh only
nest run -- chart     # 1. the README's overall-speed chart (results/overview.svg)
nest run -- docs      # 2. every derivable number in BENCHMARKS.md + README.md
nest run -- docs --check   # 3. must exit 0 before you commit
git commit ...             # 4. COMMIT, then:
nest run -- trend     # 5. results/trend.svg — AFTER the commit, see below
```

**`bench/trend` runs AFTER the commit, and that is not a style preference.** It reads
`git show <commit>:results/results.json` over `git log` — committed history only, never
the working tree — so running it in step 1-3 renders a chart that cannot contain the run
you just measured. Commit `results/results.json` first, then regenerate `trend.svg` and
commit that.

Getting this wrong is not loud. A brood-only refresh does not change `_meta.date` (the
other columns really were measured at the field run, and `bench/docs`'s machine line depends
on that), so before 2026-09-11 `bench/trend` keyed its points on a date that thirteen
consecutive publishes shared, silently collapsing twelve refreshes onto one point — and,
since the dedup keeps the newest commit per date, re-plotting each new refresh's numbers
under the old label. It keys on `_meta.brood_refresh` now, which `bench/merge-brood` writes.

**Then write the prose by hand — and only the prose.** `bench/docs` owns the machine/date/commit
line, the **Overall rating** block, the `latency` percentile table, both `spawn-live` tables,
README's standings table and environment sentence, and all six ordered per-row tables
(times, `Brood rank`, `vs best`). Anything inside a `<!-- BEGIN NAME -->` / `<!-- END NAME -->`
pair is generated: edit it and the next run overwrites you.

**A scoreboard row's label is read from the prose**: the nearest `### ` heading, or a line
starting `**Brood against …**`, up to its first ` —` or `.`. Reword those lines and the
scoreboard's labels change with them.

**`FRONTIER.md` is hand-written**, and only needs touching when a gap materially moved or
closed. Same for the analysis paragraphs in `BENCHMARKS.md`/`README.md`.

**When you do cite a number in prose, prefer pointing at a table to restating one.** Every
figure typed into a sentence is a figure that is wrong after the next run. This is not
hypothetical: on 2026-08-05 the hand-publish left **six per-row tables, the run date and the
brood commit** describing the previous run while the prose around them described the new one,
and a hand-converted `1613 MB → 1.61 GB` was wrong in four places because this repo's GB is
binary (`kB/1048576`, which is what the generator does).

**Publish at the harness defaults — `nest run -- harness`, no `--runs` flag.**
That is **best of 3** for the ordinary rows, and the defaults already sample the two
error-prone cases harder on their own: `startup` at best of `max(runs, 9)` (its error
propagates into every other row via `compute = wall − startup`) and `spawn`/`pfib`/`http`
at best of 7. Higher `--runs` costs tens of minutes for movement well inside the field's
±10% run-to-run drift. If you do override it, make `BENCHMARKS.md`'s methodology line say
what you actually ran.

**A movement on `spawn-live` is not a result until a fixed-baseline A/B agrees.** That row has
drifted ~20% between whole harness invocations three times; the rule has since rejected two
apparent swings and confirmed one real one (2026-08-05, −16%). Measure it as **CPU time over a
fixed unit count with the two binaries interleaved** — that gives a <2% spread where wall on a
3.3-core row gives 20%.

**A confirmed regression does not imply a culprit commit exists. Check the shape before
bisecting.** (Learned 2026-08-14 on `primes`, ~+6% across 0.3.9 → 0.3.11, reproducible on demand
against a 1.4% floor.) The A/B gate rejects anything under 5% or twice a row's floor, so a change
worth +2–3% passes as noise on its own evidence — correctly. Several of those sum to a real
regression that **no individual gate ever saw and no bisect can localise**, because no single step
crosses the threshold. `git bisect` must return something, so it returns whichever commit sits on
the far side of your cutoff: on `primes` it named a commit touching one `.blsp` *test file*, which
A/Bs against its parent at nothing.

So before spending ~20 minutes of builds on a bisect, **sample three or four points across the
range and look at the curve**. A step means bisect. A ramp (`primes`: 69 → 68 → 70 → 74 ms) means
there is nothing to find, and the tools that fit are a per-commit sweep recording *absolutes for
trend* rather than pass/fail verdicts, or profiling the two ends directly. And always sanity-check
a bisect result against what the commit actually touches — a test-only diff cannot move a runtime
row, and that check is what exposed this.

## Editing benchmark programs

- **Same algorithm, same inputs, same printed checksum** across every column that
  runs it — the harness gates on it. Idiomatic per language, not adversarial;
  the fairness rules live in the README.
- Files are named identically per benchmark (`fib.blsp`/`fib.clj`/`fib.ex`/`fib.c`/…)
  so they diff side by side. A new benchmark needs all eight ports plus a
  `benches` entry in `src/bench/rows.blsp` (and a C port if the row is compute and you
  want the floor — use `"all+c"`).
- For Brood idioms read `docs/brood-for-claude.md` before writing `.blsp`.

## Analysis docs

`FRONTIER.md` interprets the data for contributors (what's slow, why, what
would move it); its upstream twin is the brood repo's `docs/compute-frontier.md`.
Historical run data lives in `results/archive/` and git history — don't keep
stale analysis snapshots in `docs/`.
