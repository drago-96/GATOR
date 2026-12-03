from __future__ import annotations

import argparse
import csv
import math
import os
import tempfile
from pathlib import Path
from typing import Any

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()

os.environ.setdefault("MPLCONFIGDIR", tempfile.gettempdir())
os.environ.setdefault("XDG_CACHE_HOME", tempfile.gettempdir())

import matplotlib

matplotlib.use("Agg")
matplotlib.rcParams["pdf.fonttype"] = 42
matplotlib.rcParams["ps.fonttype"] = 42
import matplotlib.pyplot as plt


def read_csv(path: Path) -> list[dict[str, str]]:
    with path.open(newline="") as handle:
        return list(csv.DictReader(handle))


def infer_keygen_csv(sweep_csv: Path) -> Path:
    name = sweep_csv.name.replace("_presign_sweep.csv", "_keygen.csv")
    if name == sweep_csv.name:
        raise ValueError("--keygen-csv is required unless the sweep file ends with _presign_sweep.csv")
    return sweep_csv.with_name(name)


def parse_float(row: dict[str, str], name: str) -> float:
    try:
        return float(row[name])
    except KeyError as exc:
        raise ValueError(f"missing column {name!r}") from exc


def parse_int(row: dict[str, str], name: str) -> int:
    return int(parse_float(row, name))


def bubble_sizes(pk_sizes_bytes: list[float], area_per_kb: float, min_area: float) -> list[float]:
    return [min_area + (value / 1024) * area_per_kb for value in pk_sizes_bytes]


def pareto_front_indices(x_values: list[float], y_values: list[float]) -> list[int]:
    front = []
    for i, (x_i, y_i) in enumerate(zip(x_values, y_values)):
        dominated = False
        for j, (x_j, y_j) in enumerate(zip(x_values, y_values)):
            if i == j:
                continue
            no_worse = x_j <= x_i and y_j <= y_i
            strictly_better = x_j < x_i or y_j < y_i
            if no_worse and strictly_better:
                dominated = True
                break
        if not dominated:
            front.append(i)
    return sorted(front, key=lambda idx: x_values[idx])


def load_points(sweep_csv: Path, keygen_csv: Path) -> list[dict[str, Any]]:
    sweep_rows = read_csv(sweep_csv)
    keygen_rows = read_csv(keygen_csv)
    if not sweep_rows:
        raise ValueError(f"{sweep_csv} has no rows")
    if not keygen_rows:
        raise ValueError(f"{keygen_csv} has no rows")

    pk_by_s = {parse_int(row, "s"): parse_float(row, "public_key_size_bytes") for row in keygen_rows}
    missing_s = sorted({parse_int(row, "s") for row in sweep_rows if parse_int(row, "s") not in pk_by_s})
    if missing_s:
        raise ValueError(f"{keygen_csv} has no public-key size for s={missing_s}")

    points = []
    for row in sweep_rows:
        s = parse_int(row, "s")
        points.append(
            {
                "action": row.get("action", sweep_csv.stem).upper(),
                "impl": row.get("impl", ""),
                "n": parse_int(row, "n"),
                "s": s,
                "x_kb": parse_float(row, "presignature_size_bytes_mean") / 1024,
                "y_ms": parse_float(row, "presign_time_mean_seconds") * 1000,
                "pk_size_bytes": pk_by_s[s],
            }
        )
    return points


def thinned_values(values: set[int], step: int) -> set[int]:
    if step <= 1:
        return values

    sorted_values = sorted(values)
    if len(sorted_values) <= 2:
        return set(sorted_values)

    keep = {sorted_values[0], sorted_values[-1]}
    keep.update(sorted_values[::step])
    return keep


def thin_points(
    points: list[dict[str, Any]],
    n_step: int,
    s_step: int,
    keep_all_actions: set[str],
) -> list[dict[str, Any]]:
    if n_step <= 1 and s_step <= 1:
        return points

    out = []
    action_order = []
    for point in points:
        if point["action"] not in action_order:
            action_order.append(point["action"])

    for action in action_order:
        action_points = [point for point in points if point["action"] == action]

        n_values = {point["n"] for point in action_points}
        keep_n = n_values if action in keep_all_actions else thinned_values(n_values, n_step)
        keep_s = thinned_values({point["s"] for point in action_points}, s_step)
        out.extend(point for point in action_points if point["n"] in keep_n and point["s"] in keep_s)
    return out


def plot_points(
    *,
    points: list[dict[str, Any]],
    out: Path,
    title: str | None,
    log_x: bool,
    log_y: bool,
    label_points: bool,
    color_by_action: bool,
    show_pareto: bool,
    pareto_only: bool,
    thin_n_step: int,
    thin_s_step: int,
    keep_all_actions: set[str],
    pk_area_per_kb: float,
    pk_min_area: float,
) -> None:
    if not points:
        raise ValueError("no points to plot")
    points = thin_points(points, thin_n_step, thin_s_step, keep_all_actions)

    x_all = [point["x_kb"] for point in points]
    y_all = [point["y_ms"] for point in points]
    front_indices = pareto_front_indices(x_all, y_all)
    if pareto_only:
        keep = set(front_indices)
        points = [point for idx, point in enumerate(points) if idx in keep]
        front_indices = list(range(len(points)))

    pk_sizes = [point["pk_size_bytes"] for point in points]
    sizes = bubble_sizes(pk_sizes, pk_area_per_kb, pk_min_area)

    fig, ax = plt.subplots(figsize=(8, 5.2), constrained_layout=True)
    actions = sorted({point["action"] for point in points})
    colors = plt.get_cmap("tab10")

    if color_by_action:
        draw_priority = {"LESS": 0, "MEDS": 1, "CSIFISH": 2, "ALTEQ": 3}
        action_plot_order = sorted(actions, key=lambda name: draw_priority.get(name, 2))
        preferred_colors = {
            "CSIFISH": colors(0),
            "ALTEQ": colors(1),
            "LESS": colors(2),
            "MEDS": colors(3),
        }
        color_by_name = {
            action: preferred_colors.get(action, colors(index % 10))
            for index, action in enumerate(actions)
        }
        for action in action_plot_order:
            indices = [idx for idx, point in enumerate(points) if point["action"] == action]
            is_background = action == "LESS"
            ax.scatter(
                [points[idx]["x_kb"] for idx in indices],
                [points[idx]["y_ms"] for idx in indices],
                s=[sizes[idx] for idx in indices],
                color=color_by_name[action],
                alpha=0.62 if is_background else 0.78,
                edgecolors="black",
                linewidths=0.4 if is_background else 0.5,
                label={"CSIFISH": "CSI-FiSh"}.get(action, action),
                zorder=1 if is_background else 3,
            )
    else:
        scatter = ax.scatter(
            [point["x_kb"] for point in points],
            [point["y_ms"] for point in points],
            s=sizes,
            c=[point["s"] for point in points],
            cmap="viridis",
            alpha=0.72,
            edgecolors="black",
            linewidths=0.45,
        )
        colorbar = fig.colorbar(scatter, ax=ax)
        colorbar.set_label("s")

    if show_pareto and not pareto_only:
        front_points = [points[idx] for idx in front_indices]
        front_points.sort(key=lambda point: point["x_kb"])
        ax.plot(
            [point["x_kb"] for point in front_points],
            [point["y_ms"] for point in front_points],
            color="#d62728",
            linewidth=1.7,
            marker="o",
            markersize=3.5,
            label="Pareto front",
        )

    if label_points:
        for point in points:
            ax.annotate(
                f"{point['action']} N={point['n']}, s={point['s']}",
                (point["x_kb"], point["y_ms"]),
                fontsize=7,
                xytext=(4, 3),
                textcoords="offset points",
            )

    if log_x:
        ax.set_xscale("log")
    if log_y:
        ax.set_yscale("log")

    impls = sorted({point["impl"] for point in points if point["impl"]})
    impl_text = f" ({', '.join(impls)})" if impls else ""
    suffix = "Pareto front" if pareto_only else "pre-signature tradeoff"
    ax.set_title(title or f"{suffix}{impl_text}")
    ax.set_xlabel("Pre-signature size (KiB)")
    ax.set_ylabel("Pre-signing mean time (ms)")
    ax.grid(True, which="both", linestyle=":", linewidth=0.6, alpha=0.55)

    legend_values = sorted(set(pk_sizes))
    if len(legend_values) > 3:
        legend_values = [legend_values[0], legend_values[len(legend_values) // 2], legend_values[-1]]
    size_handles = [
        ax.scatter([], [], s=bubble_sizes([value], pk_area_per_kb, pk_min_area)[0], color="white", edgecolors="black")
        for value in legend_values
    ]
    size_labels = [f"{value / 1024:.1f} KiB" for value in legend_values]

    if color_by_action:
        action_legend = ax.legend(title="Action", loc="best", frameon=True)
        for handle in action_legend.legend_handles:
            handle.set_sizes([90])
        ax.add_artist(action_legend)
        ax.legend(size_handles, size_labels, title="Public key", loc="lower right", frameon=True)
    else:
        size_legend = ax.legend(size_handles, size_labels, title="Public key", loc="best", frameon=True)
        if show_pareto and not pareto_only:
            ax.add_artist(size_legend)
            ax.legend(loc="upper right", frameon=True)

    out.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(out, dpi=220)
    plt.close(fig)


def plot_presign_sweep(
    *,
    sweep_csv: Path,
    keygen_csv: Path,
    out: Path,
    title: str | None,
    log_x: bool,
    log_y: bool,
    label_points: bool,
    show_pareto: bool,
    pareto_only: bool,
    thin_n_step: int,
    thin_s_step: int,
    keep_all_actions: set[str],
    pk_area_per_kb: float,
    pk_min_area: float,
) -> None:
    plot_points(
        points=load_points(sweep_csv, keygen_csv),
        out=out,
        title=title,
        log_x=log_x,
        log_y=log_y,
        label_points=label_points,
        color_by_action=False,
        show_pareto=show_pareto,
        pareto_only=pareto_only,
        thin_n_step=thin_n_step,
        thin_s_step=thin_s_step,
        keep_all_actions=keep_all_actions,
        pk_area_per_kb=pk_area_per_kb,
        pk_min_area=pk_min_area,
    )


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Plot presign sweep size/time tradeoffs.")
    parser.add_argument("sweep_csv", type=Path, nargs="+", help="One or more *_presign_sweep.csv files.")
    parser.add_argument("--keygen-csv", type=Path, default=None, help="Matching *_keygen.csv file.")
    parser.add_argument("--out", type=Path, default=None, help="Output image path, e.g. plot.png or plot.pdf.")
    parser.add_argument("--title", default=None)
    parser.add_argument("--log-x", action="store_true")
    parser.add_argument("--log-y", action="store_true")
    parser.add_argument("--label-points", action="store_true", help="Annotate every point with N and s.")
    parser.add_argument("--show-pareto", action="store_true", help="Overlay the nondominated Pareto front.")
    parser.add_argument("--pareto-only", action="store_true", help="Plot only nondominated size/time points.")
    parser.add_argument(
        "--thin-n-step",
        type=int,
        default=1,
        help="Keep every k-th N per action plus the smallest and largest N.",
    )
    parser.add_argument(
        "--thin-s-step",
        type=int,
        default=1,
        help="Keep every k-th s per action plus the smallest and largest s.",
    )
    parser.add_argument(
        "--keep-all-action",
        action="append",
        default=[],
        help="Action name to exempt from N thinning. s thinning still applies. Can be repeated.",
    )
    parser.add_argument(
        "--pk-area-per-kb",
        type=float,
        default=1.2,
        help="Marker area added per public-key KiB.",
    )
    parser.add_argument(
        "--pk-min-area",
        type=float,
        default=1.0,
        help="Baseline marker area added to every public-key bubble.",
    )
    args = parser.parse_args(argv)

    if args.keygen_csv is not None and len(args.sweep_csv) != 1:
        raise SystemExit("--keygen-csv can only be used with one sweep CSV")
    if args.thin_n_step < 1:
        raise SystemExit("--thin-n-step must be at least 1")
    if args.thin_s_step < 1:
        raise SystemExit("--thin-s-step must be at least 1")
    if args.pk_area_per_kb <= 0:
        raise SystemExit("--pk-area-per-kb must be positive")
    if args.pk_min_area < 0:
        raise SystemExit("--pk-min-area must be nonnegative")
    keep_all_actions = {action.upper() for action in args.keep_all_action}

    if len(args.sweep_csv) == 1:
        sweep_csv = args.sweep_csv[0]
        keygen_csv = args.keygen_csv or infer_keygen_csv(sweep_csv)
        out = args.out or sweep_csv.with_name(sweep_csv.name.replace("_presign_sweep.csv", "_presign_scatter.png"))
        plot_presign_sweep(
            sweep_csv=sweep_csv,
            keygen_csv=keygen_csv,
            out=out,
            title=args.title,
            log_x=args.log_x,
            log_y=args.log_y,
            label_points=args.label_points,
            show_pareto=args.show_pareto,
            pareto_only=args.pareto_only,
            thin_n_step=args.thin_n_step,
            thin_s_step=args.thin_s_step,
            keep_all_actions=keep_all_actions,
            pk_area_per_kb=args.pk_area_per_kb,
            pk_min_area=args.pk_min_area,
        )
    else:
        points = []
        for sweep_csv in args.sweep_csv:
            points.extend(load_points(sweep_csv, infer_keygen_csv(sweep_csv)))
        out = args.out or args.sweep_csv[0].with_name("all_actions_presign_scatter.png")
        plot_points(
            points=points,
            out=out,
            title=args.title or "All actions pre-signature tradeoff",
            log_x=args.log_x,
            log_y=args.log_y,
            label_points=args.label_points,
            color_by_action=True,
            show_pareto=args.show_pareto,
            pareto_only=args.pareto_only,
            thin_n_step=args.thin_n_step,
            thin_s_step=args.thin_s_step,
            keep_all_actions=keep_all_actions,
            pk_area_per_kb=args.pk_area_per_kb,
            pk_min_area=args.pk_min_area,
        )
    print(f"Wrote {out}")


if __name__ == "__main__":
    main()
