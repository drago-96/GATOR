import unittest

from AdaptorSignature.Buyer import Buyer
from AdaptorSignature.Seller import Seller
from AdaptorSignature.Signer import Signer
from AdaptorSignature.Verifier import Verifier
from AdaptorSignature.signature_types import (
    Parameters,
    Presignature,
    PublicKey,
    RowSignature,
    Signature,
)
from AdaptorSignatureC import (
    MEDSBuyer,
    MEDSGroupElement,
    MEDSParameters,
    MEDSPresignature,
    MEDSPublicKey,
    MEDSRowSignature,
    MEDSSecretKey,
    MEDSSetElement,
    MEDSSeller,
    MEDSSignature,
    MEDSVerifier,
    ZpStarBuyer,
    ZpStarParameters,
    ZpStarPresignature,
    ZpStarPublicKey,
    ZpStarRowSignature,
    ZpStarSecretKey,
    ZpStarSeller,
    ZpStarSignature,
    ZpStarVerifier,
)
from GroupActions.ZpStar import ZpStarAction, ZpStarGroup

try:
    from GroupActions.MEDS import MEDSAction, MEDSGroup, meds
except ModuleNotFoundError as exc:
    MEDS_IMPORT_ERROR = exc
    MEDSAction = None
    MEDSGroup = None
    meds = None
else:
    MEDS_IMPORT_ERROR = None


class InteropCase:
    message = "python cxx interop"

    def make_python_params(self):
        raise NotImplementedError

    def make_c_params(self):
        raise NotImplementedError

    def py_group_to_c(self, g):
        return g

    def c_group_to_py(self, g):
        return g

    def py_set_to_c(self, x):
        return x

    def c_set_to_py(self, x):
        return x

    def py_public_key_to_c(self, pk):
        return self.c_public_key_cls([self.py_set_to_c(element) for element in pk.elements])

    def c_public_key_to_py(self, pk):
        return PublicKey(
            params=self.py_params,
            elements=[self.c_set_to_py(element) for element in pk.elements],
        )

    def py_row_signature_to_c(self, sig):
        out = self.c_row_signature_cls()
        out.g_0 = self.py_group_to_c(sig.g_0)
        out.g_delta = self.py_group_to_c(sig.g_delta)
        out.punctured_key = sig.punctured_key
        out.i_star = sig.i_star
        out.pk_star = sig.pk_star
        return out

    def c_row_signature_to_py(self, sig):
        return RowSignature(
            g_0=self.c_group_to_py(sig.g_0),
            g_delta=self.c_group_to_py(sig.g_delta),
            punctured_key=sig.punctured_key,
            i_star=sig.i_star,
            pk_star=sig.pk_star,
        )

    def py_signature_to_c(self, sig):
        out = self.c_signature_cls()
        out.row_signatures = [
            self.py_row_signature_to_c(row_sig)
            for row_sig in sig.row_signatures
        ]
        out.commitment_hash = sig.commitment_hash
        return out

    def c_signature_to_py(self, sig):
        return Signature(
            row_signatures=[
                self.c_row_signature_to_py(row_sig)
                for row_sig in sig.row_signatures
            ],
            commitment_hash=sig.commitment_hash,
        )

    def py_presignature_to_c(self, presig):
        out = self.c_presignature_cls()
        out.presignature = [
            self.py_row_signature_to_c(sig)
            for sig in presig.presignature
        ]
        out.j_star = presig.j_star
        out.commitment_hash = presig.commitment_hash
        return out

    def c_presignature_to_py(self, presig):
        return Presignature(
            presignature=[
                self.c_row_signature_to_py(sig)
                for sig in presig.presignature
            ],
            j_star=presig.j_star,
            commitment_hash=presig.commitment_hash,
        )

    def setUp(self):
        self.c_params = self.make_c_params()
        self.py_params = self.make_python_params()
        self.py_signer = Signer(self.py_params)
        self.py_verifier = Verifier(self.py_params)
        self.py_buyer = Buyer(self.py_params)
        self.py_seller = Seller(self.py_params)
        self.c_verifier = self.c_verifier_cls(self.c_params)
        self.c_buyer = self.c_buyer_cls(self.c_params)
        self.c_seller = self.c_seller_cls(self.c_params)

    def test_python_signature_verifies_in_cxx(self):
        py_sk, py_pk = self.py_signer.keyGen()
        py_sig = self.py_signer.sign(py_sk, self.message)

        self.assertTrue(
            self.c_verifier.verify(
                self.py_signature_to_c(py_sig),
                self.message,
                self.py_public_key_to_c(py_pk),
            )
        )

    def test_cxx_signature_verifies_in_python(self):
        c_sk, c_pk = self.c_buyer.keyGen()
        c_sig = self.c_buyer.sign(c_sk, self.message)

        self.assertTrue(
            self.py_verifier.verify(
                self.c_signature_to_py(c_sig),
                self.message,
                self.c_public_key_to_py(c_pk),
            )
        )

    def test_python_presignature_can_be_preverified_and_adapted_in_cxx(self):
        py_sk, py_pk = self.py_buyer.keyGen()
        py_witness = self.py_params.G.sample()
        py_instance = self.py_params.action.act(py_witness, self.py_params.action.basepoint())
        py_presig = self.py_buyer.presign(py_sk, self.message, py_instance)

        c_pk = self.py_public_key_to_c(py_pk)
        c_instance = self.py_set_to_c(py_instance)
        c_presig = self.py_presignature_to_c(py_presig)
        c_witness = self.py_group_to_c(py_witness)

        self.assertTrue(self.c_seller.preverify(c_pk, self.message, c_presig, c_instance))
        c_adapted = self.c_seller.adapt(c_witness, c_presig, c_instance, c_pk, self.message)

        py_adapted = self.c_signature_to_py(c_adapted)
        self.assertTrue(self.py_verifier.verify(py_adapted, self.message, py_pk))
        self.assertTrue(
            self.py_params.G.eq(
                self.py_buyer.extract(py_adapted, py_presig, py_instance, py_pk, self.message),
                py_witness,
            )
        )

    def test_cxx_presignature_can_be_preverified_and_adapted_in_python(self):
        c_sk, c_pk = self.c_buyer.keyGen()
        c_witness = self.c_params.action.group().sample()
        c_instance = self.c_params.action.act(c_witness, self.c_params.action.basepoint())
        c_presig = self.c_buyer.presign(c_sk, self.message, c_instance)

        py_pk = self.c_public_key_to_py(c_pk)
        py_instance = self.c_set_to_py(c_instance)
        py_presig = self.c_presignature_to_py(c_presig)
        py_witness = self.c_group_to_py(c_witness)

        self.assertTrue(self.py_seller.preverify(py_pk, self.message, py_presig, py_instance))
        py_adapted = self.py_seller.adapt(py_witness, py_presig, py_instance, py_pk, self.message)

        c_adapted = self.py_signature_to_c(py_adapted)
        self.assertTrue(self.c_verifier.verify(c_adapted, self.message, c_pk))
        self.assertEqual(
            self.c_buyer.extract(c_adapted, c_presig, c_instance, c_pk, self.message),
            c_witness,
        )


class TestZpStarPythonCxxInterop(InteropCase, unittest.TestCase):
    c_buyer_cls = ZpStarBuyer
    c_seller_cls = ZpStarSeller
    c_verifier_cls = ZpStarVerifier
    c_signature_cls = ZpStarSignature
    c_row_signature_cls = ZpStarRowSignature
    c_presignature_cls = ZpStarPresignature
    c_secret_key_cls = ZpStarSecretKey
    c_public_key_cls = ZpStarPublicKey

    def make_c_params(self):
        return ZpStarParameters(n=16, R=4, s=4)

    def make_python_params(self):
        group = ZpStarGroup()
        action = ZpStarAction(group)
        return Parameters(n=16, action=action, G=group, R=4, s=4)


@unittest.skipIf(MEDS_IMPORT_ERROR is not None, "MEDS native module is not built")
class TestMEDSPythonCxxInterop(InteropCase, unittest.TestCase):
    c_buyer_cls = MEDSBuyer
    c_seller_cls = MEDSSeller
    c_verifier_cls = MEDSVerifier
    c_signature_cls = MEDSSignature
    c_row_signature_cls = MEDSRowSignature
    c_presignature_cls = MEDSPresignature
    c_secret_key_cls = MEDSSecretKey
    c_public_key_cls = MEDSPublicKey

    def make_c_params(self):
        return MEDSParameters(n=4, R=2, s=4)

    def make_python_params(self):
        group = MEDSGroup()
        basepoint = meds.SetElement.deserialize(self.c_params.action.basepoint().serialize())
        action = MEDSAction(group, basepoint=basepoint)
        return Parameters(n=4, action=action, G=group, R=2, s=4)

    def py_group_to_c(self, g):
        return MEDSGroupElement.deserialize(self.py_params.G.serialize(g))

    def c_group_to_py(self, g):
        return self.py_params.G.deserialize(g.serialize())

    def py_set_to_c(self, x):
        return MEDSSetElement.deserialize(self.py_params.action.serialize(x))

    def c_set_to_py(self, x):
        return meds.SetElement.deserialize(x.serialize())


if __name__ == "__main__":
    unittest.main()
