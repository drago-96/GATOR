from __future__ import annotations

import hashlib
from typing import Any, Sequence

from GroupActions.group import Group

from .helpers import B_SHARE, element_from_bytes, group_element_repr_values, sample_bounded_element, zero_element
from .native import cs


class CSIDHGroup(Group):
    """
    Class-group action element interface for the CSI-FiSh CSIDH backend.

    Group elements are `csidh_py.GroupElement` values. The operation is
    composition of class-group elements, and the inverse is the class-group
    inverse.
    """

    def __init__(self, sample_bound: int = B_SHARE, element_bound: int = B_SHARE):
        self.sample_bound = sample_bound
        self.element_bound = element_bound

    def sample(self):
        return sample_bounded_element(self.sample_bound)

    def op(self, g1, g2):
        return g1.compose(g2)

    def inv(self, g):
        return g.inverse()

    def identity(self):
        return zero_element()

    def generators(self) -> Sequence:
        return []

    def element_from_16_bytes(self, seed16: bytes):
        if not isinstance(seed16, (bytes, bytearray)) or len(seed16) != 16:
            raise ValueError("seed16 must be exactly 16 bytes")
        return element_from_bytes(seed16, self.element_bound)

    def eq(self, g1, g2) -> bool:
        return g1 == g2

    def hash_element(self, g) -> int:
        return hash(group_element_repr_values(g))

    def is_member(self, g: Any) -> bool:
        return isinstance(g, cs.GroupElement)

    def serialize(self, g) -> bytes:
        return bytes((e + 128) & 0xff for e in g.to_list())

    def deserialize(self, data: bytes):
        return cs.GroupElement.from_list([b - 128 for b in data])


class CSIFiShGroup(Group):
    """
    Cyclic class-group interface using the CSI-FiSH scalar representation.

    Elements are `csidh_py.CSIFiShElement` values, representing integers in
    Z/N where N is the class number. Composition is addition modulo N.
    """

    def sample(self):
        return cs.sample_csifish_element()

    def op(self, g1, g2):
        return g1.compose(g2)

    def inv(self, g):
        return g.inverse()

    def identity(self):
        return cs.CSIFiShElement(0)

    def generators(self) -> Sequence:
        return [cs.CSIFiShElement(1)]

    def element_from_16_bytes(self, seed16: bytes):
        if not isinstance(seed16, (bytes, bytearray)) or len(seed16) != 16:
            raise ValueError("seed16 must be exactly 16 bytes")

        order = cs.CLASS_GROUP_ORDER
        width = cs.SCALAR_NUM_BYTES
        excess_bits = 8 * width - order.bit_length()
        counter = 0
        while True:
            digest = b""
            while len(digest) < width:
                digest += hashlib.sha256(
                    bytes(seed16) + counter.to_bytes(4, "big")
                ).digest()
                counter += 1

            x = int.from_bytes(digest[:width], "big")
            if excess_bits:
                x &= (1 << order.bit_length()) - 1
            if x < order:
                return cs.CSIFiShElement(x)

    def eq(self, g1, g2) -> bool:
        return g1 == g2

    def hash_element(self, g) -> int:
        return hash(int(g))

    def is_member(self, g: Any) -> bool:
        return isinstance(g, cs.CSIFiShElement)

    def serialize(self, g) -> bytes:
        if not self.is_member(g):
            raise TypeError("CSI-FiSH group elements must be CSIFiShElement values")
        return g.to_bytes()

    def deserialize(self, data: bytes):
        return cs.CSIFiShElement.from_bytes(data)
