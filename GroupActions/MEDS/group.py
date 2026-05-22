from __future__ import annotations

from typing import Any, Sequence

from GroupActions.group import Group

from .native import meds


def _identity_matrix(size: int) -> list[int]:
    return [1 if row == col else 0 for row in range(size) for col in range(size)]


class MEDSGroup(Group):
    """MEDS matrix-pair action group exposed through the native MEDS backend."""

    def sample(self):
        return meds.sample_group_element()

    def op(self, g1, g2):
        return meds.compose(g1, g2)

    def inv(self, g):
        return g.inverse()

    def identity(self):
        return meds.GroupElement.from_lists(
            _identity_matrix(meds.MEDS_m),
            _identity_matrix(meds.MEDS_n),
        )

    def generators(self) -> Sequence:
        return []

    def element_from_16_bytes(self, seed16: bytes):
        if not isinstance(seed16, (bytes, bytearray)) or len(seed16) != 16:
            raise ValueError("seed16 must be exactly 16 bytes")
        return meds.seed_to_group_element(bytes(seed16))

    def eq(self, g1, g2) -> bool:
        return self.serialize(g1) == self.serialize(g2)

    def hash_element(self, g) -> int:
        return hash(self.serialize(g))

    def is_member(self, g: Any) -> bool:
        return isinstance(g, meds.GroupElement)

    def serialize(self, g) -> bytes:
        if not self.is_member(g):
            raise TypeError("MEDS group elements must be GroupElement values")
        return g.serialize()

    def deserialize(self, data: bytes):
        return meds.GroupElement.deserialize(data)
