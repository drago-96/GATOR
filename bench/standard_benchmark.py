from __future__ import annotations

import argparse
import csv
import statistics
from pathlib import Path
from typing import Any

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()

import AS


ACTION_NAMES = ("csifish", "less", "meds", "alteq")
TIME_FIELDS = ("keygen", "presign", "preverify", "adapt", "extract", "sign", "verify")
SIZE_FIELDS = (
    "secret_key",
    "public_key",
    "presignature",
    "adapted_signature",
    "signature",
)


def progress(message: str) -> None:
    print(message, flush=True)


def mean_std(values: list[float]) -> tuple[float, float]:
    if not values:
        raise ValueError("cannot summarize an empty sample")
    return statistics.fmean(values), statistics.stdev(values) if len(values) > 1 else 0.0


def run_trial(action_name: str, impl_type: str, s: int, message: str) -> dict[str, Any]:
    adaptor = AS.run_protocol(action_name, impl_type, s=s, message=message)
    base = AS.run_base_signature_scheme(
        action_name,
        impl_type,
        n=int(adaptor["n"]),
        R=int(adaptor["R"]),
        s=int(adaptor["s"]),
        message=message,
    )
    times = {
        "keygen": adaptor["times"]["keygen"],
        "presign": adaptor["times"]["presign"],
        "preverify": adaptor["times"]["preverify"],
        "adapt": adaptor["times"]["adapt"],
        "extract": adaptor["times"]["extract"],
        "sign": base["times"]["sign"],
        "verify": base["times"]["verify"],
    }
    sizes = {
        "secret_key": adaptor["sizes"]["secret_key"],
        "public_key": adaptor["sizes"]["public_key"],
        "presignature": adaptor["sizes"]["presignature"],
        "adapted_signature": adaptor["sizes"]["adapted_signature"],
        "signature": base["sizes"]["signature"],
    }

    return {
        "action": adaptor["action"],
        "impl": adaptor["impl_type"],
        "n": adaptor["n"],
        "R": adaptor["R"],
        "s": adaptor["s"],
        "times": times,
        "sizes": sizes,
    }


def summarize_trials(samples: list[dict[str, Any]], trials: int) -> dict[str, Any]:
    first = samples[0]
    row: dict[str, Any] = {
        "action": first["action"],
        "impl": first["impl"],
        "s": first["s"],
        "n": first["n"],
        "R": first["R"],
        "trials": trials,
    }

    for field in TIME_FIELDS:
        values = [float(sample["times"][field]) for sample in samples]
        mean, std = mean_std(values)
        row[f"{field}_time_mean_seconds"] = mean
        row[f"{field}_time_std_seconds"] = std

    for field in SIZE_FIELDS:
        values = [float(sample["sizes"][field]) for sample in samples]
        mean, std = mean_std(values)
        row[f"{field}_size_bytes"] = int(round(mean))
        row[f"{field}_size_bytes_mean"] = mean
        row[f"{field}_size_bytes_std"] = std

    return row


def write_csv(path: Path, rows: list[dict[str, Any]]) -> None:
    if not rows:
        raise RuntimeError("no benchmark rows to write")
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)


def write_action_csvs(out_dir: Path, rows: list[dict[str, Any]]) -> list[Path]:
    paths = []
    for action_name in sorted({str(row["action"]) for row in rows}):
        action_rows = [row for row in rows if row["action"] == action_name]
        path = out_dir / f"{action_name}_standard_full.csv"
        write_csv(path, action_rows)
        paths.append(path)
    return paths


def run_standard_benchmarks(
    *,
    actions: tuple[str, ...],
    s_values: tuple[int, ...] | None,
    impl_type: str,
    trials: int,
    message: str,
) -> list[dict[str, Any]]:
    rows = []
    for action_name in actions:
        action_s_values = AS.standard_s_values(action_name) if s_values is None else s_values
        for s in action_s_values:
            choice = AS.standard_parameter_choice(action_name, s)
            progress(
                f"[{action_name}] s={s} N={choice.n} R={choice.R}: "
                f"running {trials} trial(s)"
            )
            samples = [
                run_trial(action_name, impl_type, s, message)
                for _ in range(trials)
            ]
            row = summarize_trials(samples, trials)
            progress(
                f"[{action_name}] s={s} done: "
                f"pSign={row['presign_time_mean_seconds']:.3f}s, "
                f"sign={row['sign_time_mean_seconds']:.3f}s, "
                f"pSig={row['presignature_size_bytes'] / 1024:.1f} KiB"
            )
            rows.append(row)
    return rows


def parse_actions(value: str, impl_type: str) -> tuple[str, ...]:
    if value.lower() == "all":
        return ACTION_NAMES
    return tuple(AS.select_classes(part.strip(), impl_type).action_name for part in value.split(",") if part.strip())


def parse_s_values(value: str) -> tuple[int, ...]:
    return tuple(int(part.strip()) for part in value.split(",") if part.strip())


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Benchmark standard parameters for all actions and s values.")
    parser.add_argument("--action", default="all", help="Action name, comma list, or 'all'.")
    parser.add_argument("--impl", choices=AS.IMPL_TYPES, default="native")
    parser.add_argument("--s", default="all", help="s value, comma list, or 'all'.")
    parser.add_argument("--trials", type=int, default=100)
    parser.add_argument("--message", default="hello standard benchmark")
    parser.add_argument("--out-dir", type=Path, default=Path("benchmark_data"))
    parser.add_argument(
        "--out",
        type=Path,
        default=None,
        help="Single output CSV path. Only valid when benchmarking one action.",
    )
    args = parser.parse_args(argv)

    if args.trials <= 0:
        raise SystemExit("--trials must be positive")

    actions = parse_actions(args.action, args.impl)
    s_values = None if args.s.lower() == "all" else parse_s_values(args.s)
    if s_values is not None:
        for s in s_values:
            if s <= 0:
                raise SystemExit("--s values must be positive")

    rows = run_standard_benchmarks(
        actions=actions,
        s_values=s_values,
        impl_type=args.impl,
        trials=args.trials,
        message=args.message,
    )
    if args.out is not None:
        if len(actions) != 1:
            raise SystemExit("--out can only be used with one action; use --out-dir for multi-action runs")
        write_csv(args.out, rows)
        progress(f"Wrote {args.out}")
    else:
        for path in write_action_csvs(args.out_dir, rows):
            progress(f"Wrote {path}")


if __name__ == "__main__":
    main()
