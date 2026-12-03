import secrets
import time
from dataclasses import dataclass

from .signature_types import *
from Puncturable_PRF import pprf_native as pprf
from .helpers import *
from .Signer import Signer

G = TypeVar("G")
X = TypeVar("X")


@dataclass
class PresignProfile:
    total_seconds: float = 0.0
    honest_round_seconds: float = 0.0
    full_resample_count: int = 0
    cut_trials: int = 0
    hash_calls: int = 0
    accepted_i_star: int | None = None
    pprf_eval_seconds: float = 0.0
    act_seconds: float = 0.0
    act_inv_seconds: float = 0.0
    hash_seconds: float = 0.0
    hash_compute_seconds: float = 0.0
    hash_serialize_seconds: float = 0.0
    cheating_row_serialize_seconds: float = 0.0
    shuffle_seconds: float = 0.0
    puncture_seconds: float = 0.0

    def as_rows(self) -> list[tuple[str, int | float | None]]:
        return [
            ("total_seconds", self.total_seconds),
            ("honest_round_seconds", self.honest_round_seconds),
            ("full_resample_count", self.full_resample_count),
            ("cut_trials", self.cut_trials),
            ("hash_calls", self.hash_calls),
            ("accepted_i_star", self.accepted_i_star),
            ("pprf_eval_seconds", self.pprf_eval_seconds),
            ("act_seconds", self.act_seconds),
            ("act_inv_seconds", self.act_inv_seconds),
            ("hash_seconds", self.hash_seconds),
            ("hash_compute_seconds", self.hash_compute_seconds),
            ("hash_serialize_seconds", self.hash_serialize_seconds),
            ("cheating_row_serialize_seconds", self.cheating_row_serialize_seconds),
            ("shuffle_seconds", self.shuffle_seconds),
            ("puncture_seconds", self.puncture_seconds),
        ]


class Buyer(Signer):

    def _presign_cheating_round(self, instance: X, pk: PublicKey, profile: PresignProfile | None = None):
        n = self.parameters.n
        action = self.parameters.action
        G = self.parameters.G

        seed = pprf.generate_seed()

        if profile is None:
            g_0 = G.sample()
            g_delta = G.sample()
        else:
            g_0 = G.sample()
            g_delta = G.sample()

        forward = [0] * (n + 1)
        backward = [0] * (n + 1)
        shares = [None] * n
        for i in range(n):
            if profile is None:
                share_bytes = pprf.eval_full(seed, n, i)
            else:
                pprf_start = time.perf_counter()
                share_bytes = pprf.eval_full(seed, n, i)
                profile.pprf_eval_seconds += time.perf_counter() - pprf_start
            shares[i] = G.element_from_16_bytes(share_bytes)

        if profile is None:
            forward[0] = action.act(g_0, instance)
        else:
            act_start = time.perf_counter()
            forward[0] = action.act(g_0, instance)
            profile.act_seconds += time.perf_counter() - act_start
        for i in range(n):
            if profile is None:
                forward[i + 1] = action.act(shares[i], forward[i])
            else:
                act_start = time.perf_counter()
                forward[i + 1] = action.act(shares[i], forward[i])
                profile.act_seconds += time.perf_counter() - act_start

        if profile is None:
            backward[n] = action.act_inv(g_delta, pk.element)
        else:
            act_inv_start = time.perf_counter()
            backward[n] = action.act_inv(g_delta, pk.element)
            profile.act_inv_seconds += time.perf_counter() - act_inv_start
        for i in range(n-1, -1, -1):
            if profile is None:
                backward[i] = action.act_inv(shares[i], backward[i+1])
            else:
                act_inv_start = time.perf_counter()
                backward[i] = action.act_inv(shares[i], backward[i+1])
                profile.act_inv_seconds += time.perf_counter() - act_inv_start

        return (seed, g_0, g_delta, forward, backward)
    
    def presign(self, secret_key: SecretKey, message, instance: X, profile: bool = False):

        n = self.parameters.n
        action = self.parameters.action
        G = self.parameters.G
        R = self.parameters.R
        presign_profile = PresignProfile() if profile else None
        self.last_presign_profile = presign_profile
        total_start = time.perf_counter()

        if len(secret_key.elements) != self.parameters.s:
            raise ValueError("secret key element count must match params.s")
        pk = PublicKey(
            params=self.parameters,
            elements=[
                action.act(sk_element, action.basepoint())
                for sk_element in secret_key.elements
            ],
        )

        commitment = [0] * R
        commitment_row_hashes = [None] * R
        sigma = [Signature] * R
        seeds = [0] * R 
        j_star = secrets.randbelow(R)

        for k in range(R):
            
            if k == j_star:
                continue
            honest_start = time.perf_counter()
            (seeds[k], commitment[k], sigma[k]) = self._sign_honest_round()
            commitment_row_hashes[k] = hash_row(
                commitment[k],
                self.parameters.action.serialize,
                presign_profile,
            )
            if presign_profile is not None:
                presign_profile.honest_round_seconds += time.perf_counter() - honest_start
            
        #cheating round:

        while True:
            if presign_profile is not None:
                presign_profile.full_resample_count += 1
            (seed_j, g_0_j, g_delta_j, forward_j, backward_j) = self._presign_cheating_round(
                instance,
                pk,
                presign_profile,
            )
            if presign_profile is not None:
                serialize_start = time.perf_counter()
            forward_j_serialized = serialize_row(
                forward_j,
                self.parameters.action.serialize,
                presign_profile,
            )
            backward_j_serialized = serialize_row(
                backward_j,
                self.parameters.action.serialize,
                presign_profile,
            )
            forward_tree = build_commitment_row_tree(
                forward_j_serialized,
                presign_profile,
            )
            backward_tree = build_commitment_row_tree(
                backward_j_serialized,
                presign_profile,
            )
            if presign_profile is not None:
                presign_profile.cheating_row_serialize_seconds += time.perf_counter() - serialize_start

            candidate_indices = list(range(n))
            shuffle_start = time.perf_counter()
            secrets.SystemRandom().shuffle(candidate_indices)
            if presign_profile is not None:
                presign_profile.shuffle_seconds += time.perf_counter() - shuffle_start

            for i_star in candidate_indices:
                if presign_profile is not None:
                    presign_profile.cut_trials += 1
                    hash_start = time.perf_counter()
                commitment_row_hashes[j_star] = hash_serialized_cut_row(
                    forward_tree,
                    backward_tree,
                    i_star,
                    presign_profile,
                )
                commitment_hash = hash_commitment(commitment_row_hashes, presign_profile)
                challenge_vector = derive_challenges(
                    self.parameters.PROTOCOL_ID,
                    commitment_hash,
                    pk.serialize(self.parameters),
                    R,
                    n,
                    self.parameters.s,
                    message,
                    presign_profile,
                )
                if presign_profile is not None:
                    presign_profile.hash_seconds += time.perf_counter() - hash_start
                    presign_profile.hash_calls += 1

                if i_star == challenge_vector[j_star][0]:
                    break
            else:
                continue

            break
        
        seeds[j_star] = seed_j

        for k in range(R):
            if presign_profile is not None:
                puncture_start = time.perf_counter()
            i_star_k, pk_star = challenge_vector[k]
            punctured_key = pprf.puncture(seeds[k], n, i_star_k)
            if presign_profile is not None:
                presign_profile.puncture_seconds += time.perf_counter() - puncture_start
            if k == j_star:
                pk_adjustment = G.op(secret_key.elements[pk_star], G.inv(secret_key.elements[0]))
                g_delta = G.op(pk_adjustment, g_delta_j)
                cheating_sig = RowSignature(g_0_j, g_delta, punctured_key, i_star, pk_star)
                sigma[k] = cheating_sig
            else:
                sigma[k].i_star = i_star_k
                sigma[k].pk_star = pk_star
                sigma[k].punctured_key = punctured_key
                sigma[k].g_delta = G.op(secret_key.elements[pk_star], sigma[k].g_delta)

        if presign_profile is not None:
            presign_profile.accepted_i_star = i_star
            presign_profile.total_seconds = time.perf_counter() - total_start

        return Presignature(sigma, j_star, commitment_hash)

    def extract(self, sig: Signature, presignature: Presignature, instance: X, pk: PublicKey, message: str) -> G:
        
        # assert(Verifier(self.parameters).verify(sig, message, pk))
        # assert(Seller(self.parameters).preverify(pk, message, presignature, instance))

        presig = presignature.presignature
        j_star = presignature.j_star
        row_sig = sig.row_signatures
        
        """
        g' = g . b
        
        b = g^-1 . g' 

        """
        g = presig[j_star].g_0
        g_prime = row_sig[j_star].g_0
        g_inv = self.parameters.G.inv(g)
        witness = self.parameters.G.op(g_inv, g_prime)
        
        return witness
