#!/usr/bin/env python3
"""Check finite CRT certificates of consecutive pure-blocked quartic heights."""
import csv
from math import gcd, isqrt

from .check import HERE, height, require
from src.common.catalog import published


def identities():
    return {e for e, *_ in published()}


def select(rows):
    # Prefer few distinct factors, then a large smallest factor. No optimality claim.
    limit=isqrt(max(rows))
    primes=[]
    for i in range(2,limit+1):
        if all(i%p for p in primes if p*p<=i):
            primes.append(i)

    def factors(n):
        for p in primes:
            if p*p>n:
                break
            if n%p==0:
                yield p
                while n%p==0:
                    n//=p
        if n>1:
            yield n

    fs={e:tuple(factors(e)) for e in rows}
    used=set()
    chosen=[]
    for e in sorted(rows,key=lambda x:(len(fs[x]),-fs[x][0],x)):
        if used.isdisjoint(fs[e]):
            chosen.append(e)
            used.update(fs[e])
    return chosen


def certificate(moduli, *, allow_shared=False):
    r,period=0,1
    for i,e in enumerate(moduli):
        g=gcd(period,e)
        require(allow_shared or g==1,("not coprime",i,e))
        require((r+i)%g==0,("incompatible CRT constraints",i,e))
        # Solve period*j = -i-r (mod e) after dividing by the shared factor.
        m=e//g
        r+=period*(((-i-r)//g)*pow(period//g,-1,m)%m)
        period*=m
    require(0<=r<period,"CRT range")
    length=len(moduli)
    count=height(length+1)
    # The proof uses density. Also exhibit one progression member, with no floats.
    for j in range(1000):
        d=r+j*period
        if d<2 or height(d-1)==height(d):
            continue
        if height(d+length)-height(d)>=count:
            require(all((d+i)%e==0 for i,e in enumerate(moduli)), "bad alignment")
            print(f"roots={length}, complete heights={count}, example j={j}, "
                  f"start bits={d.bit_length()}, period bits={period.bit_length()}")
            return
    raise ValueError("no aligned example in the first 1000 progression members")


def one_slot():
    path=HERE/"one-slot.csv"
    with path.open(newline="") as src:
        reader=csv.reader(src)
        require(next(reader)==["top","small","middle"],"certificate header")
        moduli=[]
        for row in reader:
            e,a,b=map(int,row)
            rem=e**4-a**4-b**4
            c=isqrt(isqrt(rem))
            require(0<a<=b<=c<e and c**4==rem,("bad three-term identity",e))
            moduli.append(e)
    require(len(moduli)==len(set(moduli))==95,"expected 95 distinct tops")
    certificate(moduli,allow_shared=True)


def small_control(rows):
    d=100_283_938_847_086_722
    tops=(651,4267,9137,2501,5543,353)
    require(all(e in rows and (d+i)%e==0 for i,e in enumerate(tops)), "small CRT")
    h=height(d)
    require([height(d+i)-h for i in range(-1,7)]==[-1,0,0,0,1,1,1,2],"small bands")
    print(f"control d={d}: complete heights {h} and {h+1}")


if __name__ == "__main__":
    rows = identities()
    small_control(rows)
    print("Pure powers:")
    certificate(select(rows))
    print("Pure powers plus any single auxiliary fourth power:")
    one_slot()
