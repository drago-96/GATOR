from __future__ import annotations

from pathlib import Path

from GroupActions.native_loader import load_native_module


def load_less_py():
    return load_native_module(
        "less_action_py",
        Path(__file__).resolve().parent / "implementation",
        "make build-less",
    )


less_py = load_less_py()
less = less_py
