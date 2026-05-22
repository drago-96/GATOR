from dataclasses import dataclass
from typing import Optional


@dataclass(frozen=True)
class ActionAxiomCheckResult:
    ok: bool
    trials: int
    identity_failures: int
    compatibility_failures: int
    first_failure: Optional[str] = None
