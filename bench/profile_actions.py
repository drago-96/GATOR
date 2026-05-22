from __future__ import annotations

import argparse
import gc
import statistics
import time
from collections.abc import Callable
from typing import Any

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()


def time_repeated(func: Callable[[], Any], iterations: int, warmup: int) -> list[float]:
    for _ in range(warmup):
        func()

    gc_was_enabled = gc.isenabled()
    gc.disable()
    try:
        samples = []
        for _ in range(iterations):
            start = time.perf_counter_ns()
            func()
            samples.append((time.perf_counter_ns() - start) / 1_000_000_000)
        return samples
    finally:
        if gc_was_enabled:
            gc.enable()


def summarize(samples: list[float]) -> dict[str, float]:
    ordered = sorted(samples)
    return {
        "mean": statistics.fmean(samples),
        "median": statistics.median(samples),
        "min": ordered[0],
        "p90": ordered[int(0.90 * (len(ordered) - 1))],
        "max": ordered[-1],
    }


def print_summary(name: str, samples: list[float]) -> None:
    stats = summarize(samples)
    print(
        f"{name:<24}"
        f" median={stats['median'] * 1e6:10.2f} us"
        f" mean={stats['mean'] * 1e6:10.2f} us"
        f" min={stats['min'] * 1e6:10.2f} us"
        f" p90={stats['p90'] * 1e6:10.2f} us"
        f" max={stats['max'] * 1e6:10.2f} us"
    )


def profile_meds(iterations: int, warmup: int) -> None:
    from GroupActions.MEDS import meds

    g = meds.sample_group_element()
    x = meds.sample_base_element()
    y = meds.act(g, x)

    group_bytes = len(g.serialize())
    set_bytes = len(x.serialize())
    m = meds.MEDS_m
    n = meds.MEDS_n
    k = meds.MEDS_k
    action_mul_terms = k * (m * m * n + m * n * n)

    print("MEDS")
    print(f"  params: k={k}, m={m}, n={n}, q={meds.MEDS_p}")
    print(f"  serialized: group={group_bytes} bytes, set={set_bytes} bytes")
    print(f"  action core: {k} blocks of A({m}x{m})*G_i({m}x{n})*B({n}x{n})")
    print(f"  rough multiply terms per action: {action_mul_terms:,}")
    print_summary("  sample_group", time_repeated(meds.sample_group_element, iterations, warmup))
    print_summary("  sample_base", time_repeated(meds.sample_base_element, iterations, warmup))
    print_summary("  action", time_repeated(lambda: meds.act(g, x), iterations, warmup))
    print_summary("  serialize_group", time_repeated(g.serialize, iterations, warmup))
    print_summary("  serialize_set", time_repeated(y.serialize, iterations, warmup))
    print()


def profile_less(iterations: int, warmup: int) -> None:
    from GroupActions.LESS import less

    g = less.sample_group_element()
    x = less.sample_base_element()
    y = less.act(g, x)

    group_bytes = len(g.serialize())
    set_bytes = len(x.serialize())
    n = less.LESS_N
    k = less.LESS_K
    monomial_terms = k * n
    rref_scale = k * k * n

    print("LESS")
    print(f"  params: N={n}, K={k}, q={less.LESS_Q}")
    print(f"  serialized: group={group_bytes} bytes, set={set_bytes} bytes")
    print("  action core: monomial column scaling/permutation, then RREF")
    print(f"  rough monomial multiply terms per action: {monomial_terms:,}")
    print(f"  rough RREF K^2*N scale per action: {rref_scale:,}")
    print_summary("  sample_group", time_repeated(less.sample_group_element, iterations, warmup))
    print_summary("  sample_base", time_repeated(less.sample_base_element, iterations, warmup))
    print_summary("  action", time_repeated(lambda: less.act(g, x), iterations, warmup))
    print_summary("  serialize_group", time_repeated(g.serialize, iterations, warmup))
    print_summary("  serialize_set", time_repeated(y.serialize, iterations, warmup))
    print()


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Profile standalone MEDS and LESS group-action primitives."
    )
    parser.add_argument("--iterations", type=int, default=200)
    parser.add_argument("--warmup", type=int, default=20)
    args = parser.parse_args()

    if args.iterations <= 0:
        raise SystemExit("--iterations must be positive")
    if args.warmup < 0:
        raise SystemExit("--warmup must be non-negative")

    profile_meds(args.iterations, args.warmup)
    profile_less(args.iterations, args.warmup)


if __name__ == "__main__":
    main()
