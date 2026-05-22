def factorint(m: int) -> dict[int, int]:
        f: dict[int, int] = {}
        d = 2
        while d * d <= m:
            while m % d == 0:
                f[d] = f.get(d, 0) + 1
                m //= d
            d = 3 if d == 2 else d + 2
        if m > 1:
            f[m] = f.get(m, 0) + 1
        return f

def prime_factors(m: int) -> list[int]:
        return list(factorint(m).keys())

def phi_prime_power(p: int, k: int) -> int:
    return (p - 1) * (p ** (k - 1))

def primitive_root_mod_odd_prime_power(p: int, k: int) -> int:
        # U(p^k) is cyclic for odd p.
        m = p ** k
        order = phi_prime_power(p, k)
        qs = prime_factors(order)
        for a in range(2, m):
            if a % p == 0:
                continue
            ok = True
            for q in qs:
                if pow(a, order // q, m) == 1:
                    ok = False
                    break
            if ok:
                return a
        raise RuntimeError(f"Failed to find primitive root modulo {p}^{k}.")
