from __future__ import annotations

from GroupActions.group import Group
from GroupActions.group_action import GroupAction

from .native import meds


class MEDSAction(GroupAction):
    """MEDS group action on systematizable matrix-code elements."""

    def __init__(self, group: Group, basepoint=None):
        self._group = group
        self._basepoint = basepoint if basepoint is not None else meds.sample_base_element()

    def group(self) -> Group:
        return self._group

    def act(self, g, x):
        return meds.act(g, x)

    def serialize(self, x) -> bytes:
        if not isinstance(x, meds.SetElement):
            raise TypeError("MEDS action elements must be SetElement values")
        return x.serialize()

    def basepoint(self):
        return self._basepoint
