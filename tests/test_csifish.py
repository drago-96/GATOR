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
    from GroupActions.CSIDH import CSIFiShAction, CSIFiShGroup, cs
except ModuleNotFoundError as exc:
    CSIFISH_IMPORT_ERROR = exc
    CSIFiShAction = None
    CSIFiShGroup = None
    cs = None
else:
    CSIFISH_IMPORT_ERROR = None


@unittest.skipIf(CSIFISH_IMPORT_ERROR is not None, "CSIDH native module is not built")
class TestCSIFiShNativeViews(unittest.TestCase):
    def test_group_operations_are_mod_class_number(self):
        group = CSIFiShGroup()
        order = cs.CLASS_GROUP_ORDER
        g = cs.CSIFiShElement(order + 9)
        h = cs.CSIFiShElement(5)

        self.assertEqual(int(g), 9)
        self.assertEqual(int(group.op(g, h)), 14)
        self.assertEqual(group.op(g, group.inv(g)), group.identity())
        self.assertEqual(group.deserialize(group.serialize(g)), g)

    def test_seed_mapping_is_deterministic(self):
        group = CSIFiShGroup()
        seed = b"\x42" * 16
        g1 = group.element_from_16_bytes(seed)
        g2 = group.element_from_16_bytes(seed)

        self.assertEqual(g1, g2)
        self.assertTrue(group.is_member(g1))

    def test_action_agrees_with_csidh_reduction(self):
        action = CSIFiShAction(CSIFiShGroup())
        scalar = cs.CSIFiShElement(12345)
        vector = scalar.to_csidh()
        basepoint = action.basepoint()

        self.assertEqual(action.act(scalar, basepoint), cs.act(vector, basepoint))


@unittest.skipIf(CSIFISH_IMPORT_ERROR is not None, "CSIDH native module is not built")
class TestCSIFiShStructured(
    GroupAxiomTests,
    ActionAxiomTests,
    BaseSignatureTests,
    AdaptorSignatureTests,
    ActionFixture,
    unittest.TestCase,
):
    group_trials = 8
    action_trials = 3
    rejection_attempts = 3

    @classmethod
    def make_parameters(cls):
        group = CSIFiShGroup()
        action = CSIFiShAction(group)
        return Parameters(n=4, action=action, G=group, R=2)


if __name__ == "__main__":
    unittest.main()
