from __future__ import annotations

import importlib
import sys
from collections.abc import Sequence

from bench._bootstrap import ensure_repo_root_on_path


COMMANDS = {
    "performance-meter": "bench.PerformanceMeter",
    "perf": "bench.PerformanceMeter",
    "do-benchmark": "bench.do_benchmark",
    "benchmark": "bench.do_benchmark",
    "params-search": "bench.params_search",
    "params": "bench.params_search",
    "standard-params": "bench.standard_params",
    "standards": "bench.standard_params",
    "standard-benchmark": "bench.standard_benchmark",
    "standard-full": "bench.standard_benchmark",
    "format-standard-tables": "bench.format_standard_tables",
    "plot-presign-sweep": "bench.plot_presign_sweep",
    "plot": "bench.plot_presign_sweep",
}


def print_help() -> None:
    commands = "\n".join(f"  {name}" for name in sorted(COMMANDS))
    print(
        "Usage: python3 benchmark.py <command> [args...]\n\n"
        "Commands:\n"
        f"{commands}\n\n"
        "Examples:\n"
        "  python3 benchmark.py performance-meter --action alteq --impl native\n"
        "  python3 benchmark.py do-benchmark --action all --impl native\n"
        "  python3 benchmark.py params-search --action meds --impl native\n"
        "  python3 benchmark.py standard-params --impl native\n"
        "  python3 benchmark.py standard-benchmark --impl native\n"
        "  python3 benchmark.py format-standard-tables benchmark_data/meds_standard_full.csv\n"
        "  python3 benchmark.py plot-presign-sweep benchmark_data/meds_native_presign_sweep.csv --log-x --log-y\n"
    )


def main(argv: Sequence[str] | None = None) -> None:
    ensure_repo_root_on_path()
    args = list(sys.argv[1:] if argv is None else argv)
    if not args or args[0] in {"-h", "--help", "help"}:
        print_help()
        return

    command = args.pop(0)
    module_name = COMMANDS.get(command)
    if module_name is None:
        valid = ", ".join(sorted(COMMANDS))
        raise SystemExit(f"unknown benchmark command {command!r}; expected one of: {valid}")

    module = importlib.import_module(module_name)
    module.main(args)


if __name__ == "__main__":
    main()
