from GroupActions.group_action import GroupAction
from GroupActions.group import Group
from .group import DEFAULT_ZPSTAR_PRIME, ZpStarGroup
from .helpers import factorint

class ZpStarAction(GroupAction[int, int]):
    """
    Exponentiation action:

        g · x = x^g mod p

    where:
        g ∈ (Z/(p-1)Z)^*
        x ∈ Z_p^*
    """

    def __init__(self, p: int | Group[int] | None = None, group: Group[int] | None = None):
        if group is None and p is not None and not isinstance(p, int):
            group = p
            p = getattr(group, "p", DEFAULT_ZPSTAR_PRIME)
        elif p is None:
            p = getattr(group, "p", DEFAULT_ZPSTAR_PRIME)
        if group is None:
            group = ZpStarGroup(p)

        self.p = p
        self._group = group

    def group(self) -> Group[int]:
        return self._group

    def act(self, g: int, x: int) -> int:
        if x % self.p == 0:
            raise ValueError("x must lie in Z_p^* (nonzero mod p).")
        return pow(x, g, self.p)

    def serialize(self, x: int) -> bytes:
        if not isinstance(x, int):
            raise TypeError("ZpStar action elements must be integers")
        width = max(1, (self.p.bit_length() + 7) // 8)
        return (x % self.p).to_bytes(width, "big", signed=False)
    

    def basepoint(self) -> int:
        """
        Returns a nontrivial basepoint whose orbit under exponentiation by (Z/(p-1)Z)^*
        is the set of primitive roots mod p (a single orbit under this action).
        """
        p = self.p
        n = p - 1

        primes = list(factorint(n).keys())

        # Find a primitive root mod p (generator of Z_p^*)
        for g in range(2, p):
            ok = True
            for q in primes:
                if pow(g, n // q, p) == 1:
                    ok = False
                    break
            if ok:
                return g

        raise RuntimeError(f"Failed to find a primitive root modulo p={p}.")
