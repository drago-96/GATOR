from __future__ import annotations

import copy
from typing import Callable

from AdaptorSignature.Buyer import Buyer
from AdaptorSignature.Seller import Seller
from AdaptorSignature.Signer import Signer
from AdaptorSignature.Verifier import Verifier
from AdaptorSignature.signature_types import Presignature, Signature
from Puncturable_PRF import pprf_native as pprf


class ActionFixture:
    """Shared unittest fixture for any Parameters-backed group action."""

    group_trials = 8
    action_trials = 8
    rejection_attempts = 8

    @classmethod
    def make_parameters(cls):
        raise NotImplementedError

    @classmethod
    def setUpClass(cls):
        super_set_up = getattr(super(), "setUpClass", None)
        if callable(super_set_up):
            super_set_up()

        cls.parameters = cls.make_parameters()
        cls.G = cls.parameters.G
        cls.action = cls.parameters.action
        cls.signer = Signer(cls.parameters)
        cls.verifier = Verifier(cls.parameters)
        cls.buyer = Buyer(cls.parameters)
        cls.seller = Seller(cls.parameters)

    def assertGroupEqual(self, lhs, rhs, msg: str | None = None):
        self.assertTrue(self.G.eq(lhs, rhs), msg or f"{lhs!r} != {rhs!r}")

    def assertGroupNotEqual(self, lhs, rhs, msg: str | None = None):
        self.assertFalse(self.G.eq(lhs, rhs), msg or f"{lhs!r} == {rhs!r}")

    def assertActionEqual(self, lhs, rhs, msg: str | None = None):
        self.assertEqual(
            self.action.serialize(lhs),
            self.action.serialize(rhs),
            msg or "action elements differ",
        )

    def assertActionNotEqual(self, lhs, rhs, msg: str | None = None):
        self.assertNotEqual(
            self.action.serialize(lhs),
            self.action.serialize(rhs),
            msg or "action elements unexpectedly match",
        )

    def sample_non_identity(self):
        identity = self.G.identity()
        for _ in range(200):
            g = self.G.sample()
            if not self.G.eq(g, identity):
                return g

        for i in range(200):
            seed = i.to_bytes(16, "big")
            g = self.G.element_from_16_bytes(seed)
            if not self.G.eq(g, identity):
                return g

        self.fail("could not sample a non-identity group element")

    def sample_witness_and_instance(self):
        witness = self.G.sample()
        instance = self.action.act(witness, self.action.basepoint())
        return witness, instance

    def sample_different_witness_for(self, reference_witness, reference_instance):
        for _ in range(300):
            candidate = self.G.sample()
            candidate_instance = self.action.act(candidate, self.action.basepoint())
            if (
                not self.G.eq(candidate, reference_witness)
                and self.action.serialize(candidate_instance)
                != self.action.serialize(reference_instance)
            ):
                return candidate

        self.fail("could not sample a witness with a different public instance")

    def sample_different_instance(self, reference_instance):
        basepoint = self.action.basepoint()
        for _ in range(300):
            candidate = self.action.act(self.G.sample(), basepoint)
            if self.action.serialize(candidate) != self.action.serialize(reference_instance):
                return candidate

        self.fail("could not sample a different action instance")

    def assertEventuallyRejects(self, build_and_check: Callable[[], bool], label: str):
        for _ in range(self.rejection_attempts):
            if not build_and_check():
                return
        self.fail(f"{label} was accepted in every retry")


class GroupAxiomTests:
    def test_group_identity_and_inverses(self):
        identity = self.G.identity()

        for _ in range(self.group_trials):
            g = self.G.sample()
            inv_g = self.G.inv(g)

            self.assertTrue(self.G.is_member(g))
            self.assertTrue(self.G.is_member(inv_g))
            self.assertGroupEqual(self.G.op(identity, g), g, "left identity failed")
            self.assertGroupEqual(self.G.op(g, identity), g, "right identity failed")
            self.assertGroupEqual(self.G.op(g, inv_g), identity, "right inverse failed")
            self.assertGroupEqual(self.G.op(inv_g, g), identity, "left inverse failed")

    def test_group_associativity(self):
        for _ in range(self.group_trials):
            g = self.G.sample()
            h = self.G.sample()
            k = self.G.sample()

            lhs = self.G.op(self.G.op(g, h), k)
            rhs = self.G.op(g, self.G.op(h, k))
            self.assertGroupEqual(lhs, rhs, "group operation is not associative")

    def test_group_seed_mapping_and_serialization(self):
        seeds = [
            b"\x00" * 16,
            b"\x01" * 16,
            b"\x42" * 16,
            b"\xff" * 16,
        ]

        for seed in seeds:
            g1 = self.G.element_from_16_bytes(seed)
            g2 = self.G.element_from_16_bytes(seed)

            self.assertTrue(self.G.is_member(g1))
            self.assertGroupEqual(g1, g2, "seed mapping must be deterministic")
            self.assertGroupEqual(
                self.G.deserialize(self.G.serialize(g1)),
                g1,
                "group serialization round trip failed",
            )

    def test_group_generators_are_members_when_declared(self):
        for generator in self.G.generators():
            self.assertTrue(self.G.is_member(generator))


class ActionAxiomTests:
    def test_action_identity_is_trivial(self):
        identity = self.G.identity()
        basepoint = self.action.basepoint()

        self.assertActionEqual(self.action.act(identity, basepoint), basepoint)
        for _ in range(self.action_trials):
            x = self.action.act(self.G.sample(), basepoint)
            self.assertActionEqual(self.action.act(identity, x), x)

    def test_action_composition_matches_group_operation(self):
        basepoint = self.action.basepoint()

        for _ in range(self.action_trials):
            x = self.action.act(self.G.sample(), basepoint)
            g = self.G.sample()
            h = self.G.sample()

            lhs = self.action.act(self.G.op(g, h), x)
            rhs = self.action.act(g, self.action.act(h, x))
            self.assertActionEqual(lhs, rhs, "action composition axiom failed")

    def test_action_inverse_undoes_action(self):
        basepoint = self.action.basepoint()

        for _ in range(self.action_trials):
            x = self.action.act(self.G.sample(), basepoint)
            g = self.G.sample()

            self.assertActionEqual(self.action.act(self.G.inv(g), self.action.act(g, x)), x)
            self.assertActionEqual(self.action.act(g, self.action.act_inv(g, x)), x)

    def test_builtin_action_axiom_checker(self):
        basepoint = self.action.basepoint()
        result = self.action.check_action_axioms(
            lambda: self.action.act(self.G.sample(), basepoint),
            trials=self.action_trials,
        )

        self.assertTrue(result.ok, result.first_failure)


class BaseSignatureTests:
    def test_keygen_public_key_matches_secret_element(self):
        sk, pk = self.signer.keyGen()

        self.assertEqual(len(sk.elements), self.parameters.s)
        self.assertEqual(len(pk.elements), self.parameters.s)
        for sk_element, pk_element in zip(sk.elements, pk.elements):
            self.assertActionEqual(
                pk_element,
                self.action.act(sk_element, self.action.basepoint()),
            )
        sk_roundtrip = type(sk).from_bytes(sk.to_bytes(), self.parameters)
        self.assertEqual(len(sk_roundtrip.elements), self.parameters.s)
        for lhs, rhs in zip(sk_roundtrip.elements, sk.elements):
            self.assertGroupEqual(
                lhs,
                rhs,
                "secret key serialization round trip failed",
            )
        self.assertGroupEqual(
            sk_roundtrip.element,
            sk.element,
            "secret key serialization round trip failed",
        )
        pk_roundtrip = type(pk).from_bytes(pk.to_bytes(), self.parameters)
        self.assertEqual(len(pk_roundtrip.elements), self.parameters.s)
        for lhs, rhs in zip(pk_roundtrip.elements, pk.elements):
            self.assertActionEqual(lhs, rhs, "public key serialization round trip failed")

    def test_correct_signature_verifies(self):
        sk, pk = self.signer.keyGen()
        message = "base signature message"

        sig = self.signer.sign(sk, message)

        self.assertTrue(self.verifier.verify(sig, message, pk))

    def test_each_signature_round_punctures_one_of_n_full_pprf_leaves(self):
        sk, _ = self.signer.keyGen()
        sig = self.signer.sign(sk, "full pprf leaves")

        for row_sig in sig.row_signatures:
            self.assertGreaterEqual(row_sig.i_star, 0)
            self.assertLess(row_sig.i_star, self.parameters.n)
            self.assertGreaterEqual(row_sig.pk_star, 0)
            self.assertLess(row_sig.pk_star, self.parameters.s)
            self.assertIsNone(pprf.eval(row_sig.punctured_key, row_sig.i_star))
            for i in range(self.parameters.n):
                if i != row_sig.i_star:
                    self.assertIsNotNone(pprf.eval(row_sig.punctured_key, i))

    def test_signature_rejects_wrong_message(self):
        def accepted():
            sk, pk = self.signer.keyGen()
            sig = self.signer.sign(sk, "message A")
            return self.verifier.verify(sig, "message B", pk)

        self.assertEventuallyRejects(accepted, "signature with wrong message")

    def test_signature_rejects_wrong_public_key(self):
        def accepted():
            sk, _ = self.signer.keyGen()
            _, wrong_pk = self.signer.keyGen()
            sig = self.signer.sign(sk, "message")
            return self.verifier.verify(sig, "message", wrong_pk)

        self.assertEventuallyRejects(accepted, "signature with wrong public key")

    def test_signature_rejects_malformed_signature(self):
        def accepted():
            sk, pk = self.signer.keyGen()
            sig = self.signer.sign(sk, "message")
            bad_sig = copy.deepcopy(sig)
            bad_sig.row_signatures[0].g_0 = self.G.op(
                bad_sig.row_signatures[0].g_0,
                self.sample_non_identity(),
            )
            return self.verifier.verify(bad_sig, "message", pk)

        self.assertEventuallyRejects(accepted, "malformed signature")


class AdaptorSignatureTests:
    def honest_transcript(self, message: str = "adaptor signature message"):
        sk, pk = self.buyer.keyGen()
        witness, instance = self.sample_witness_and_instance()
        presig = self.buyer.presign(sk, message, instance)
        return sk, pk, witness, instance, presig

    def test_honest_adaptor_flow_recovers_witness(self):
        _, pk, witness, instance, presig = self.honest_transcript()

        self.assertTrue(self.seller.preverify(pk, "adaptor signature message", presig, instance))
        adapted = self.seller.adapt(witness, presig, instance, pk, "adaptor signature message")

        self.assertTrue(self.seller.verify(adapted, "adaptor signature message", pk))
        self.assertGroupEqual(
            self.buyer.extract(adapted, presig, instance, pk, "adaptor signature message"),
            witness,
        )

    def test_presignature_is_not_a_base_signature(self):
        def accepted():
            _, pk, _, _, presig = self.honest_transcript("presignature is incomplete")
            return self.seller.verify(
                Signature(presig.presignature, presig.commitment_hash),
                "presignature is incomplete",
                pk,
            )

        self.assertEventuallyRejects(accepted, "unadapted presignature as base signature")

    def test_preverify_accepts_honest_presignature(self):
        _, pk, _, instance, presig = self.honest_transcript("honest presignature")

        self.assertTrue(self.seller.preverify(pk, "honest presignature", presig, instance))

    def test_preverify_rejects_wrong_public_key(self):
        def accepted():
            _, _, _, instance, presig = self.honest_transcript("wrong pk")
            _, wrong_pk = self.buyer.keyGen()
            return self.seller.preverify(wrong_pk, "wrong pk", presig, instance)

        self.assertEventuallyRejects(accepted, "presignature with wrong public key")

    def test_preverify_rejects_wrong_instance(self):
        def accepted():
            _, pk, _, instance, presig = self.honest_transcript("wrong instance")
            wrong_instance = self.sample_different_instance(instance)
            return self.seller.preverify(pk, "wrong instance", presig, wrong_instance)

        self.assertEventuallyRejects(accepted, "presignature with wrong instance")

    def test_preverify_rejects_wrong_public_key_and_instance(self):
        def accepted():
            _, _, _, instance, presig = self.honest_transcript("wrong pk and instance")
            _, wrong_pk = self.buyer.keyGen()
            wrong_instance = self.sample_different_instance(instance)
            return self.seller.preverify(
                wrong_pk,
                "wrong pk and instance",
                presig,
                wrong_instance,
            )

        self.assertEventuallyRejects(accepted, "presignature with wrong public key and instance")

    def test_preverify_rejects_malformed_presignature(self):
        def accepted():
            _, pk, _, instance, presig = self.honest_transcript("malformed presignature")
            bad_presig = Presignature(
                copy.deepcopy(presig.presignature),
                presig.j_star,
                presig.commitment_hash,
            )
            bad_presig.presignature[bad_presig.j_star].g_0 = self.G.op(
                bad_presig.presignature[bad_presig.j_star].g_0,
                self.sample_non_identity(),
            )
            return self.seller.preverify(pk, "malformed presignature", bad_presig, instance)

        self.assertEventuallyRejects(accepted, "malformed presignature")

    def test_adapt_with_correct_witness_outputs_valid_signature(self):
        _, pk, witness, instance, presig = self.honest_transcript("correct witness")

        adapted = self.seller.adapt(witness, presig, instance, pk, "correct witness")

        self.assertTrue(self.seller.verify(adapted, "correct witness", pk))

    def test_adapt_with_wrong_witness_outputs_invalid_signature(self):
        def accepted():
            _, pk, witness, instance, presig = self.honest_transcript("wrong witness")
            wrong_witness = self.sample_different_witness_for(witness, instance)
            adapted = self.seller.adapt(wrong_witness, presig, instance, pk, "wrong witness")
            return self.seller.verify(adapted, "wrong witness", pk)

        self.assertEventuallyRejects(accepted, "adaptation with wrong witness")
