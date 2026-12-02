from __future__ import annotations

import argparse
import csv
import re
from pathlib import Path
from typing import Any

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()


SIZE_FIELDS = (
    ("secret_key_size_bytes_mean", "sk"),
    ("public_key_size_bytes_mean", "pk"),
    ("presignature_size_bytes_mean", "pSig"),
    ("signature_size_bytes_mean", "Sig"),
)
TIME_FIELDS = (
    ("keygen_time_mean_seconds", "KeyGen"),
    ("presign_time_mean_seconds", "pSign"),
    ("preverify_time_mean_seconds", "pVer"),
    ("adapt_time_mean_seconds", "Adapt"),
    ("extract_time_mean_seconds", "Ext"),
    ("sign_time_mean_seconds", "Sign"),
    ("verify_time_mean_seconds", "Ver"),
)
# pSign overhead over Sign, in percent.
OVERHEAD_FIELD = "Ovh"


def read_csv(path: Path) -> list[dict[str, str]]:
    with path.open(newline="") as handle:
        return list(csv.DictReader(handle))


def write_csv(path: Path, rows: list[dict[str, str]]) -> None:
    if not rows:
        raise RuntimeError(f"no rows to write to {path}")
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)


def compact_number(value: float, digits: int) -> str:
    if value == 0:
        return "0"
    abs_value = abs(value)
    if abs_value >= 100:
        decimals = 0
    elif abs_value >= 10:
        decimals = 1
    elif abs_value >= 1:
        decimals = 2
    else:
        decimals = digits
    text = f"{value:.{decimals}f}"
    if "." in text:
        text = text.rstrip("0").rstrip(".")
    return text


def format_size(size_bytes: float, digits: int) -> str:
    return compact_number(size_bytes / 1024, digits)


def format_time(seconds: float, digits: int) -> str:
    return compact_number(seconds * 1000, digits)


def format_standard_rows(rows: list[dict[str, str]], digits: int) -> list[dict[str, str]]:
    out = []
    for row in sorted(rows, key=lambda item: int(float(item["s"]))):
        formatted = {
            "s": str(int(float(row["s"]))),
            "N": str(int(float(row["n"]))),
            "R": str(int(float(row["R"]))),
        }
        for source, target in SIZE_FIELDS:
            formatted[target] = format_size(float(row[source]), digits)
        for source, target in TIME_FIELDS:
            formatted[target] = format_time(float(row[source]), digits)
        # Relative pre-signing overhead over signing of the base scheme, in percent,
        # computed from the unrounded means.
        presign = float(row["presign_time_mean_seconds"])
        sign = float(row["sign_time_mean_seconds"])
        formatted[OVERHEAD_FIELD] = f"{100 * (presign / sign - 1):.1f}"
        out.append(formatted)
    return out


def infer_action_name(path: Path, rows: list[dict[str, str]]) -> str:
    if rows and rows[0].get("action"):
        return rows[0]["action"]
    match = re.match(r"(.+?)_standard_full\\.csv$", path.name)
    return match.group(1) if match else path.stem


def macro_name(action_name: str) -> str:
    cleaned = re.sub(r"[^A-Za-z0-9]+", "", action_name)
    return f"{cleaned}StandardFullTable"


def write_latex_table(path: Path, *, action_name: str, table_csv: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    macro = macro_name(action_name)
    columns = (
        ["s", "N", "R"]
        + [target for _, target in SIZE_FIELDS]
        + [target for _, target in TIME_FIELDS]
        + [OVERHEAD_FIELD]
    )
    column_styles = [
        "  columns/s/.style={column name={$s$}, column type={c}},",
        "  columns/N/.style={column name={$N$}, column type={c}},",
        "  columns/R/.style={column name={$r$}, column type={c|}},",
        "  columns/sk/.style={column name={sk}, column type={c}},",
        "  columns/pk/.style={column name={pk}, column type={c}},",
        "  columns/pSig/.style={column name={pSig}, column type={c}},",
        "  columns/Sig/.style={column name={Sig}, column type={c|}},",
        "  columns/KeyGen/.style={column name={KGen}, column type={c}},",
        "  columns/pSign/.style={column name={pSign}, column type={c}},",
        "  columns/pVer/.style={column name={pVer}, column type={c}},",
        "  columns/Adapt/.style={column name={Adapt}, column type={c}},",
        "  columns/Ext/.style={column name={Ext}, column type={c}},",
        "  columns/Sign/.style={column name={Sign}, column type={c}},",
        "  columns/Ver/.style={column name={Ver}, column type={c}},",
        "  columns/Ovh/.style={column name={Ovh.}, column type={|c}},",
    ]
    path.write_text(
        "\n".join(
            [
                "% Requires \\usepackage{booktabs,pgfplotstable}.",
                f"\\pgfplotstableread[col sep=comma]{{{table_csv.as_posix()}}}\\{macro}",
                "\\pgfplotstabletypeset[",
                "  string type,",
                "  every head row/.style={before row=\\toprule, after row=\\midrule},",
                "  every last row/.style={after row=\\bottomrule},",
                f"  columns={{{','.join(columns)}}},",
                *column_styles,
                f"]\\{macro}",
                "",
                "% Sizes are in KiB; times are in ms; Ovh. is the pSign overhead over Sign in %.",
                f"% {action_name}: formatted from {table_csv.with_name(action_name + '_standard_full.csv').name}.",
            ]
        )
        + "\n"
    )


def format_file(path: Path, out_dir: Path | None, digits: int) -> tuple[Path, Path]:
    rows = read_csv(path)
    if not rows:
        raise RuntimeError(f"{path} has no rows")
    action_name = infer_action_name(path, rows)
    target_dir = path.parent if out_dir is None else out_dir
    table_csv = target_dir / f"{action_name}_standard_table.csv"
    table_tex = target_dir / f"{action_name}_standard_table.tex"
    formatted = format_standard_rows(rows, digits)
    write_csv(table_csv, formatted)
    write_latex_table(table_tex, action_name=action_name, table_csv=table_csv)
    return table_csv, table_tex


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Format standard full benchmark CSVs for LaTeX tables.")
    parser.add_argument("csv", type=Path, nargs="+", help="One or more *_standard_full.csv files.")
    parser.add_argument("--out-dir", type=Path, default=None)
    parser.add_argument("--digits", type=int, default=3)
    args = parser.parse_args(argv)

    if args.digits <= 0:
        raise SystemExit("--digits must be positive")

    for path in args.csv:
        table_csv, table_tex = format_file(path, args.out_dir, args.digits)
        print(f"Wrote {table_csv}")
        print(f"Wrote {table_tex}")


if __name__ == "__main__":
    main()
