from __future__ import annotations

from abc import ABC, abstractmethod
from typing import Any, Generic, TypeVar, Sequence

G = TypeVar("G")  # group element type


class Group(ABC, Generic[G]):
    """
    Abstract interface for a finite group.

    Axioms:
      - Associativity
      - Identity
      - Inverses

    The operation is NOT required to be commutative.
    """

    # --- Required core operations ---

    @abstractmethod
    def sample(self) -> G:
        """Sample (intended) uniformly from the finite group."""
        raise NotImplementedError

    @abstractmethod
    def op(self, g1: G, g2: G) -> G:
        raise NotImplementedError

    @abstractmethod
    def inv(self, g: G) -> G:
        raise NotImplementedError

    @abstractmethod
    def identity(self) -> G:
        raise NotImplementedError
    
    @abstractmethod
    def generators(self) -> Sequence[G]:
    
        """Return a (finite) generating set for the group."""
        raise NotImplementedError

    @abstractmethod
    def element_from_16_bytes(self, seed16: bytes) -> G:
        """
        Deterministically map a 16-byte input to a group element.
        Implementations should aim for close-to-uniform output over the group.
        """
        raise NotImplementedError
    
    # --- Equality / hashing ---

    def eq(self, g1: G, g2: G) -> bool:
        return g1 == g2

    def hash_element(self, g: G) -> int:
        return hash(g)

    # --- Derived operations ---

    def pow(self, g: G, n: int) -> G:
        if n == 0:
            return self.identity()
        if n < 0:
            g = self.inv(g)
            n = -n

        result = self.identity()
        base = g

        while n > 0:
            if n & 1:
                result = self.op(result, base)
            base = self.op(base, base)
            n >>= 1

        return result

    def is_member(self, g: Any) -> bool:
        return True

    # --- Optional serialization ---

    def serialize(self, g: G) -> bytes:
        raise NotImplementedError

    def deserialize(self, data: bytes) -> G:
        raise NotImplementedError
