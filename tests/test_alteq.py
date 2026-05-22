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
    from GroupActions.ALTEQ import ALTEQAction, ALTEQGroup, alteq
except ModuleNotFoundError as exc:
    ALTEQ_IMPORT_ERROR = exc
    ALTEQAction = None
    ALTEQGroup = None
    alteq = None
else:
    ALTEQ_IMPORT_ERROR = None


@unittest.skipIf(ALTEQ_IMPORT_ERROR is not None, "ALTEQ native module is not built")
class TestALTEQNativeViews(unittest.TestCase):
    def test_native_serialization_round_trips(self):
        group = ALTEQGroup()
        action = ALTEQAction(group)
        basepoint = action.basepoint()
        identity = group.identity()

        self.assertEqual(action.act(identity, basepoint), basepoint)
        self.assertEqual(
            action.serialize(alteq.SetElement.deserialize(basepoint.serialize())),
            action.serialize(basepoint),
        )

    def test_seed_to_group_element_is_deterministic(self):
        group = ALTEQGroup()
        seed = b"\x01" * 16
        g1 = group.element_from_16_bytes(seed)
        g2 = group.element_from_16_bytes(seed)

        self.assertTrue(group.is_member(g1))
        self.assertTrue(group.eq(g1, g2))
        self.assertTrue(group.eq(g1, group.deserialize(group.serialize(g1))))


@unittest.skipIf(ALTEQ_IMPORT_ERROR is not None, "ALTEQ native module is not built")
class TestALTEQStructured(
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
        group = ALTEQGroup()
        action = ALTEQAction(group)
        return Parameters(n=4, action=action, G=group, R=2)


if __name__ == "__main__":
    unittest.main()
