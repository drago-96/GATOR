from .signature_types import *
from .helpers import *
import copy
from .Verifier import Verifier

class Seller(Verifier):
    
    def __init__(self, parameters: Parameters):
        super().__init__(parameters)


    def preverify(self, pk: PublicKey, message: str, presignature: Presignature, instance: X) -> bool:

        R = self.parameters.R
        #(presig, j_star) = presignature
        presig = presignature.presignature
        j_star = presignature.j_star
        if len(presig) != R or not presignature.commitment_hash or len(pk.elements) != self.parameters.s:
            return False

        commitment_row_hashes = []
        challenge_vector = [(-1, -1)] * R

        try:
            for k in range(R):
                if presig[k].pk_star is None or presig[k].pk_star < 0 or presig[k].pk_star >= self.parameters.s:
                    return False
                row = self._preverify_single_round(
                    pk.elements[presig[k].pk_star],
                    presig[k],
                    instance,
                    honest_round=k != j_star,
                )
                commitment_row_hashes.append(
                    hash_row(row, self.parameters.action.serialize)
                )
                challenge_vector[k] = (presig[k].i_star, presig[k].pk_star)

            commitment_hash = hash_commitment(commitment_row_hashes)
            if commitment_hash != presignature.commitment_hash:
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

            return challenge_prime == challenge_vector
        except Exception:
            return False

    def _preverify_single_round(self, pk: X, presig: RowSignature, instance: X, honest_round: bool):
        if honest_round:
            x_0 = self.parameters.action.act(presig.g_0, self.parameters.action.basepoint())
        else:
            x_0 = self.parameters.action.act(presig.g_0, instance)
        return self._extract_commitments(x_0, presig, pk)

    def adapt(self, witness: G, presignature: Presignature, instance: X, pk: PublicKey, message: str) -> Signature:
        
        # assert(self.preverify(pk, message, presignature, instance))
        
        presig = presignature.presignature
        j_star = presignature.j_star
        
        adapted_sig = copy.deepcopy(presig)
        adapted_sig[j_star].g_0 = self.parameters.G.op(adapted_sig[j_star].g_0, witness)
        
        return Signature(adapted_sig, presignature.commitment_hash)
        
        
