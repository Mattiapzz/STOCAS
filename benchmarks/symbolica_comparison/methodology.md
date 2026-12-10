# STOCAS vs. Symbolica: benchmark methodology

M10-T2 exit criterion: a benchmark suite comparing STOCAS against the
original [Symbolica](https://symbolica.io) project (the Rust CAS this
repository ports to C++20), with documented methodology/hardware, producing
a report artifact.

## What is measured

Four representative CAS operations, chosen because both libraries expose a
directly equivalent call - every pair below does the *same* mathematical
operation, not a superficially similar one:

| # | Operation | STOCAS call | Symbolica call |
|---|---|---|---|
| 1 | Parse + full polynomial expansion of `(a+b+c+1)^N` | `atom_core.AtomStore.parse()` + `poly_core.simplify_rational()` | `Expression.parse().expand()` |
| 2 | Rational function simplification (combine over a common denominator, cancel via GCD) | `poly_core.simplify_rational()` | `Expression.parse().together()` |
| 3 | Pattern-based term rewriting (`sin(x_) -> x_` across a sum of many `sin(...)` terms) | `pattern_core.replace_all()` | `Expression.replace()` |
| 4 | Symbolic differentiation of a mixed `sin`/`cos`/`exp`/`log` expression | `calculus_core.derivative()` | `Expression.derivative()` |

Both sides parse/build the identical input expression (same string, modulo
each library's own parser syntax) and perform the identical operation; the
STOCAS calls go through its real, shipped Python C-API bindings (`ctypes`
over the same `*_c_api.so` built for the project's own binding tests), not
a specially-tuned internal path.

## How it is measured

For each operation: one discarded warm-up call, then `N` timed repetitions
via `time.perf_counter()`. The report records the **median** and **min**
of the `N` samples (median resists GC/OS-scheduling outliers better than
the mean; min shows each engine's best case). `N` and the input size are
fixed per operation in `run_benchmark.py` and documented in the generated
report itself, not just here.

## Hardware / software capture

Every report records, at generation time:
- CPU model (`platform.processor()`, or `sysctl -n machdep.cpu.brand_string`
  on macOS / `/proc/cpuinfo`'s `model name` on Linux when `platform.processor()`
  returns an architecture string like `arm`), logical core count
  (`os.cpu_count()`), OS (`platform.platform()`).
- STOCAS's git commit (`git rev-parse HEAD`) and Symbolica's reported
  version (`symbolica.get_version()`).

This makes every report self-describing: a number without its hardware/
software context is meaningless, and timings are never comparable *across*
reports generated on different machines - only the operations *within* one
report are meant to be compared to each other.

## Honest caveats

- **This is a tracked baseline, not a performance claim.** STOCAS is a
  young C++ port (M1-M9 of its roadmap at the time this suite was written);
  Symbolica is a mature, highly-optimized Rust library with years of
  targeted engineering (custom allocators, specialized polynomial
  arithmetic backends, a licensed multi-core mode this suite does not
  exercise - the installed package runs single-threaded under its free
  tier). A slower result on STOCAS's side reflects relative project
  maturity, not a fundamental limitation of the approach.
- Symbolica exposes many operations (full Groebner bases, tensor networks,
  numerical integration, compiled evaluators) that STOCAS's Python bindings
  don't expose yet; this suite only covers the intersection of what both
  sides can actually do today, by design (see M9-T2's scope notes in each
  binding module's C API header for what was deliberately left out).
- Wall-clock process-level timing includes Python/`ctypes` call overhead on
  the STOCAS side and PyO3 call overhead on the Symbolica side equally -
  neither is a pure "native code" number, which is appropriate since both
  are measured the same way a real Python caller would experience them.

## Running it

```sh
pip install symbolica
cmake -S . -B build/bench-release -DCMAKE_BUILD_TYPE=Release
cmake --build build/bench-release -j \
  --target atom_core_c_api poly_core_c_api pattern_core_c_api calculus_core_c_api
python3 benchmarks/symbolica_comparison/run_benchmark.py
```

The report is written to `benchmarks/symbolica_comparison/reports/<ISO
timestamp>.md` (gitignored - these are hardware-dependent numbers, not
something to commit as if they were a universal truth).
