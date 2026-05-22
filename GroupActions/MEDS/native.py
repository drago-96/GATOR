from __future__ import annotations

from pathlib import Path

from GroupActions.native_loader import load_native_module


def load_meds_py():
    return load_native_module(
        "meds_action_py",
        Path(__file__).resolve().parent / "ref",
        "make build-meds",
    )


meds_py = load_meds_py()
meds = meds_py
