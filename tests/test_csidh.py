import unittest

from AdaptorSignature.signature_types import Parameters
from tests.harness import (
    ActionAxiomTests,
    ActionFixture,
    AdaptorSignatureTests,
    BaseSignatureTests,
    GroupAxiomTests,
)

try:
    from GroupActions.CSIDH import CSIDHAction, CSIDHGroup, cs
except ModuleNotFoundError as exc:
    CSIDH_IMPORT_ERROR = exc
    CSIDHAction = None
    CSIDHGroup = None
    cs = None
else:
    CSIDH_IMPORT_ERROR = None


@unittest.skipIf(CSIDH_IMPORT_ERROR is not None, "CSIDH native module is not built")
class TestCSIDHNativeViews(unittest.TestCase):
    def test_scalar_view_round_trip_and_action(self):
        order = cs.CLASS_GROUP_ORDER
        scalar = cs.CSIFiShElement(order + 5)

        self.assertEqual(int(scalar), 5)
        self.assertEqual(cs.CSIFiShElement.from_bytes(scalar.to_bytes()), scalar)

        vector = scalar.to_csidh()
        self.assertEqual(cs.CSIFiShElement.from_csidh(vector), scalar)
        self.assertEqual(cs.act(scalar, cs.base_curve()), cs.act(vector, cs.base_curve()))


@unittest.skipIf(CSIDH_IMPORT_ERROR is not None, "CSIDH native module is not built")
class TestCSIDHStructured(
    GroupAxiomTests,
    ActionAxiomTests,
    BaseSignatureTests,
    AdaptorSignatureTests,
    ActionFixture,
    unittest.TestCase,
):
    group_trials = 4
    action_trials = 2
    rejection_attempts = 3

    @classmethod
    def make_parameters(cls):
        group = CSIDHGroup()
        action = CSIDHAction(group)
        return Parameters(n=4, action=action, G=group, R=2)


if __name__ == "__main__":
    unittest.main()
