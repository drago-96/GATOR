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
    from GroupActions.MEDS import MEDSAction, MEDSGroup, meds
except ModuleNotFoundError as exc:
    MEDS_IMPORT_ERROR = exc
    MEDSAction = None
    MEDSGroup = None
    meds = None
else:
    MEDS_IMPORT_ERROR = None


@unittest.skipIf(MEDS_IMPORT_ERROR is not None, "MEDS native module is not built")
class TestMEDSNativeViews(unittest.TestCase):
    def assertSystematic(self, x):
        values = x.to_list()
        width = meds.MEDS_m * meds.MEDS_n
        for row in range(meds.MEDS_k):
            for col in range(meds.MEDS_k):
                expected = 1 if row == col else 0
                self.assertEqual(values[row * width + col], expected)

    def test_native_serialization_round_trips(self):
        group = MEDSGroup()
        action = MEDSAction(group)
        basepoint = action.basepoint()
        identity = group.identity()

        self.assertEqual(action.act(identity, basepoint), basepoint)
        self.assertEqual(
            action.serialize(meds.SetElement.deserialize(basepoint.serialize())),
            action.serialize(basepoint),
        )

        packed_group_bytes = (
            (meds.MEDS_m * meds.MEDS_m + meds.MEDS_n * meds.MEDS_n)
            * int(meds.MEDS_p).bit_length()
            + 7
        ) // 8
        self.assertEqual(len(identity.serialize()), packed_group_bytes)

        legacy_native = b"".join(
            int(value).to_bytes(2, "little")
            for value in identity.A_list() + identity.B_list()
        )
        self.assertEqual(meds.GroupElement.deserialize(legacy_native), identity)

    def test_seed_to_group_element_is_deterministic(self):
        group = MEDSGroup()
        seed = b"\x01" * 16
        g1 = group.element_from_16_bytes(seed)
        g2 = group.element_from_16_bytes(seed)

        self.assertTrue(group.is_member(g1))
        self.assertTrue(group.eq(g1, g2))
        self.assertTrue(group.eq(g1, group.deserialize(group.serialize(g1))))

    # def test_action_outputs_systematic_form(self):
    #     group = MEDSGroup()
    #     action = MEDSAction(group)
    #     basepoint = action.basepoint()

    #     self.assertTrue(meds.is_systematic(basepoint))
    #     self.assertSystematic(basepoint)

    #     for _ in range(4):
    #         y = action.act(group.sample(), basepoint)
    #         self.assertTrue(meds.is_systematic(y))
    #         self.assertTrue(meds.is_systematizable(y))
    #         self.assertSystematic(y)

    def test_action_outputs_full_rank(self):
        group = MEDSGroup()
        action = MEDSAction(group)
        basepoint = action.basepoint()

        for _ in range(4):
            y = action.act(group.sample(), basepoint)
            self.assertTrue(meds.has_correct_rank(y))

@unittest.skipIf(MEDS_IMPORT_ERROR is not None, "MEDS native module is not built")
class TestMEDSStructured(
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
        group = MEDSGroup()
        action = MEDSAction(group)
        return Parameters(n=4, action=action, G=group, R=2)


if __name__ == "__main__":
    unittest.main()
