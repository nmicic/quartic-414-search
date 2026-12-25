# Necessary filters for the signed 3/5 search

Scope: [search.cu](search.cu) and [u32.hpp](u32.hpp), primitive nonzero
summands, positive e, up to permutation of **only** b,c,d. Write

    e-a = 27t,  S = b+c+d = 125t,  D = b^4+c^4+d^4 = e^4-a^4.

Since 27 and 125 are coprime, the linear relation gives integral t.
Each absolute root is < e, so t > 0 and S <= 3(e-1), forcing a > 0.
Convexity gives
S^4 <= 27D and 8b^4+(S-b)^4 <= 8D for signed roots. D increases with e
at fixed t. The second left side decreases up to S/3 then increases;
keeping outer bisection endpoints within max(1-e,S-2(e-1))..e-1 is safe.

## Powers of 2 and 3

Fourth powers are 0 or 1 modulo 16 and modulo 5. For each prime 2,5
primitivity forces e a unit and exactly one unit summand. Since S is
0 mod 5, that 5-unit must be a. Thus 5 divides the entire triple.

Let k = v2(t). For k = 0 no extra restriction is needed. Otherwise a
is odd and the triple even. Factoring D gives v2(D) = k+v2(e+a)+1.
For k = 1 the halves have odd sum, hence odd fourth sum, giving
v2(D) = 4 and e+a = 4 mod 8. For k >= 2, v2(D) = k+2. Remove the
largest common 2^u from the triple: 4u <= k+2, so u < k. The reduced
sum is even, hence exactly two terms are odd. Their fourth sum with
the even term is 2 mod 16. Thus k+2 = 4u+1, i.e. k = 3 mod 4 and
u = (k+1)/4.

D = 0 mod 27. Modulo 3 the triple is either all zero or all units.
For x = r mod 3, r = +/-1, expansion gives x^4 = 4rx-3 mod 27.
If 3 divides S and all are units, they share sign r mod 3, so
4rS = 9 mod 27, i.e. S = 9r mod 27. Thus unless v3(t) = 2 all
three must be multiples of 3 in this branch. If 3 does not divide S,
the unit signs are r,r,-r with S = r mod 3. Naming the exception b
gives 4r(S-2b) = 9 mod 27, hence b = -4S mod 27, uniquely.

## Odd primes p >= 5 dividing t

Put v = v_p(t), Q = bc+cd+db and R = bcd. Expansion gives

    D = S^4 - 4S^2 Q + 2Q^2 + 4SR = 108t e^3 (mod t^2).

Thus p^v divides Q^2. Mod p the triple is the multiset of roots of
X^3-SX^2+QX-R = X^3-R.

* **p = 2 mod 3.** Cubing is injective, so all three are equal mod p
  and their sum forces zero. Then p cannot divide e, else it also
  divides a, contradicting primitivity. Hence v_p(D) = v. Remove the
  largest common p^u: 4u <= v, so the reduced sum still vanishes mod p.
  If the reduced fourth sum vanished too, the same argument would
  force another common p. Thus v = 4u. For p = 5 the initial step
  already supplies one factor of 5.
* **p = 1 mod 3, v odd.** Then p^(v+1) divides Q^2. Reducing the
  identity modulo p^(v+1) and cancelling 4t gives 125R = 27e^3 mod p.
  If p divides e, the cubic is X^3, again contradicting primitivity.
  Otherwise the roots are distinct: (3e/5) times 1,w,w^2 for a
  nontrivial cube root w of unity. No such restriction on e or b is
  assumed for even v.

For 5 | t write t = 5^(4u)h with h a unit. The reduced triple sums to
zero mod 5 with two or three units. Hence 108h e^3 = 2 or 3 mod 5,
equivalently e = +/-h mod 5. For 5 not dividing t, 625 divides D.
The roots of x^4 = (x-27)^4 mod 625 for x = e/t are 283,326,369
(substitute all three; the cubic has simple roots 3,1,4 mod 5).

## Choosing and checking b

`Plan::make` starts with common divisors of the triple, using 5 only
once toward its required power. The mod-27 offset, when used, adds
multiples of this step, which is then prime to 3. Each `split` extends
`b = offset + coeff*e (mod step)` by CRT: preserve both old residues,
set offset to zero and coeff to a root multiplier mod the new prime.

Fix at most **one** label: the mod-27 exception if 3 does not
divide t, otherwise the 3e/5 root at the last odd-valuation split
prime if present. At every other split prime keep all three choices
independently. Only with neither label may b be chosen as the signed
minimum, so b <= floor(S/3). This bound uses signed order, not magnitude.

For p not dividing t, scale the triple by 1/t. The `pair_jobs`
exclusions are reproducible by the following finite calculation:

```python
for p in (11, 29):
    sums = {(i**4 + j**4 + (125-i-j)**4) % p
            for i in range(p) for j in range(p)}
    print([x for x in range(p) if (x**4 - (x-27)**4) % p not in sums])
# e/t mod p: [2, 6] and [11, 16, 28]
```

The wheels tabulate every residue triple. Scaling all roots by the
inverse step makes b advance by one; a zero step mod p instead repeats
one bit. Finally for s = S-b and F = D-b^4, the nonnegative square
roots satisfy H^2 = (F+s^4)/2 with H = c^2+cd+d^2 and
T^2 = 4H-3s^2 = (c-d)^2. Thus (s +/- T)/2 recovers both signed roots,
even for s <= 0 or T = 0. The final gcd is over all five entries.
