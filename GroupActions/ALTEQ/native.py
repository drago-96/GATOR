from __future__ import annotations

from pathlib import Path

from GroupActions.native_loader import load_native_module


def load_alteq_py():
    return load_native_module(
        "alteq_action_py",
        Path(__file__).resolve().parent / "implementation",
        "make build-alteq",
    )


alteq_py = load_alteq_py()
alteq = alteq_py
