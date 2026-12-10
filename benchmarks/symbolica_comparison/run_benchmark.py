#!/usr/bin/env python3
"""STOCAS vs. Symbolica benchmark runner (M10-T2). See methodology.md for
what is measured, how, and why - read that before changing numbers here.

Usage: python3 benchmarks/symbolica_comparison/run_benchmark.py
       [--stocas-build-dir build/bench-release] [--reps N]
"""

from __future__ import annotations

import argparse
import datetime
import os
import platform
import statistics
import subprocess
import sys
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]


def _add_stocas_bindings_to_path(build_dir: Path) -> None:
    for module in ("atom_core", "poly_core", "pattern_core", "calculus_core"):
        python_dir = build_dir / "src" / module / "python"
        if not python_dir.is_dir():
            raise SystemExit(
                f"missing {python_dir} - build it first, e.g.:\n"
                f"  cmake -S . -B {build_dir} -DCMAKE_BUILD_TYPE=Release\n"
                f"  cmake --build {build_dir} -j --target "
                f"atom_core_c_api poly_core_c_api pattern_core_c_api calculus_core_c_api"
            )
        sys.path.insert(0, str(python_dir))


def _cpu_model() -> str:
    proc = platform.processor()
    if proc and not proc.startswith(("arm", "aarch")):
        return proc
    if sys.platform == "darwin":
        try:
            return subprocess.check_output(
                ["sysctl", "-n", "machdep.cpu.brand_string"], text=True
            ).strip()
        except (OSError, subprocess.CalledProcessError):
            pass
    elif sys.platform.startswith("linux"):
        try:
            with open("/proc/cpuinfo", encoding="utf-8") as handle:
                for line in handle:
                    if line.lower().startswith("model name"):
                        return line.split(":", 1)[1].strip()
        except OSError:
            pass
    return proc or "unknown"


def _git_commit() -> str:
    try:
        return subprocess.check_output(
            ["git", "rev-parse", "HEAD"], cwd=REPO_ROOT, text=True
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


def _time_reps(fn, reps: int) -> tuple[float, float]:
    """Returns (median, min) seconds over `reps` timed calls, after one
    discarded warm-up call."""
    fn()
    samples = []
    for _ in range(reps):
        start = time.perf_counter()
        fn()
        samples.append(time.perf_counter() - start)
    return statistics.median(samples), min(samples)


def _build_operations(atom_core, poly_core, pattern_core, calculus_core, symbolica):
    results = {}

    # Operation 1: parse + full polynomial expansion.
    expand_expr_str = "(a+b+c+1)^6"

    def stocas_expand():
        store = atom_core.AtomStore()
        expr = store.parse(expand_expr_str, "bench")
        return poly_core.simplify_rational(expr, "bench", ["a", "b", "c"])

    def symbolica_expand():
        return symbolica.Expression.parse(expand_expr_str).expand()

    results["parse_and_expand"] = ("(a+b+c+1)^6, fully expanded", stocas_expand, symbolica_expand)

    # Operation 2: rational function simplification.
    ratfunc_expr_str = "(x^2-1)/(x-1) + (y^2-4)/(y-2) + 1/(x*y)"

    def stocas_ratfunc():
        store = atom_core.AtomStore()
        expr = store.parse(ratfunc_expr_str, "bench")
        return poly_core.simplify_rational(expr, "bench", ["x", "y"])

    def symbolica_ratfunc():
        return symbolica.Expression.parse(ratfunc_expr_str).together()

    results["rational_simplify"] = (
        "(x^2-1)/(x-1) + (y^2-4)/(y-2) + 1/(x*y), combined/cancelled",
        stocas_ratfunc,
        symbolica_ratfunc,
    )

    # Operation 3: pattern-based rewriting, sin(x_) -> x_, over many terms.
    rewrite_term_count = 200

    def stocas_rewrite():
        store = atom_core.AtomStore()
        terms = [
            store.fun("calculus_core", "sin", [store.var("bench", f"v{i}")])
            for i in range(rewrite_term_count)
        ]
        target = store.add(terms)
        wildcard = store.var("bench", "x_")
        pattern = store.fun("calculus_core", "sin", [wildcard])
        return pattern_core.replace_all(pattern, wildcard, target)

    def symbolica_rewrite():
        wildcard = symbolica.Expression.symbol("x_")
        target = sum(
            symbolica.Expression.parse(f"sin(v{i})") for i in range(rewrite_term_count)
        )
        pattern = symbolica.Expression.parse("sin(x_)")
        return target.replace(pattern, wildcard)

    results["pattern_rewrite"] = (
        f"sin(x_) -> x_ across a sum of {rewrite_term_count} sin(...) terms",
        stocas_rewrite,
        symbolica_rewrite,
    )

    # Operation 4: symbolic differentiation.
    def stocas_derivative():
        store = atom_core.AtomStore()
        x = store.var("bench", "x")
        sin_x = store.fun("calculus_core", "sin", [x])
        cos_x = store.fun("calculus_core", "cos", [x])
        exp_x2 = store.fun("calculus_core", "exp", [store.pow(x, store.num(2))])
        ln_xp1 = store.fun("calculus_core", "ln", [store.add([x, store.num(1)])])
        expr = store.add([store.mul([sin_x, cos_x]), exp_x2, ln_xp1])
        return calculus_core.derivative(expr, "bench", "x")

    def symbolica_derivative():
        x = symbolica.Expression.symbol("x")
        expr = symbolica.Expression.parse("sin(x)*cos(x) + exp(x^2) + log(1+x)")
        return expr.derivative(x)

    results["derivative"] = (
        "d/dx [sin(x)*cos(x) + exp(x^2) + ln(1+x)]",
        stocas_derivative,
        symbolica_derivative,
    )

    return results


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--stocas-build-dir",
        default="build/bench-release",
        help="CMake build directory with Release *_c_api libraries built (default: %(default)s)",
    )
    parser.add_argument(
        "--reps", type=int, default=20, help="timed repetitions per operation (default: %(default)s)"
    )
    args = parser.parse_args()

    build_dir = (REPO_ROOT / args.stocas_build_dir).resolve()
    _add_stocas_bindings_to_path(build_dir)

    import atom_core  # noqa: E402 - path must be set up first
    import calculus_core  # noqa: E402
    import pattern_core  # noqa: E402
    import poly_core  # noqa: E402
    import symbolica  # noqa: E402

    operations = _build_operations(atom_core, poly_core, pattern_core, calculus_core, symbolica)

    rows = []
    for key, (description, stocas_fn, symbolica_fn) in operations.items():
        stocas_median, stocas_min = _time_reps(stocas_fn, args.reps)
        symbolica_median, symbolica_min = _time_reps(symbolica_fn, args.reps)
        rows.append((key, description, stocas_median, stocas_min, symbolica_median, symbolica_min))
        print(f"{key}: stocas median={stocas_median * 1e3:.3f}ms symbolica median={symbolica_median * 1e3:.3f}ms")

    timestamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H-%M-%SZ")

    reports_dir = REPO_ROOT / "benchmarks" / "symbolica_comparison" / "reports"
    reports_dir.mkdir(parents=True, exist_ok=True)
    report_path = reports_dir / f"{timestamp}.md"

    lines = [
        f"# STOCAS vs. Symbolica benchmark report - {timestamp}",
        "",
        "See ../methodology.md for what this measures and why.",
        "",
        "## Environment",
        "",
        f"- CPU: {_cpu_model()}",
        f"- Logical cores: {os.cpu_count()}",
        f"- OS: {platform.platform()}",
        f"- Python: {platform.python_version()}",
        f"- STOCAS commit: {_git_commit()}",
        f"- Symbolica version: {symbolica.get_version()}",
        f"- Repetitions per operation: {args.reps} (plus one discarded warm-up)",
        "",
        "## Results",
        "",
        "| Operation | STOCAS median (ms) | STOCAS min (ms) | Symbolica median (ms) | Symbolica min (ms) |",
        "|---|---|---|---|---|",
    ]
    for key, description, stocas_median, stocas_min, symbolica_median, symbolica_min in rows:
        lines.append(
            f"| {description} | {stocas_median * 1e3:.3f} | {stocas_min * 1e3:.3f} | "
            f"{symbolica_median * 1e3:.3f} | {symbolica_min * 1e3:.3f} |"
        )
    lines.append("")

    report_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"\nReport written to {report_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
