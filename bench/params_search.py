from __future__ import annotations

import argparse
import math
import statistics
import time
from typing import Any

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()

import AS
from bench.PerformanceMeter import estimate_size, run_presign_sample


ACTION_ONLY_ACTIONS = ("csifish", "less", "meds", "alteq")


def exponent_range(action_name: str) -> range:
    if action_name in ("meds", "less"):
        return range(2, 13)
    if action_name in ("csidh", "csifish"):
        return range(1, 5)
    return range(1, 16)


def s_values(max_s: int | None = None) -> list[int]:
    values = [2**e for e in range(6)]
    if max_s is None:
        return values
    return [s for s in values if s <= max_s]


def security_rounds(n_exponent: int, s: int) -> int:
    s_exponent = int(math.log2(s))
    return math.ceil(128 / (n_exponent + s_exponent))


def format_kb(size_bytes: float) -> str:
    return f"{size_bytes / 1024:.1f}k"


def format_cell(R: int, presig_size: float, presign_time: float) -> str:
    return f"{R}/{format_kb(presig_size)}/{presign_time:.3f}s"


def public_key_sizes(action_name: str, impl_type: str, n: int, R: int, s_sweep: list[int]) -> list[int]:
    selected = AS.select_classes(action_name, impl_type)
    sizes = []
    for s in s_sweep:
        parameters = AS.make_parameters(action_name, impl_type, n=n, R=R, s=s)
        _, pk = selected.Signer(parameters).keyGen()
        sizes.append(estimate_size(pk, parameters, "public_key"))
    return sizes


def direct_action_components(action_name: str) -> tuple[Any, Any, Any]:
    action_name = action_name.lower()
    if action_name == "meds":
        from GroupActions.MEDS import MEDSAction, MEDSGroup

        group = MEDSGroup()
        action = MEDSAction(group)
        return group.sample, action.basepoint(), action.act
    if action_name == "less":
        from GroupActions.LESS import LESSAction, LESSGroup

        group = LESSGroup()
        action = LESSAction(group)
        return group.sample, action.basepoint(), action.act
    if action_name == "alteq":
        from GroupActions.ALTEQ import ALTEQAction, ALTEQGroup

        group = ALTEQGroup()
        action = ALTEQAction(group)
        return group.sample, action.basepoint(), action.act
    if action_name == "csifish":
        from GroupActions.CSIDH import CSIFiShAction, CSIFiShGroup

        group = CSIFiShGroup()
        action = CSIFiShAction(group)
        return group.sample, action.basepoint(), action.act
    if action_name == "csidh":
        from GroupActions.CSIDH import CSIDHAction, CSIDHGroup

        group = CSIDHGroup()
        action = CSIDHAction(group)
        return group.sample, action.basepoint(), action.act
    if action_name == "zpstar":
        from GroupActions.ZpStar import ZpStarAction, ZpStarGroup

        group = ZpStarGroup()
        action = ZpStarAction(group)
        return group.sample, action.basepoint(), action.act
    raise ValueError(f"unsupported action {action_name!r}")


def action_trial(sample_group_element: Any, basepoint: Any, act: Any) -> float:
    while True:
        witness = sample_group_element()
        try:
            start = time.perf_counter()
            act(witness, basepoint)
            return time.perf_counter() - start
        except RuntimeError:
            continue


def action_stats(action_name: str, trials: int) -> tuple[float, float]:
    sample_group_element, basepoint, act = direct_action_components(action_name)
    times = [action_trial(sample_group_element, basepoint, act) for _ in range(trials)]
    mean = statistics.fmean(times)
    std = statistics.stdev(times) if len(times) > 1 else 0.0
    return mean, std


def format_time(seconds: float) -> str:
    if seconds < 1e-3:
        return f"{seconds * 1e6:.1f}us"
    if seconds < 1:
        return f"{seconds * 1e3:.1f}ms"
    return f"{seconds:.3f}s"


def print_action_only(action_names: tuple[str, ...], impl_type: str, trials: int) -> None:
    print(f"Running action-only benchmarks impl={impl_type} trials={trials}", flush=True)
    print(
        "action".rjust(10)
        + "  "
        + "mean".rjust(12)
        + "  "
        + "std".rjust(12),
        flush=True,
    )
    for action_name in action_names:
        mean, std = action_stats(action_name, trials)
        print(
            action_name.rjust(10)
            + "  "
            + format_time(mean).rjust(12)
            + "  "
            + format_time(std).rjust(12),
            flush=True,
        )


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Sweep adaptor-signature n/R parameters.")
    parser.add_argument("--action", default="zpstar", help="Action to benchmark, or 'all' with --action-only.")
    parser.add_argument("--impl", choices=AS.IMPL_TYPES, default="native")
    parser.add_argument("--message", default="hello benchmark")
    parser.add_argument("--trials", type=int, default=10)
    parser.add_argument("--max-s", type=int, default=None, help="Largest s value to include.")
    parser.add_argument("--action-trials", type=int, default=1000, help="Number of group-action timing trials.")
    parser.add_argument(
        "--action-only",
        action="store_true",
        help="Only time raw group actions and skip public-key/presignature sweeps.",
    )
    args = parser.parse_args(argv)

    if args.trials <= 0:
        raise SystemExit("--trials must be positive")
    if args.action_trials <= 0:
        raise SystemExit("--action-trials must be positive")
    if args.max_s is not None and args.max_s < 1:
        raise SystemExit("--max-s must be at least 1")

    if args.action_only:
        if args.action.lower() == "all":
            print_action_only(ACTION_ONLY_ACTIONS, args.impl, args.action_trials)
        else:
            action_name = AS.select_classes(args.action, args.impl).action_name
            print_action_only((action_name,), args.impl, args.action_trials)
        return

    action_name = AS.select_classes(args.action, args.impl).action_name
    s_sweep = s_values(args.max_s)
    if not s_sweep:
        raise SystemExit("--max-s excludes all configured s values")
    first_n = 2 ** exponent_range(action_name).start
    action_mean, action_std = action_stats(
        action_name,
        trials=args.action_trials,
    )
    pk_sizes = public_key_sizes(action_name, args.impl, n=first_n, R=1, s_sweep=s_sweep)

    print(f"Running 2D benchmarks for action={action_name} impl={args.impl}")
    print(
        f"action: n={first_n} R=1 s=1 trials={args.action_trials} "
        f"mean={format_time(action_mean)} std={format_time(action_std)}",
        flush=True,
    )
    print(
        "pkKB: "
        + "  ".join(f"s={s}: {format_kb(size)}".rjust(12) for s, size in zip(s_sweep, pk_sizes)),
        flush=True,
    )
    print("Cell format: R/preSigKB/pSignSec", flush=True)
    print(
        "N".rjust(8)
        + "  "
        + "  ".join(f"s={s}".rjust(18) for s in s_sweep),
        flush=True,
    )
    for e in exponent_range(action_name):
        n = 2**e
        cells = []
        for s in s_sweep:
            R = security_rounds(e, s)
            parameters = AS.make_parameters(action_name, args.impl, n=n, R=R, s=s)
            results = [
                run_presign_sample(
                    action_name,
                    args.impl,
                    parameters=parameters,
                    message=args.message,
                )
                for _ in range(args.trials)
            ]

            avg_presign_size = sum(r["presign_size_bytes"] for r in results) / args.trials
            avg_presign_time = sum(r["presign_time_seconds"] for r in results) / args.trials
            cells.append(format_cell(R, avg_presign_size, avg_presign_time))

        print(
            f"{n:>8}  " + "  ".join(cell.rjust(18) for cell in cells),
            flush=True,
        )


if __name__ == "__main__":
    main()
