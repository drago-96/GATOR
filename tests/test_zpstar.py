import unittest

from AdaptorSignature.signature_types import Parameters
from AdaptorSignature.Signer import Signer
from AdaptorSignature.Verifier import Verifier
from GroupActions.ZpStar import ZpStarAction, ZpStarGroup
from tests.harness import (
    ActionAxiomTests,
    ActionFixture,
    AdaptorSignatureTests,
    BaseSignatureTests,
    GroupAxiomTests,
)


class TestZpStarStructured(
    GroupAxiomTests,
    ActionAxiomTests,
    BaseSignatureTests,
    AdaptorSignatureTests,
    ActionFixture,
    unittest.TestCase,
):
    group_trials = 32
    action_trials = 32
    rejection_attempts = 4

    @classmethod
    def make_parameters(cls):
        group = ZpStarGroup()
        action = ZpStarAction(group)
        return Parameters(n=32, action=action, G=group, R=4)

    def test_public_key_vector_size_can_exceed_one(self):
        group = ZpStarGroup()
        action = ZpStarAction(group)
        params = Parameters(n=32, action=action, G=group, R=4, s=3)
        signer = Signer(params)
        verifier = Verifier(params)

        sk, pk = signer.keyGen()
        sig = signer.sign(sk, "python public key vector")
        pk_roundtrip = type(pk).from_bytes(pk.to_bytes(), params)
        sk_roundtrip = type(sk).from_bytes(sk.to_bytes(), params)

        self.assertEqual(len(sk.elements), 3)
        self.assertEqual(len(sk_roundtrip.elements), 3)
        self.assertEqual(len(pk.elements), 3)
        self.assertEqual(len(pk_roundtrip.elements), 3)
        for sk_element, pk_element in zip(sk.elements, pk.elements):
            self.assertEqual(pk_element, action.act(sk_element, action.basepoint()))
        self.assertTrue(verifier.verify(sig, "python public key vector", pk_roundtrip))


if __name__ == "__main__":
    unittest.main()
