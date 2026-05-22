from __future__ import annotations

from typing import Any, Sequence

from GroupActions.group import Group

from .native import alteq


class ALTEQGroup(Group):
    """ALTEQ matrix group exposed through the native ALTEQ backend."""

    def sample(self):
        return alteq.sample_group_element()

    def op(self, g1, g2):
        return alteq.compose(g1, g2)

    def inv(self, g):
        return g.inverse()

    def identity(self):
        return alteq.GroupElement()

    def generators(self) -> Sequence:
        return []

    def element_from_16_bytes(self, seed16: bytes):
        if not isinstance(seed16, (bytes, bytearray)) or len(seed16) != 16:
            raise ValueError("seed16 must be exactly 16 bytes")
        return alteq.seed_to_group_element(bytes(seed16))

    def eq(self, g1, g2) -> bool:
        return self.serialize(g1) == self.serialize(g2)

    def hash_element(self, g) -> int:
        return hash(self.serialize(g))

    def is_member(self, g: Any) -> bool:
        return isinstance(g, alteq.GroupElement)

    def serialize(self, g) -> bytes:
        if not self.is_member(g):
            raise TypeError("ALTEQ group elements must be GroupElement values")
        return g.serialize()

    def deserialize(self, data: bytes):
        return alteq.GroupElement.deserialize(data)
