from __future__ import annotations

import random
from typing import Iterable

from .native import cs


B_SECRET = 4
B_SHARE = 2


def sample_bounded_element(bound: int = B_SHARE):
    exponents = [
        random.randint(-bound, bound)
        for _ in range(cs.GROUP_ELEMENT_NUM_EXPONENTS)
    ]
    return cs.GroupElement.from_list(exponents)


def zero_element():
    return cs.GroupElement.from_list([0] * cs.GROUP_ELEMENT_NUM_EXPONENTS)


def element_from_bytes(data: bytes, bound: int = B_SHARE):
    if not isinstance(data, (bytes, bytearray)):
        raise TypeError("data must be bytes")

    base = 2 * bound + 1
    x = int.from_bytes(data, "big")
    exponents = []

    for _ in range(cs.GROUP_ELEMENT_NUM_EXPONENTS):
        digit = x % base
        x //= base
        exponents.append(digit - bound)

    return cs.GroupElement.from_list(exponents)


def group_element_to_bytes(g) -> bytes:
    return bytes((e + 128) & 0xff for e in g.to_list())


def group_element_from_bytes(data: bytes):
    return cs.GroupElement.from_list([b - 128 for b in data])


def curve_to_bytes(curve) -> bytes:
    return curve.to_bytes()


def copy_group_element(g):
    if g is None:
        return None
    return cs.GroupElement.from_list(g.to_list())


def group_element_repr_values(g) -> tuple[int, ...]:
    return tuple(g.to_list())


def curves_to_bytes(curves: Iterable) -> bytes:
    return b"".join(curve.to_bytes() for curve in curves)
