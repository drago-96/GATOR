from __future__ import annotations

from GroupActions.group import Group
from GroupActions.group_action import GroupAction

from .native import less


class LESSAction(GroupAction):
    """LESS monomial group action on linear codes represented by RREF matrices."""

    def __init__(self, group: Group, basepoint=None):
        self._group = group
        self._basepoint = basepoint if basepoint is not None else less.sample_base_element()

    def group(self) -> Group:
        return self._group

    def act(self, g, x):
        return less.act(g, x)

    def serialize(self, x) -> bytes:
        if not isinstance(x, less.SetElement):
            raise TypeError("LESS action elements must be SetElement values")
        return x.serialize()

    def serialize_public_key_element(self, x) -> bytes:
        if not isinstance(x, less.SetElement):
            raise TypeError("LESS action elements must be SetElement values")
        return x.serialize_compressed()

    def basepoint(self):
        return self._basepoint
