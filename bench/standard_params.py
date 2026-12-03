from __future__ import annotations

import argparse
import csv
import json
import math
from pathlib import Path

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()

import AS


ACTION_NAMES = ("csifish", "less", "meds", "alteq")
S_VALUES = (1, 2, 4, 8, 16, 32, 64)
CSIFISH_EXTENDED_S_VALUES = (128, 256, 512, 1024)


def read_sweep_csv(path: Path) -> list[dict[str, float | int | str]]:
    rows: list[dict[str, float | int | str]] = []
    with path.open(newline="") as handle:
        for row in csv.DictReader(handle):
            rows.append(
                {
                    "action": row["action"],
                    "s": int(float(row["s"])),
                    "n": int(float(row["n"])),
                    "r": int(float(row["R"])),
                    "size": float(row["presignature_size_bytes_mean"]),
                    "time": float(row["presign_time_mean_seconds"]),
                }
            )
    return rows


def balanced_log_choice(rows: list[dict[str, float | int | str]]) -> dict[int, dict[str, float | int]]:
    out: dict[int, dict[str, float | int]] = {}
    for s in sorted({int(row["s"]) for row in rows}):
        candidates = [row for row in rows if int(row["s"]) == s]
        min_size = min(math.log(float(row["size"])) for row in candidates)
        max_size = max(math.log(float(row["size"])) for row in candidates)
        min_time = min(math.log(float(row["time"])) for row in candidates)
        max_time = max(math.log(float(row["time"])) for row in candidates)

        def score(row: dict[str, float | int | str]) -> float:
            size_span = max_size - min_size
            time_span = max_time - min_time
            size_score = 0.0 if size_span == 0 else (math.log(float(row["size"])) - min_size) / size_span
            time_score = 0.0 if time_span == 0 else (math.log(float(row["time"])) - min_time) / time_span
            return size_score + time_score

        best = min(candidates, key=lambda row: (score(row), float(row["size"])))
        out[s] = {
            "n": int(best["n"]),
            "r": int(best["r"]),
            "size_kb": float(best["size"]) / 1024,
            "time_s": float(best["time"]),
            "score": score(best),
        }
    return out


def build_standard_config(out_dir: Path, impl: str) -> dict[str, object]:
    actions: dict[str, dict[str, dict[str, int]]] = {}
    for action in ACTION_NAMES:
        path = out_dir / f"{action}_{impl}_presign_sweep.csv"
        choices = balanced_log_choice(read_sweep_csv(path))
        actions[action] = {
            str(s): {"n": int(choices[s]["n"])}
            for s in S_VALUES
        }
    for s in CSIFISH_EXTENDED_S_VALUES:
        actions["csifish"][str(s)] = {"n": 2}
    return {
        "metadata": {
            "heuristic": "balanced-log",
            "description": (
                "For each action and s, normalize log(presignature size) and "
                "log(pSign time) to [0,1], then minimize their sum. "
                "CSI-FiSh uses N=2 for extra s values beyond the measured sweep."
            ),
            "security_bits": 128,
            "source": str(out_dir),
            "impl": impl,
        },
        "actions": actions,
    }


def write_standard_config(path: Path, config: dict[str, object]) -> None:
    path.write_text(json.dumps(config, indent=2) + "\n")


def print_standard_table(out_dir: Path, impl: str) -> None:
    current = AS.load_standard_parameter_config()
    for action in ACTION_NAMES:
        path = out_dir / f"{action}_{impl}_presign_sweep.csv"
        choices = balanced_log_choice(read_sweep_csv(path))
        print(f"\n{action}:")
        print(" s      file standard      generated balanced-log")
        s_values = AS.standard_s_values(action)
        for s in s_values:
            standard_n = int(current["actions"][action][str(s)]["n"])
            standard_r = AS.security_rounds(standard_n, s)
            if s in choices:
                candidate = choices[s]
                candidate_text = (
                    f"N={candidate['n']:<5} R={candidate['r']:<3}  "
                    f"{candidate['size_kb']:7.2f} KiB  {candidate['time_s']:7.3f} s"
                )
            else:
                candidate_text = "manual extension"
            print(f"{s:4}    N={standard_n:<5} R={standard_r:<3}  {candidate_text}")


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Show/editable standard parameter choices.")
    parser.add_argument("--impl", choices=AS.IMPL_TYPES, default="native")
    parser.add_argument("--out-dir", type=Path, default=Path("benchmark_data"))
    parser.add_argument("--json", action="store_true", help="Print generated balanced-log JSON.")
    parser.add_argument(
        "--write",
        action="store_true",
        help=f"Write generated balanced-log JSON to {AS.STANDARD_PARAMS_PATH.name}.",
    )
    args = parser.parse_args(argv)
    config = build_standard_config(args.out_dir, args.impl)
    if args.json:
        print(json.dumps(config, indent=2))
    elif args.write:
        write_standard_config(AS.STANDARD_PARAMS_PATH, config)
        AS.load_standard_parameter_config.cache_clear()
        print(f"Wrote {AS.STANDARD_PARAMS_PATH}")
        print_standard_table(args.out_dir, args.impl)
    else:
        print_standard_table(args.out_dir, args.impl)


if __name__ == "__main__":
    main()
