from .signature_types import *
from Puncturable_PRF import pprf_native as pprf
from .helpers import *

class Verifier():
    def __init__(self, parameters: Parameters):
        self.parameters = parameters


    def verify(self, sig: Signature, message, pk: PublicKey):
        R = self.parameters.R
        if len(sig.row_signatures) != R or not sig.commitment_hash or len(pk.elements) != self.parameters.s:
            return False

        commitment_row_hashes = []
        challenge_vector = [(-1, -1)] * R

        try:
            for k in range(R):
                row_sig = sig.row_signatures[k]
                if row_sig.pk_star is None or row_sig.pk_star < 0 or row_sig.pk_star >= self.parameters.s:
                    return False
                row = self._verify_single_round(pk.elements[row_sig.pk_star], row_sig)
                commitment_row_hashes.append(
                    hash_row(row, self.parameters.action.serialize)
                )
                challenge_vector[k] = (row_sig.i_star, row_sig.pk_star)

            commitment_hash = hash_commitment(commitment_row_hashes)
            if commitment_hash != sig.commitment_hash:
                return False

            challenge_prime = derive_challenges(
                self.parameters.PROTOCOL_ID,
                commitment_hash,
                pk.serialize(self.parameters),
                R,
                self.parameters.n,
                self.parameters.s,
                message,
            )

            return challenge_vector == challenge_prime
        except Exception:
            return False
    
    def _verify_single_round(self, pk, sig: RowSignature):
        x_0 = self.parameters.action.act(sig.g_0, self.parameters.action.basepoint())
        return self._extract_commitments(x_0, sig, pk)

    def _extract_commitments(self, x_0, sig: RowSignature, terminal):
        n = self.parameters.n
        if not isinstance(sig.i_star, int) or sig.i_star < 0 or sig.i_star >= n:
            raise ValueError("i_star out of range")

        X = [0] * (n + 1)
        X[0] = x_0
        for i in range(sig.i_star):
            share_bytes = pprf.eval(sig.punctured_key, i)
            if share_bytes is None:
                raise ValueError("punctured PRF returned bottom outside i_star")
            share = self.parameters.G.element_from_16_bytes(share_bytes)
            X[i + 1] = self.parameters.action.act(share, X[i])

        X[n] = self.parameters.action.act_inv(sig.g_delta, terminal)

        for i in range(n-1, sig.i_star, -1):
            share_bytes = pprf.eval(sig.punctured_key, i)
            if share_bytes is None:
                raise ValueError("punctured PRF returned bottom outside i_star")
            share = self.parameters.G.element_from_16_bytes(share_bytes)
            X[i] = self.parameters.action.act_inv(share, X[i+1])

        return X
