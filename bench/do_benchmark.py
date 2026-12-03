from __future__ import annotations

import argparse
import csv
import math
import statistics
import time
from pathlib import Path
from typing import Any, Iterable

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()

import AS
from bench.PerformanceMeter import estimate_size, get_group, run_presign_sample


TABLE_ACTION_NAMES = ("csifish", "less", "meds", "alteq")
ACTION_LABELS = {
    "alteq": "ALTEQ",
    "csifish": "CSI-FiSh",
    "less": "LESS",
    "meds": "MEDS",
}


def progress(message: str) -> None:
    print(message, flush=True)


def exponent_range(action_name: str) -> range:
    if action_name == "meds":
        return range(1, 15)
    if action_name == "less":
        return range(1, 13)
    if action_name in ("csidh", "csifish"):
        return range(1, 8)
    if action_name == "alteq":
        return range(1, 13)
    return range(1, 10)


def s_values(max_s: int | None = None) -> list[int]:
    values = [2**e for e in range(7)]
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


def mean_std(values: Iterable[float]) -> tuple[float, float]:
    samples = list(values)
    if not samples:
        raise ValueError("cannot summarize an empty sample")
    mean = statistics.fmean(samples)
    std = statistics.stdev(samples) if len(samples) > 1 else 0.0
    return mean, std


def safe_size(value: int | None, name: str) -> int:
    if value is None:
        raise RuntimeError(f"could not estimate {name} size")
    return value


def run_action_trial(parameters: Any) -> float:
    group = get_group(parameters)
    basepoint = parameters.action.basepoint()
    while True:
        witness = group.sample()
        try:
            start = time.perf_counter()
            parameters.action.act(witness, basepoint)
            return time.perf_counter() - start
        except RuntimeError:
            continue


def benchmark_action(
    action_name: str,
    impl_type: str,
    *,
    n: int,
    R: int,
    s_sweep: list[int],
    trials: int,
) -> list[dict[str, Any]]:
    rows = []
    for s in s_sweep:
        parameters = AS.make_parameters(action_name, impl_type, n=n, R=R, s=s)
        mean, std = mean_std(run_action_trial(parameters) for _ in range(trials))
        progress(
            f"  [{action_name}] action timing s={s} done: "
            f"mean={format_latex_time(mean)}, std={format_latex_time(std)}"
        )
        rows.append(
            {
                "action": action_name,
                "impl": impl_type,
                "n": n,
                "R": R,
                "s": s,
                "trials": trials,
                "action_time_mean_seconds": mean,
                "action_time_std_seconds": std,
            }
        )
    return rows


def benchmark_keygen(
    action_name: str,
    impl_type: str,
    *,
    n: int,
    R: int,
    s_sweep: list[int],
    trials: int,
) -> list[dict[str, Any]]:
    selected = AS.select_classes(action_name, impl_type)
    rows = []
    for s in s_sweep:
        parameters = AS.make_parameters(action_name, impl_type, n=n, R=R, s=s)
        times = []
        pk_sizes = []
        for _ in range(trials):
            signer = selected.Signer(parameters)
            start = time.perf_counter()
            _, pk = signer.keyGen()
            times.append(time.perf_counter() - start)
            pk_sizes.append(safe_size(estimate_size(pk, parameters, "public_key"), "public key"))

        mean_time, std_time = mean_std(times)
        pk_size = int(round(statistics.fmean(pk_sizes)))
        progress(
            f"  [{action_name}] keygen s={s} done: "
            f"pk={format_bytes_kb(pk_size)}, mean={format_latex_time(mean_time)}, "
            f"std={format_latex_time(std_time)}"
        )
        rows.append(
            {
                "action": action_name,
                "impl": impl_type,
                "n": n,
                "R": R,
                "s": s,
                "trials": trials,
                "public_key_size_bytes": pk_size,
                "keygen_time_mean_seconds": mean_time,
                "keygen_time_std_seconds": std_time,
            }
        )
    return rows


def benchmark_presign_sweep(
    action_name: str,
    impl_type: str,
    *,
    max_n: int | None,
    s_sweep: list[int],
    trials: int,
    message: str,
) -> list[dict[str, Any]]:
    rows = []
    exponents = [e for e in exponent_range(action_name) if max_n is None or 2**e <= max_n]
    for e in exponents:
        n = 2**e
        for s in s_sweep:
            R = security_rounds(e, s)
            parameters = AS.make_parameters(action_name, impl_type, n=n, R=R, s=s)
            results = []
            for _ in range(trials):
                results.append(
                    run_presign_sample(
                        action_name,
                        impl_type,
                        parameters=parameters,
                        message=message,
                    )
                )

            size_mean, size_std = mean_std(float(r["presign_size_bytes"]) for r in results)
            time_mean, time_std = mean_std(float(r["presign_time_seconds"]) for r in results)
            progress(
                f"  [{action_name}] presign N={n} s={s} done: "
                f"size={format_bytes_kb(size_mean)}, mean={format_latex_time(time_mean)}, "
                f"std={format_latex_time(time_std)}"
            )
            rows.append(
                {
                    "action": action_name,
                    "impl": impl_type,
                    "n": n,
                    "n_exponent": e,
                    "R": R,
                    "s": s,
                    "trials": trials,
                    "presignature_size_bytes": int(round(size_mean)),
                    "presignature_size_bytes_mean": size_mean,
                    "presignature_size_bytes_std": size_std,
                    "presign_time_mean_seconds": time_mean,
                    "presign_time_std_seconds": time_std,
                }
            )
    return rows


def write_csv(path: Path, rows: list[dict[str, Any]]) -> None:
    if not rows:
        raise RuntimeError(f"no rows to write to {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    progress(f"  writing {path}")
    with path.open("w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)


def format_bytes_kb(size_bytes: float) -> str:
    return f"{size_bytes / 1024:.1f} KiB"


def format_latex_time(seconds: float) -> str:
    if seconds < 1e-3:
        return f"{seconds * 1e6:.1f} us"
    if seconds < 1:
        return f"{seconds * 1e3:.1f} ms"
    return f"{seconds:.3f} s"


def format_latex_time_with_std(mean: float, std: float) -> str:
    return f"{format_latex_time(mean)} $\\pm$ {format_latex_time(std)}"


def build_table_rows(
    *,
    s_sweep: list[int],
    keygen_rows: list[dict[str, Any]],
    sweep_rows: list[dict[str, Any]],
) -> list[dict[str, str]]:
    columns = [f"s_{s}" for s in s_sweep]
    table_rows: list[dict[str, str]] = []
    keygen_by_s = {int(row["s"]): row for row in keygen_rows}

    pk_row = {"row": "Public key size"}
    keygen_row = {"row": "KeyGen time"}
    for s in s_sweep:
        row = keygen_by_s[s]
        pk_row[f"s_{s}"] = format_bytes_kb(float(row["public_key_size_bytes"]))
        keygen_row[f"s_{s}"] = format_latex_time_with_std(
            float(row["keygen_time_mean_seconds"]),
            float(row["keygen_time_std_seconds"]),
        )
    table_rows.extend([pk_row, keygen_row])

    n_values = sorted({int(row["n"]) for row in sweep_rows})
    sweep_by_n_s = {(int(row["n"]), int(row["s"])): row for row in sweep_rows}
    for n in n_values:
        out = {"row": f"$N={n}$"}
        for s in s_sweep:
            row = sweep_by_n_s[(n, s)]
            out[f"s_{s}"] = (
                f"{format_bytes_kb(float(row['presignature_size_bytes_mean']))} / "
                f"{format_latex_time(float(row['presign_time_mean_seconds']))}"
            )
        table_rows.append(out)

    for row in table_rows:
        for column in columns:
            row.setdefault(column, "")
    return table_rows


def write_latex_table(path: Path, *, action_name: str, s_sweep: list[int], table_csv: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    progress(f"  writing {path}")
    macro = f"{action_name.replace('-', '')}BenchTable"
    column_names = "\n".join(
        f"  columns/s_{s}/.style={{column name={{$s={s}$}}}},"
        for s in s_sweep
    )
    column_list = ",".join(["row"] + [f"s_{s}" for s in s_sweep])
    label = ACTION_LABELS.get(action_name, action_name.upper())
    path.write_text(
        "\n".join(
            [
                "% Requires \\usepackage{booktabs,pgfplotstable}.",
                f"\\pgfplotstableread[col sep=comma]{{{table_csv.as_posix()}}}\\{macro}",
                "\\pgfplotstabletypeset[",
                "  string type,",
                "  every head row/.style={before row=\\toprule, after row=\\midrule},",
                "  every last row/.style={after row=\\bottomrule},",
                f"  columns={{{column_list}}},",
                "  columns/row/.style={column name={}},",
                column_names,
                f"]\\{macro}",
                "",
                f"% {label}: data generated by do_benchmark.py.",
            ]
        )
    )


def write_action_outputs(
    *,
    action_name: str,
    impl_type: str,
    out_dir: Path,
    max_n: int | None,
    max_s: int | None,
    action_trials: int,
    keygen_trials: int,
    sweep_trials: int,
    message: str,
) -> dict[str, Path]:
    s_sweep = s_values(max_s)
    if not s_sweep:
        raise RuntimeError("max_s excludes all configured s values")
    first_n = 2 ** exponent_range(action_name).start
    keygen_n = first_n
    keygen_R = 1

    print(
        f"Running {action_name}: micro={action_trials}/{keygen_trials} trials, "
        f"sweep={sweep_trials} trials, max_n={max_n or 'full'}, max_s={max_s or 'full'}",
        flush=True,
    )
    action_rows = benchmark_action(
        action_name,
        impl_type,
        n=keygen_n,
        R=keygen_R,
        s_sweep=s_sweep,
        trials=action_trials,
    )
    keygen_rows = benchmark_keygen(
        action_name,
        impl_type,
        n=keygen_n,
        R=keygen_R,
        s_sweep=s_sweep,
        trials=keygen_trials,
    )
    sweep_rows = benchmark_presign_sweep(
        action_name,
        impl_type,
        max_n=max_n,
        s_sweep=s_sweep,
        trials=sweep_trials,
        message=message,
    )
    table_rows = build_table_rows(s_sweep=s_sweep, keygen_rows=keygen_rows, sweep_rows=sweep_rows)

    prefix = f"{action_name}_{impl_type}"
    paths = {
        "action_csv": out_dir / f"{prefix}_action.csv",
        "keygen_csv": out_dir / f"{prefix}_keygen.csv",
        "sweep_csv": out_dir / f"{prefix}_presign_sweep.csv",
        "table_csv": out_dir / f"{prefix}_table.csv",
        "latex": out_dir / f"{prefix}_table.tex",
    }
    write_csv(paths["action_csv"], action_rows)
    write_csv(paths["keygen_csv"], keygen_rows)
    write_csv(paths["sweep_csv"], sweep_rows)
    write_csv(paths["table_csv"], table_rows)
    write_latex_table(paths["latex"], action_name=action_name, s_sweep=s_sweep, table_csv=paths["table_csv"])
    return paths


def read_csv(path: Path) -> list[dict[str, str]]:
    with path.open(newline="") as handle:
        return list(csv.DictReader(handle))


def action_count_check_rows(
    *,
    action_name: str,
    impl_type: str,
    out_dir: Path,
    threshold: float,
) -> list[dict[str, Any]]:
    prefix = f"{action_name}_{impl_type}"
    action_csv = out_dir / f"{prefix}_action.csv"
    sweep_csv = out_dir / f"{prefix}_presign_sweep.csv"
    action_rows = read_csv(action_csv)
    sweep_rows = read_csv(sweep_csv)
    action_time_by_s = {
        int(float(row["s"])): float(row["action_time_mean_seconds"])
        for row in action_rows
    }

    rows = []
    for row in sweep_rows:
        n = int(float(row["n"]))
        s = int(float(row["s"]))
        n_exponent = int(float(row.get("n_exponent") or math.log2(n)))
        r_from_security = security_rounds(n_exponent, s)
        r_from_csv = int(float(row["R"]))
        action_time = action_time_by_s[s]
        presign_time = float(row["presign_time_mean_seconds"])
        measured_actions = presign_time / action_time
        naive_expected_actions = n * r_from_security
        naive_expected_actions_csv_R = n * r_from_csv
        naive_expected_actions_unrounded = n * (128 / (n_exponent + int(math.log2(s))))
        expected_actions = (r_from_csv - 1) * (n + 1) + 3.2 * n
        ratio = measured_actions / expected_actions
        relative_error = abs(measured_actions - expected_actions) / expected_actions
        rows.append(
            {
                "action": action_name,
                "impl": impl_type,
                "n": n,
                "n_exponent": n_exponent,
                "s": s,
                "R": r_from_csv,
                "security_R": r_from_security,
                "presign_time_mean_seconds": presign_time,
                "action_time_mean_seconds": action_time,
                "measured_actions": measured_actions,
                "expected_actions": expected_actions,
                "expected_actions_formula": "(R-1)*(N+1)+3.2*N",
                "naive_expected_actions": naive_expected_actions,
                "naive_expected_actions_csv_R": naive_expected_actions_csv_R,
                "naive_expected_actions_unrounded": naive_expected_actions_unrounded,
                "measured_over_expected": ratio,
                "relative_error": relative_error,
                "far_from_expected": int(relative_error > threshold),
            }
        )
    return rows


def write_action_count_checks(
    *,
    actions: tuple[str, ...],
    impl_type: str,
    out_dir: Path,
    threshold: float,
) -> list[Path]:
    all_rows = []
    written = []
    for action_name in actions:
        prefix = f"{action_name}_{impl_type}"
        action_csv = out_dir / f"{prefix}_action.csv"
        sweep_csv = out_dir / f"{prefix}_presign_sweep.csv"
        if not action_csv.exists() or not sweep_csv.exists():
            print(f"Skipping {action_name}: missing {action_csv} or {sweep_csv}")
            continue

        rows = action_count_check_rows(
            action_name=action_name,
            impl_type=impl_type,
            out_dir=out_dir,
            threshold=threshold,
        )
        path = out_dir / f"{prefix}_action_count_check.csv"
        write_csv(path, rows)
        written.append(path)
        all_rows.extend(rows)

    if not all_rows:
        raise RuntimeError(f"no action-count rows found in {out_dir}")

    combined = out_dir / f"all_{impl_type}_action_count_check.csv"
    write_csv(combined, all_rows)
    written.append(combined)

    worst = sorted(all_rows, key=lambda row: float(row["relative_error"]), reverse=True)[:10]
    print(f"Action-count check summary, threshold={threshold:.0%}:")
    for action_name in sorted({str(row["action"]) for row in all_rows}):
        action_rows = [row for row in all_rows if row["action"] == action_name]
        ratios = [float(row["measured_over_expected"]) for row in action_rows]
        far_count = sum(int(row["far_from_expected"]) for row in action_rows)
        print(
            f"  {action_name}: rows={len(action_rows)}, far={far_count}, "
            f"ratio mean={statistics.fmean(ratios):.3f}, "
            f"min={min(ratios):.3f}, max={max(ratios):.3f}"
        )
    print(f"Worst measured/expected action-count deviations, threshold={threshold:.0%}:")
    for row in worst:
        marker = " FAR" if int(row["far_from_expected"]) else ""
        print(
            f"  {row['action']} N={row['n']} s={row['s']} R={row['R']}: "
            f"measured={float(row['measured_actions']):.1f}, "
            f"expected={float(row['expected_actions']):.1f}, "
            f"ratio={float(row['measured_over_expected']):.3f}, "
            f"relerr={float(row['relative_error']):.1%}{marker}"
        )
    return written


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Generate adaptor-signature benchmark CSVs and LaTeX tables.")
    parser.add_argument(
        "--action",
        default="zpstar",
        help="Action to benchmark, or 'all' for CSI-FiSh, LESS, MEDS, and ALTEQ.",
    )
    parser.add_argument("--impl", choices=AS.IMPL_TYPES, default="native")
    parser.add_argument("--message", default="hello benchmark")
    parser.add_argument("--trials", type=int, default=10, help="Number of presignature trials per (N, s).")
    parser.add_argument("--action-trials", type=int, default=100, help="Number of group-action timing trials.")
    parser.add_argument("--keygen-trials", type=int, default=100, help="Number of key-generation timing trials.")
    parser.add_argument("--max-n", type=int, default=None, help="Skip sweep rows with N larger than this value.")
    parser.add_argument("--max-s", type=int, default=None, help="Largest s value to include.")
    parser.add_argument("--out-dir", type=Path, default=Path("benchmark_data"))
    parser.add_argument(
        "--check-action-counts",
        action="store_true",
        help="Read existing benchmark CSVs and compare pSign/action time against (R-1)*(N+1)+3.2*N.",
    )
    parser.add_argument(
        "--action-count-threshold",
        type=float,
        default=0.25,
        help="Relative-error threshold used to flag rows as far from expected.",
    )
    args = parser.parse_args(argv)

    for name in ("--trials", "--action-trials", "--keygen-trials"):
        if getattr(args, name.removeprefix("--").replace("-", "_")) <= 0:
            raise SystemExit(f"{name} must be positive")
    if args.max_s is not None and args.max_s < 1:
        raise SystemExit("--max-s must be at least 1")
    if args.action_count_threshold < 0:
        raise SystemExit("--action-count-threshold must be nonnegative")

    if args.action.lower() == "all":
        actions = TABLE_ACTION_NAMES
    else:
        actions = (AS.select_classes(args.action, args.impl).action_name,)

    if args.check_action_counts:
        paths = write_action_count_checks(
            actions=actions,
            impl_type=args.impl,
            out_dir=args.out_dir,
            threshold=args.action_count_threshold,
        )
        print("Wrote:")
        for path in paths:
            print(f"  {path}")
        return

    all_paths = []
    for action_name in actions:
        paths = write_action_outputs(
            action_name=action_name,
            impl_type=args.impl,
            out_dir=args.out_dir,
            max_n=args.max_n,
            max_s=args.max_s,
            action_trials=args.action_trials,
            keygen_trials=args.keygen_trials,
            sweep_trials=args.trials,
            message=args.message,
        )
        all_paths.extend(paths.values())

    print("Wrote:")
    for path in all_paths:
        print(f"  {path}")


if __name__ == "__main__":
    main()
