from __future__ import annotations

import importlib.machinery
import importlib.util
import sys
from pathlib import Path


def load_native_module(module_name: str, module_dir: Path, build_hint: str):
    module_dir = Path(module_dir)
    if module_name in sys.modules:
        return sys.modules[module_name]

    for suffix in importlib.machinery.EXTENSION_SUFFIXES:
        candidate = module_dir / f"{module_name}{suffix}"
        if not candidate.exists():
            continue

        spec = importlib.util.spec_from_file_location(module_name, candidate)
        if spec is None or spec.loader is None:
            break
        module = importlib.util.module_from_spec(spec)
        sys.modules[module_name] = module
        try:
            spec.loader.exec_module(module)
        except Exception:
            sys.modules.pop(module_name, None)
            raise
        return module

    raise ModuleNotFoundError(
        f"{module_name} native module is not built. Run `{build_hint}` first."
    )
