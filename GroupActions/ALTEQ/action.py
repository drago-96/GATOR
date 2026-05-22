from __future__ import annotations

from GroupActions.group import Group
from GroupActions.group_action import GroupAction

from .native import alteq


class ALTEQAction(GroupAction):
    """ALTEQ group action on alternating trilinear forms."""

    def __init__(self, group: Group, basepoint=None):
        self._group = group
        self._basepoint = basepoint if basepoint is not None else alteq.sample_base_element()

    def group(self) -> Group:
        return self._group

    def act(self, g, x):
        return alteq.act(g, x)

    def serialize(self, x) -> bytes:
        if not isinstance(x, alteq.SetElement):
            raise TypeError("ALTEQ action elements must be SetElement values")
        return x.serialize()

    def basepoint(self):
        return self._basepoint
