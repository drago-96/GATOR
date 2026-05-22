from __future__ import annotations

import sys

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()

from bench import PerformanceMeter


def _without_impl_arg(argv: list[str]) -> list[str]:
    out: list[str] = []
    skip_next = False
    for arg in argv:
        if skip_next:
            skip_next = False
            continue
        if arg == "--impl":
            skip_next = True
            continue
        if arg.startswith("--impl="):
            continue
        out.append(arg)
    return out


def main(argv: list[str] | None = None) -> None:
    args = _without_impl_arg(sys.argv[1:] if argv is None else argv)
    PerformanceMeter.main(["--impl", "native", *args])


if __name__ == "__main__":
    main()
