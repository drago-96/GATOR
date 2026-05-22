from __future__ import annotations

from pathlib import Path

from GroupActions.native_loader import load_native_module


def load_csidh_py():
    return load_native_module(
        "csidh_py",
        Path(__file__).resolve().parent / "implementation",
        "make build-csidh",
    )


cs = load_csidh_py()
