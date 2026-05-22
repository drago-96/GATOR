from __future__ import annotations

from GroupActions.group import Group
from GroupActions.group_action import GroupAction

from .native import cs


class CSIDHAction(GroupAction):
    """CSIDH class-group action on Montgomery curves."""

    def __init__(self, group: Group):
        self._group = group

    def group(self) -> Group:
        return self._group

    def act(self, g, x):
        return cs.act(g, x)

    def serialize(self, x) -> bytes:
        return x.to_bytes()

    def basepoint(self):
        return cs.base_curve()


class CSIFiShAction(GroupAction):
    """CSI-FiSH scalar class-group action on Montgomery curves."""

    def __init__(self, group: Group):
        self._group = group

    def group(self) -> Group:
        return self._group

    def act(self, g, x):
        return cs.act(g, x)

    def serialize(self, x) -> bytes:
        return x.to_bytes()

    def basepoint(self):
        return cs.base_curve()

