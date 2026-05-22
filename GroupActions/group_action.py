from __future__ import annotations

from abc import ABC, abstractmethod
from typing import Callable, Generic, Hashable, Optional, TypeVar

from .group import Group
from .action_axiom_result import ActionAxiomCheckResult

G = TypeVar("G")
X = TypeVar("X")


class GroupAction(ABC, Generic[G, X]):
    """
    Abstract interface for a left action of a group G on a set X.

    Axioms:
      act(e, x) == x
      act(op(g, h), x) == act(g, act(h, x))

    No commutativity is assumed.
    """

    @abstractmethod
    def group(self) -> Group[G]:
        raise NotImplementedError

    @abstractmethod
    def act(self, g: G, x: X) -> X:
        raise NotImplementedError
    
    @abstractmethod
    def basepoint(self) -> X:
        """
        Return a distinguished element x0 in X such that the action has a single orbit:
        Orbit(x0) = X.
        """
        raise NotImplementedError

    def serialize(self, x: X) -> bytes:
        """
        Return a canonical byte representation for elements of the acted-on set X.

        Concrete actions should override this when X has a native encoding. The
        fallback is deterministic for common Python values and is mainly for
        small test actions.
        """
        if isinstance(x, bytes):
            return x
        if isinstance(x, bytearray):
            return bytes(x)
        if isinstance(x, int):
            return str(x).encode("ascii")

        to_bytes = getattr(x, "to_bytes", None)
        if callable(to_bytes):
            data = to_bytes()
            if isinstance(data, bytes):
                return data

        return repr(x).encode("utf-8")

    # --- Convenience ---

    def act_inv(self, g: G, x: X) -> X:
        return self.act(self.group().inv(g), x)

    # --- Stabilizer-related hook ---

    def stabilizer_invariant(self, x: X) -> Hashable:
        try:
            hash(x)
            return x  # type: ignore
        except Exception:
            return repr(x)

    # --- Axiom checking ---

    def check_action_axioms(
        self,
        x_sampler: Callable[[], X],
        trials: int = 100,
    ) -> ActionAxiomCheckResult:

        grp = self.group()
        e = grp.identity()

        identity_failures = 0
        compatibility_failures = 0
        first_failure: Optional[str] = None

        for _ in range(trials):
            x = x_sampler()

            # Identity
            if self.act(e, x) != x:
                identity_failures += 1
                if first_failure is None:
                    first_failure = "Identity axiom failed."

            # Compatibility
            g = grp.sample()
            h = grp.sample()

            lhs = self.act(grp.op(g, h), x)
            rhs = self.act(g, self.act(h, x))

            if lhs != rhs:
                compatibility_failures += 1
                if first_failure is None:
                    first_failure = "Compatibility axiom failed."

        ok = identity_failures == 0 and compatibility_failures == 0

        return ActionAxiomCheckResult(
            ok=ok,
            trials=trials,
            identity_failures=identity_failures,
            compatibility_failures=compatibility_failures,
            first_failure=first_failure,
        )
