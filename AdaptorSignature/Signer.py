from typing import TypeVar

from .signature_types import *
from Puncturable_PRF import pprf_native as pprf
from .helpers import *

G = TypeVar("G")
X = TypeVar("X")


class Signer():
    
    def __init__(self, parameters: Parameters):
        self.parameters = parameters

    def keyGen(self):
        action = self.parameters.action
        G = self.parameters.G
        basepoint = action.basepoint()
        sk_elements = [G.sample() for _ in range(self.parameters.s)]
        pk_elements = [action.act(sk_element, basepoint) for sk_element in sk_elements]
        return (
            SecretKey(params=self.parameters, elements=sk_elements),
            PublicKey(params=self.parameters, elements=pk_elements),
        )

    def sign(self, secret_key: SecretKey, message):
        n = self.parameters.n
        action = self.parameters.action
        G = self.parameters.G
        R = self.parameters.R
       
        if len(secret_key.elements) != self.parameters.s:
            raise ValueError("secret key element count must match params.s")
        pk = PublicKey(
            params=self.parameters,
            elements=[
                action.act(sk_element, action.basepoint())
                for sk_element in secret_key.elements
            ],
        )

        commitment = []
        sigma = []
        seeds = []

        for i in range(R):            
            (seed, X, sig) = self._sign_honest_round()
            seeds.append(seed)
            commitment.append(X)
            sigma.append(sig)

        commitment_row_hashes = [
            hash_row(row, self.parameters.action.serialize)
            for row in commitment
        ]
        commitment_hash = hash_commitment(commitment_row_hashes)
        challenge_vector = derive_challenges(
            self.parameters.PROTOCOL_ID,
            commitment_hash,
            pk.serialize(self.parameters),
            R,
            n,
            self.parameters.s,
            message,
        )

        for i in range(0, R):
            i_star, pk_star = challenge_vector[i]
            punctured_key = pprf.puncture(seeds[i], n, i_star)
            sigma[i].punctured_key = punctured_key
            sigma[i].i_star = i_star
            sigma[i].pk_star = pk_star
            sigma[i].g_delta = G.op(secret_key.elements[pk_star], sigma[i].g_delta)
        
        return Signature(row_signatures=sigma, commitment_hash=commitment_hash)
        

    def _sign_honest_round(self):
            G = self.parameters.G
            #commitment
            seed = pprf.generate_seed()
            X = [0] * (self.parameters.n + 1) #Round Commitment
            shares = [0] * (self.parameters.n)

            #first party isn't participating in the MPC protocol, its share is independent of the PPRF
            g_0 = G.sample()
            basepoint = self.parameters.action.basepoint()
            X[0] = self.parameters.action.act(g_0, basepoint)

            for i in range(self.parameters.n):
                share = pprf.eval_full(seed, self.parameters.n, i)
                shares[i] = self.parameters.G.element_from_16_bytes(share)
                X[i + 1] = self.parameters.action.act(shares[i], X[i])
            
            # Compute the response base that will be completed with sk[pk_star]
            # once the Fiat-Shamir challenge selects which public key to open.
            g_delta = G.inv(g_0)
            for i in range(self.parameters.n):
                g_delta = G.op(g_delta, G.inv(shares[i]))

            sig = RowSignature(g_0, g_delta, None, None, 0)
            return (seed, X, sig)
