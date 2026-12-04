import random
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
class TestALTEQLazyReduction(unittest.TestCase):
    """Inputs on which upstream ALTEQ's lazy reduction (a value v < 5 represented as
    v + PRIME) used to make inverses wrong: see GroupActions/ALTEQ/alteq_extensions.c."""

    n = alteq.ALTEQ_N if alteq is not None else 0
    p = alteq.ALTEQ_PRIME if alteq is not None else 0

    def setUp(self):
        self.rng = random.Random(1)

    def random_columns(self, diagonal=None, column=None):
        n, p = self.n, self.p
        cols = [self.rng.randrange(1, p) for _ in range(n * n)]
        if diagonal is not None:
            cols[column * n + column] = diagonal
        return cols

    def random_set_element(self):
        return alteq.SetElement.from_list([self.rng.randrange(self.p) for _ in range(alteq.ALTEQ_LEN)])

    def assert_inverse_round_trip(self, cols):
        g = alteq.GroupElement.from_list(cols)
        x = self.random_set_element()
        self.assertEqual(alteq.act(g, alteq.act(g.inverse(), x)).to_list(), x.to_list())
        canonical_inverse = alteq.GroupElement.from_list(g.inverse().to_list())
        self.assertEqual(alteq.act(g, alteq.act(canonical_inverse, x)).to_list(), x.to_list())

    def test_diagonal_entries_with_small_inverses(self):
        # inversionModuloP returns v + PRIME for the inverse v of 1/2, 1/3, 1/4.
        for v in (2, 3, 4):
            column = self.rng.randrange(self.n)
            cols = self.random_columns(diagonal=pow(v, -1, self.p), column=column)
            self.assert_inverse_round_trip(cols)
            # canonical form of a single factor: the columns decomposition pivots on it
            self.assertEqual(alteq.GroupElement.from_list(cols).to_list(), cols)

    def test_inverse_entries_reduced_to_small_values(self):
        # Entries -(d^-1) c of the inverse factor that the lazy reduction maps to v + PRIME.
        n, p = self.n, self.p

        def lazy_reduce(a):  # reductionModuloP(multiplicationModuloP(.)) of upstream field.c
            for _ in range(3):
                a -= p * (a >> 32)
            return a

        found = 0
        while found < 3:
            d = self.rng.randrange(2, p)
            v = self.rng.randrange(1, 5)
            c = (-v * d) % p
            if lazy_reduce((p - pow(d, -1, p)) * c) < p:
                continue
            found += 1
            column = self.rng.randrange(n)
            row = (column + 1 + self.rng.randrange(n - 1)) % n
            cols = self.random_columns(diagonal=d, column=column)
            cols[column * n + row] = c
            self.assert_inverse_round_trip(cols)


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
