"""No-fit density benchmark for a^4+b^4+c^4+d^4=e^4, NOT an asymptotic proof.

Elsenhans & Jahnel, https://wwwuser.gwdguser.de/~jjahnel/Arbeiten/manin7a.pdf
(Conjecture 1, Lemma 13, Remarks 12 and 15, Algorithm 17, real integral p.7).
Use a=b=1 in their family. Height is e. Divide signed projective counts
(e>0) by 16*24: unordered positive rows count 1/prod(multiplicity!).
The real integral in the positive orthant before permutation division is
Gamma(5/4)^4: integrate 1/(4r^3) against d(V*r^4), r the fourth norm,
V the positive unit ball volume. Comparing to this catalog assumes omitted
zero coordinates and any exceptional loci have negligible effect.

At 2 count primitive vectors mod 16: e and exactly one summand odd,
4*8^5 / 16^4 = 2. At odd p the factor is the nonzero affine count / p^4
by smooth lifting. Here is a shortcut for the diagonal with four plus signs.
Put S(t)=sum_x exp(2 pi i t x^4/p). By orthogonality the affine count
INCLUDING zero is p^4 + sum_{t!=0} S(t)^4 S(-t)/p. For p=3 mod 4 the
fourth-power histogram equals the square histogram, so the sum vanishes
by quadratic character cancellation.

For p=1 mod 4 take a quartic character chi, z=chi(t), s=chi(-1).
By the fourth-power histogram S(t)=U+V, S(-t)=sU+V, where
U=A/z+Cz, V=Bz^2 and A,B,C are Gauss sums for chi, chi^2, chi^-1.
AC=sp, B^2=p, A^2+C^2=2Bh, h=Re J(chi,chi); see Conrad, section 2:
https://kconrad.math.uconn.edu/blurbs/gradnumthy/Gauss-Jacobi-sums.pdf
Averaging (U+V)^4(sU+V) over z leaves (6+4s)U^2 V^3 and (1+4s)U^4 V
with averages (before the coefficients) 2p^2 h and 8s p^2 h.
J is a Gaussian integer of norm p. Among chi(x(1-x)) there are (p-3)/2
real nonzero terms by J(chi^2,chi^2)=-1. Negative ones pair under x->1-x
except possibly x=1/2, whose term is (2|p)=s. Thus h=(p-3)/2-(1-s)
mod 4, i.e. -1 mod 4. This specifies the signed odd part of p=h^2+k^2.
"""

from math import exp, fsum, gamma, isqrt, log1p


def direct(modulus):
    """Cyclic convolution, with all nonprimitive vectors removed."""
    hist = [0] * modulus
    for x in range(modulus):
        hist[pow(x, 4, modulus)] += 1
    counts = hist
    for _ in range(3):
        counts = [sum(n * counts[i - j] for j, n in enumerate(hist)) for i in range(modulus)]
    excluded = 8**5 if modulus == 16 else 1
    return sum(a * b for a, b in zip(counts, hist)) - excluded


def factors(limit):
    prime = bytearray([1]) * (limit + 1)
    for p in range(2, isqrt(limit) + 1):
        if prime[p]:
            prime[p * p :: p] = bytes((limit - p * p) // p + 1)
    odd = {}
    for k in range(2, isqrt(limit) + 1, 2):
        for h in range(1, isqrt(limit - k * k) + 1, 2):
            p = h * h + k * k
            if prime[p]:
                odd[p] = h if h % 4 == 3 else -h

    yield 16, 4 * 8**5
    for p in range(3, limit + 1, 2):
        if prime[p]:
            correction = 0
            if p % 4 == 1:
                mult = 60 if p % 8 == 1 else 28
                correction = mult * odd[p] * p * (p - 1)
            yield p, p**4 - 1 + correction


if __name__ == "__main__":
    logs = []
    for modulus, count in factors(1_000_000):
        if modulus <= 113 and count != direct(modulus):
            raise ValueError(f"Local count failed mod {modulus}")
        scale = modulus**4
        logs.append(log1p((count - scale) / scale))
        if modulus in (997, 9973, 99991, 999983):
            c = gamma(1.25) ** 4 / 24 * exp(fsum(logs))
            print(f"p <= {modulus}: C={c:.10f}, 10M*C={1e7 * c:.2f}, 20M*C={2e7 * c:.2f}")
