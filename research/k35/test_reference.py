#!/usr/bin/env python3
"""Self-contained checks; neither the catalog nor the solver is needed."""
from itertools import permutations, product
import unittest

if __package__:
    from . import reference as ref
else:
    import reference as ref


class ReconstructionTests(unittest.TestCase):
    def test_seed_all_placements(self):
        a, b, c, d, e = ref.MR_SEED
        self.assertLess(c + d, 0)
        for x, y, z in permutations((b, c, d)):
            t, pair = ref.verify(a, x, y, z, e)
            self.assertEqual(t, 28356175873229632450004424404026645996757403)
            self.assertEqual(pair.H, y*y + y*z + z*z)
            self.assertEqual(pair.T, abs(y - z))
            self.assertEqual((pair.c, pair.d), (max(y, z), min(y, z)))
            self.assertEqual(pair, ref.reconstruct(e, t, x))

    def test_signed_small_pairs(self):
        for c, d in product(range(-7, 8), repeat=2):
            pair = ref.recover_pair(c + d, c**4 + d**4)
            self.assertEqual((pair.c, pair.d), (max(c, d), min(c, d)))

    def test_invalid_radicands(self):
        # Half-integral, negative and nonsquare H^2; negative and nonsquare T^2.
        for s, fourths in ((0, 1), (0, -2), (0, 4), (5, 23), (0, 8)):
            with self.subTest(s=s, fourths=fourths), self.assertRaises(ValueError):
                ref.recover_pair(s, fourths)

    def test_bad_tuples(self):
        a, b, c, d, e = ref.MR_SEED
        with self.assertRaisesRegex(ValueError, "signed"):
            ref.verify(a, b, c, -d, e)
        with self.assertRaisesRegex(ValueError, "fourth-power"):
            ref.verify(a, b, c + 1, d - 1, e)
        with self.assertRaisesRegex(ValueError, "primitive"):
            ref.verify(*(2*x for x in ref.MR_SEED))
        with self.assertRaises(ValueError):
            ref.verify(1, 0, 0, 0, 1)
        with self.assertRaises(ValueError):
            ref.reconstruct(e, 0, b)

    def test_unsigned_catalog(self):
        a, b, c, d, e = ref.MR_SEED
        row = (*sorted(map(abs, (a, b, c, d))), e)
        self.assertEqual(list(ref.signed_matches(row)), [(a, d, c, b, e)])
        self.assertEqual(list(ref.signed_matches((30, 120, 272, 315, 353))), [])


def passes_odd_trial(n):
    while n % 2 == 0:
        n //= 2
    p = 3
    while p*p <= n:
        v = 0
        while n % p == 0:
            n //= p
            v += 1
        if p % 3 == 2 and v % 4:
            return False
        p += 2
    return n % 3 != 2


class CountTests(unittest.TestCase):
    def test_holder_by_exhaustion(self):
        allowed = set()
        for e in range(1, 1001):
            for t in range(1, 2*e // 27 + 1):
                if 27*(e**4 - (e - 27*t)**4) >= (125*t)**4:
                    allowed.add(t)
            self.assertEqual(set(range(1, ref.holder_limit(e) + 1)), allowed)

    def test_odd_exponents(self):
        keep = ref.odd_prime_sieve(5**8)
        for t in range(1, 20_001):
            self.assertEqual(keep[t], passes_odd_trial(t), t)
        for v in range(9):
            self.assertEqual(keep[5**v], v % 4 == 0)
        self.assertFalse(keep[5 * 11**4])
        self.assertFalse(keep[5**4 * 11])

    def test_counts_100m(self):
        limit, groups = ref.t_counts(100_000_000)
        self.assertEqual(limit, 1_790_219)
        # Independently counted by trial division of each odd part.
        self.assertEqual(groups, {
            0: (895110, 217087), 1: (447555, 111352), 3: (111889, 29412),
            7: (6993, 2101), 11: (437, 159), 15: (27, 13), 19: (2, 2),
        })
        self.assertEqual(sum(n for n, _ in groups.values()), 1_462_013)
        self.assertEqual(sum(n for _, n in groups.values()), 360_126)


if __name__ == "__main__":
    unittest.main()
