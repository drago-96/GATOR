import unittest

import AdaptorSignatureC.adaptor_signature_c as native_c
from Puncturable_PRF import pprf_native as pprf

from AdaptorSignatureC import (
    ALTEQAction,
    ALTEQBuyer,
    ALTEQGroup,
    ALTEQGroupElement,
    ALTEQParameters,
    ALTEQPresignature,
    ALTEQPublicKey,
    ALTEQRowSignature,
    ALTEQSecretKey,
    ALTEQSeller,
    ALTEQSetElement,
    ALTEQSignature,
    ALTEQSigner,
    ALTEQVerifier,
    CSIDHBuyer,
    CSIDHParameters,
    CSIDHPresignature,
    CSIDHPublicKey,
    CSIDHRowSignature,
    CSIDHSecretKey,
    CSIDHSeller,
    CSIDHSignature,
    CSIDHSigner,
    CSIDHVerifier,
    CSIFiShBuyer,
    CSIFiShParameters,
    CSIFiShPresignature,
    CSIFiShPublicKey,
    CSIFiShRowSignature,
    CSIFiShSecretKey,
    CSIFiShSeller,
    CSIFiShSignature,
    CSIFiShSigner,
    CSIFiShVerifier,
    LESSBuyer,
    LESSParameters,
    LESSPresignature,
    LESSPublicKey,
    LESSRowSignature,
    LESSSecretKey,
    LESSSeller,
    LESSSignature,
    LESSSigner,
    LESSVerifier,
    MEDSBuyer,
    MEDSParameters,
    MEDSPresignature,
    MEDSPublicKey,
    MEDSRowSignature,
    MEDSSecretKey,
    MEDSSeller,
    MEDSSignature,
    MEDSSigner,
    MEDSVerifier,
    ZpStarBuyer,
    ZpStarParameters,
    ZpStarPresignature,
    ZpStarPublicKey,
    ZpStarRowSignature,
    ZpStarSecretKey,
    ZpStarSeller,
    ZpStarSignature,
    ZpStarSigner,
    ZpStarVerifier,
)


class PuncturablePRFModeTests(unittest.TestCase):
    def test_standard_puncturing_has_fixed_size_for_n(self):
        seed = pprf.generate_seed()

        for n in (510, 1020, 1050):
            expected_size = 28 + 32 * (n - 1).bit_length()
            sizes = {len(pprf.puncture(seed, n, i)) for i in range(n)}
            self.assertEqual(sizes, {expected_size})

            key = pprf.puncture_key_standard(seed, n, n // 2)
            self.assertEqual(len(key.path_keys), (n - 1).bit_length())

    def test_minimal_cover_puncturing_is_still_available(self):
        seed = pprf.generate_seed()
        n = 1020

        standard_sizes = {len(pprf.puncture(seed, n, i)) for i in range(n)}
        minimal_sizes = {len(pprf.puncture_minimal_cover(seed, n, i)) for i in range(n)}

        self.assertEqual(len(standard_sizes), 1)
        self.assertGreater(len(minimal_sizes), 1)


class NativeAdaptorSignatureTests:
    group_trials = 4
    action_trials = 2
    rejection_attempts = 12

    @classmethod
    def make_parameters(cls):
        raise NotImplementedError

    @classmethod
    def setUpClass(cls):
        cls.params = cls.make_parameters()
        cls.action = cls.params.action
        cls.group = cls.action.group()
        cls.signer = cls.signer_cls(cls.params)
        cls.verifier = cls.verifier_cls(cls.params)
        cls.buyer = cls.buyer_cls(cls.params)
        cls.seller = cls.seller_cls(cls.params)

    def group_equal(self, lhs, rhs):
        eq = getattr(self.group, "eq", None)
        return eq(lhs, rhs) if callable(eq) else lhs == rhs

    def assertGroupEqual(self, lhs, rhs, msg=None):
        self.assertTrue(self.group_equal(lhs, rhs), msg or f"{lhs!r} != {rhs!r}")

    def assertActionEqual(self, lhs, rhs, msg=None):
        self.assertEqual(self.action.serialize(lhs), self.action.serialize(rhs), msg)

    def sample_non_identity(self):
        identity = self.group.identity()
        for _ in range(200):
            g = self.group.sample()
            if not self.group_equal(g, identity):
                return g
        self.fail("could not sample a non-identity group element")

    def sample_witness_and_instance(self):
        witness = self.group.sample()
        instance = self.action.act(witness, self.action.basepoint())
        return witness, instance

    def sample_different_instance(self, reference_instance):
        basepoint = self.action.basepoint()
        reference = self.action.serialize(reference_instance)
        for _ in range(200):
            instance = self.action.act(self.group.sample(), basepoint)
            if self.action.serialize(instance) != reference:
                return instance
        self.fail("could not sample a different action instance")

    def sample_different_witness_for(self, reference_witness, reference_instance):
        basepoint = self.action.basepoint()
        reference = self.action.serialize(reference_instance)
        for _ in range(200):
            witness = self.group.sample()
            instance = self.action.act(witness, basepoint)
            if (
                not self.group_equal(witness, reference_witness)
                and self.action.serialize(instance) != reference
            ):
                return witness
        self.fail("could not sample a witness with a different public instance")

    def assertEventuallyRejects(self, build_and_check, label):
        for _ in range(self.rejection_attempts):
            if not build_and_check():
                return
        self.fail(f"{label} was accepted in every retry")

    def clone_row_signature(self, sig):
        cloned = self.row_signature_cls()
        cloned.g_0 = sig.g_0
        cloned.g_delta = sig.g_delta
        cloned.punctured_key = sig.punctured_key
        cloned.i_star = sig.i_star
        return cloned

    def clone_signature(self, sig):
        cloned = self.signature_cls()
        cloned.row_signatures = [
            self.clone_row_signature(row_sig)
            for row_sig in sig.row_signatures
        ]
        cloned.commitment_hash = sig.commitment_hash
        return cloned

    def clone_presignature(self, presig):
        cloned = self.presignature_cls()
        cloned.presignature = [self.clone_row_signature(sig) for sig in presig.presignature]
        cloned.j_star = presig.j_star
        cloned.commitment_hash = presig.commitment_hash
        return cloned

    def honest_transcript(self, message="native adaptor signature message"):
        sk, pk = self.buyer.keyGen()
        witness, instance = self.sample_witness_and_instance()
        presig = self.buyer.presign(sk, message, instance)
        return sk, pk, witness, instance, presig

    def test_group_identity_inverses_and_associativity(self):
        identity = self.group.identity()
        for _ in range(self.group_trials):
            g = self.group.sample()
            h = self.group.sample()
            k = self.group.sample()
            inv_g = self.group.inv(g)

            self.assertGroupEqual(self.group.op(identity, g), g, "left identity failed")
            self.assertGroupEqual(self.group.op(g, identity), g, "right identity failed")
            self.assertGroupEqual(self.group.op(g, inv_g), identity, "right inverse failed")
            self.assertGroupEqual(self.group.op(inv_g, g), identity, "left inverse failed")
            self.assertGroupEqual(
                self.group.op(self.group.op(g, h), k),
                self.group.op(g, self.group.op(h, k)),
                "associativity failed",
            )

    def test_action_identity_composition_and_inverse(self):
        identity = self.group.identity()
        basepoint = self.action.basepoint()
        self.assertActionEqual(self.action.act(identity, basepoint), basepoint)

        for _ in range(self.action_trials):
            x = self.action.act(self.group.sample(), basepoint)
            g = self.group.sample()
            h = self.group.sample()

            self.assertActionEqual(self.action.act(identity, x), x)
            self.assertActionEqual(
                self.action.act(self.group.op(g, h), x),
                self.action.act(g, self.action.act(h, x)),
                "composition axiom failed",
            )
            self.assertActionEqual(self.action.act(self.group.inv(g), self.action.act(g, x)), x)
            self.assertActionEqual(self.action.act(g, self.action.act_inv(g, x)), x)

    def test_seed_mapping_is_deterministic(self):
        for seed in (b"\x00" * 16, b"\x42" * 16, b"\xff" * 16):
            g1 = self.group.element_from_16_bytes(seed)
            g2 = self.group.element_from_16_bytes(seed)
            self.assertGroupEqual(g1, g2)

    def test_correct_signature_verifies(self):
        sk, pk = self.signer.keyGen()
        sig = self.signer.sign(sk, "native base signature")

        self.assertTrue(self.verifier.verify(sig, "native base signature", pk))

    def test_secret_and_public_key_serialization_round_trip(self):
        sk, pk = self.signer.keyGen()

        sk_roundtrip = self.secret_key_cls.from_bytes(self.params, sk.serialize(self.params))
        pk_roundtrip = self.public_key_cls.from_bytes(self.params, pk.serialize(self.params))

        self.assertEqual(len(sk_roundtrip.elements), self.params.s)
        for lhs, rhs in zip(sk_roundtrip.elements, sk.elements):
            self.assertGroupEqual(lhs, rhs)
        self.assertEqual(len(pk_roundtrip.elements), self.params.s)
        for lhs, rhs in zip(pk_roundtrip.elements, pk.elements):
            self.assertActionEqual(lhs, rhs)

    def test_action_and_group_from_bytes_round_trip(self):
        g = self.group.sample()
        x = self.action.basepoint()

        self.assertGroupEqual(self.group.from_bytes(self.group.serialize(g)), g)
        self.assertActionEqual(self.action.from_bytes(self.action.serialize(x)), x)

    def test_puncturable_prf_structured_key_round_trip(self):
        prf = pprf.PuncturablePRF.generate()
        prf_roundtrip = pprf.PuncturablePRF.from_bytes(prf.serialize())
        punctured_index = min(1, self.params.n - 1)
        punctured_key = prf_roundtrip.puncture(self.params.n, punctured_index)
        punctured_key_roundtrip = pprf.PuncturedKey.from_bytes(punctured_key.serialize())

        self.assertEqual(punctured_key_roundtrip.n, self.params.n)
        self.assertEqual(punctured_key_roundtrip.punctured_index, punctured_index)
        self.assertGreaterEqual(len(punctured_key_roundtrip.path_keys), 1)
        self.assertIsNone(punctured_key_roundtrip.partial_evaluate(punctured_index))
        for i in range(self.params.n):
            if i != punctured_index:
                self.assertEqual(
                    punctured_key_roundtrip.partial_evaluate(i),
                    prf.eval(self.params.n, i),
                )

    def test_signature_serialization_round_trip(self):
        sk, pk = self.signer.keyGen()
        sig = self.signer.sign(sk, "serialized signature")
        sig_roundtrip = self.signature_cls.from_bytes(self.params, sig.serialize(self.params))

        self.assertTrue(self.verifier.verify(sig_roundtrip, "serialized signature", pk))
        self.assertEqual(sig_roundtrip.commitment_hash, sig.commitment_hash)

    def test_presignature_serialization_round_trip(self):
        _, pk, witness, instance, presig = self.honest_transcript("serialized presignature")
        presig_roundtrip = self.presignature_cls.from_bytes(
            self.params,
            presig.serialize(self.params),
        )

        self.assertTrue(
            self.seller.preverify(pk, "serialized presignature", presig_roundtrip, instance)
        )
        adapted = self.seller.adapt(
            witness,
            presig_roundtrip,
            instance,
            pk,
            "serialized presignature",
        )
        self.assertTrue(self.seller.verify(adapted, "serialized presignature", pk))

    def test_each_signature_round_punctures_one_of_n_full_pprf_leaves(self):
        sk, _ = self.signer.keyGen()
        sig = self.signer.sign(sk, "native full pprf leaves")

        for row_sig in sig.row_signatures:
            self.assertGreaterEqual(row_sig.i_star, 0)
            self.assertLess(row_sig.i_star, self.params.n)
            self.assertGreaterEqual(row_sig.pk_star, 0)
            self.assertLess(row_sig.pk_star, self.params.s)
            self.assertIsNone(pprf.eval(row_sig.punctured_key, row_sig.i_star))
            for i in range(self.params.n):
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
            sig = self.clone_signature(self.signer.sign(sk, "message"))
            sig.row_signatures[0].g_0 = self.group.op(
                sig.row_signatures[0].g_0,
                self.sample_non_identity(),
            )
            return self.verifier.verify(sig, "message", pk)

        self.assertEventuallyRejects(accepted, "malformed signature")

    def test_honest_adaptor_flow_recovers_witness(self):
        _, pk, witness, instance, presig = self.honest_transcript()

        self.assertTrue(
            self.seller.preverify(pk, "native adaptor signature message", presig, instance)
        )
        adapted = self.seller.adapt(
            witness,
            presig,
            instance,
            pk,
            "native adaptor signature message",
        )

        self.assertTrue(self.seller.verify(adapted, "native adaptor signature message", pk))
        self.assertGroupEqual(
            self.buyer.extract(adapted, presig, instance, pk, "native adaptor signature message"),
            witness,
        )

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

    def test_preverify_rejects_malformed_presignature(self):
        def accepted():
            _, pk, _, instance, presig = self.honest_transcript("malformed presignature")
            bad_presig = self.clone_presignature(presig)
            bad_presig.presignature[bad_presig.j_star].g_0 = self.group.op(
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


class TestAdaptorSignatureC_ZpStar(NativeAdaptorSignatureTests, unittest.TestCase):
    signer_cls = ZpStarSigner
    verifier_cls = ZpStarVerifier
    buyer_cls = ZpStarBuyer
    seller_cls = ZpStarSeller
    signature_cls = ZpStarSignature
    row_signature_cls = ZpStarRowSignature
    presignature_cls = ZpStarPresignature
    secret_key_cls = ZpStarSecretKey
    public_key_cls = ZpStarPublicKey
    group_trials = 16
    action_trials = 16
    rejection_attempts = 12

    @classmethod
    def make_parameters(cls):
        return ZpStarParameters(n=16, R=4)

    def test_public_key_vector_size_can_exceed_one(self):
        params = ZpStarParameters(n=16, R=4, s=3)
        signer = ZpStarSigner(params)
        verifier = ZpStarVerifier(params)

        sk, pk = signer.keyGen()
        sig = signer.sign(sk, "native public key vector")
        pk_roundtrip = ZpStarPublicKey.from_bytes(params, pk.serialize(params))
        sk_roundtrip = ZpStarSecretKey.from_bytes(params, sk.serialize(params))

        self.assertEqual(len(sk.elements), 3)
        self.assertEqual(len(sk_roundtrip.elements), 3)
        self.assertEqual(len(pk.elements), 3)
        self.assertEqual(len(pk_roundtrip.elements), 3)
        for sk_element, pk_element in zip(sk.elements, pk.elements):
            self.assertActionEqual(pk_element, params.action.act(sk_element, params.action.basepoint()))
        self.assertTrue(verifier.verify(sig, "native public key vector", pk_roundtrip))


class TestAdaptorSignatureC_MEDS(NativeAdaptorSignatureTests, unittest.TestCase):
    signer_cls = MEDSSigner
    verifier_cls = MEDSVerifier
    buyer_cls = MEDSBuyer
    seller_cls = MEDSSeller
    signature_cls = MEDSSignature
    row_signature_cls = MEDSRowSignature
    presignature_cls = MEDSPresignature
    secret_key_cls = MEDSSecretKey
    public_key_cls = MEDSPublicKey

    @classmethod
    def make_parameters(cls):
        return MEDSParameters(n=4, R=2)

    def assertSystematic(self, x):
        values = x.to_list()
        width = native_c.MEDS_m * native_c.MEDS_n
        for row in range(native_c.MEDS_k):
            for col in range(native_c.MEDS_k):
                expected = 1 if row == col else 0
                self.assertEqual(values[row * width + col], expected)

    def test_action_outputs_systematic_form(self):
        basepoint = self.action.basepoint()
        self.assertSystematic(basepoint)
        for _ in range(4):
            self.assertSystematic(self.action.act(self.group.sample(), basepoint))


class TestAdaptorSignatureC_LESS(NativeAdaptorSignatureTests, unittest.TestCase):
    signer_cls = LESSSigner
    verifier_cls = LESSVerifier
    buyer_cls = LESSBuyer
    seller_cls = LESSSeller
    signature_cls = LESSSignature
    row_signature_cls = LESSRowSignature
    presignature_cls = LESSPresignature
    secret_key_cls = LESSSecretKey
    public_key_cls = LESSPublicKey

    @classmethod
    def make_parameters(cls):
        return LESSParameters(n=4, R=2)


class TestAdaptorSignatureC_ALTEQ(NativeAdaptorSignatureTests, unittest.TestCase):
    signer_cls = ALTEQSigner
    verifier_cls = ALTEQVerifier
    buyer_cls = ALTEQBuyer
    seller_cls = ALTEQSeller
    signature_cls = ALTEQSignature
    row_signature_cls = ALTEQRowSignature
    presignature_cls = ALTEQPresignature
    secret_key_cls = ALTEQSecretKey
    public_key_cls = ALTEQPublicKey
    group_trials = 2
    action_trials = 1
    rejection_attempts = 3

    @classmethod
    def make_parameters(cls):
        return ALTEQParameters(n=3, R=2)


class TestAdaptorSignatureC_CSIDH(NativeAdaptorSignatureTests, unittest.TestCase):
    signer_cls = CSIDHSigner
    verifier_cls = CSIDHVerifier
    buyer_cls = CSIDHBuyer
    seller_cls = CSIDHSeller
    signature_cls = CSIDHSignature
    row_signature_cls = CSIDHRowSignature
    presignature_cls = CSIDHPresignature
    secret_key_cls = CSIDHSecretKey
    public_key_cls = CSIDHPublicKey
    group_trials = 2
    action_trials = 1
    rejection_attempts = 6

    @classmethod
    def make_parameters(cls):
        return CSIDHParameters(n=4, R=2)


class TestAdaptorSignatureC_CSIFiSh(NativeAdaptorSignatureTests, unittest.TestCase):
    signer_cls = CSIFiShSigner
    verifier_cls = CSIFiShVerifier
    buyer_cls = CSIFiShBuyer
    seller_cls = CSIFiShSeller
    signature_cls = CSIFiShSignature
    row_signature_cls = CSIFiShRowSignature
    presignature_cls = CSIFiShPresignature
    secret_key_cls = CSIFiShSecretKey
    public_key_cls = CSIFiShPublicKey
    group_trials = 2
    action_trials = 1
    rejection_attempts = 3

    @classmethod
    def make_parameters(cls):
        return CSIFiShParameters(n=3, R=2)


if __name__ == "__main__":
    unittest.main()
