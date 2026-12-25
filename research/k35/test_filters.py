"""Finite local checks for the task generator, independent of the CUDA tables."""
from itertools import product
import unittest


class Residues(unittest.TestCase):
    def test_mod_625(self):
        self.assertEqual([x for x in range(625) if (x**4-(x-27)**4)%625 == 0],
                         [283,326,369])

    def test_divided_at_five(self):
        # t=5^(4k)u. With b,c,d divided by 5^k, at least one is a unit.
        rhs = {sum(x**4 for x in triple)%5 for triple in product(range(5),repeat=3)
               if sum(triple)%5==0 and any(triple)}
        self.assertEqual(rhs,{2,3})
        for u in range(1,5):
            self.assertEqual({e for e in range(1,5) if 108*u*e**3%5 in rhs},{u,5-u})

    def test_distinguished_mod_27(self):
        for triple in product(range(27),repeat=3):
            if sum(x**4 for x in triple)%27:
                continue
            s = sum(triple)%27
            if s%3:
                self.assertEqual(sum((x+4*s)%27==0 for x in triple),1)
            elif s%9 or not s:
                self.assertTrue(all(x%3==0 for x in triple))

    def test_unit_t(self):
        for p, omitted in [(11,{2,6}), (29,{11,16,28})]:
            possible = {(x**4+y**4+(125-x-y)**4)%p for x,y in product(range(p),repeat=2)}
            self.assertEqual({e for e in range(p) if (e**4-(e-27)**4)%p not in possible},
                             omitted)

    def test_even_t(self):
        # Even triple, v2(t)=1: odd number of odd halves.
        sums = {(sum(r)%32,sum(x**4 for x in r)%32)
                for r in product(range(0,32,2),repeat=3)}
        for e,t in product(range(1,32,2),range(2,32,4)):
            a = e-27*t
            if (125*t%32,(e**4-a**4)%32) in sums:
                self.assertEqual((e+a)%8,4)


if __name__=="__main__":
    unittest.main()
