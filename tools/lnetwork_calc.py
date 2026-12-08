#!/usr/bin/env python3
"""
Exact low-pass L-network (series L, shunt C) for a load, and the nearest
relay-bank codes. Used to check what the hill climb settles on.

    python lnetwork_calc.py 100 0
    python lnetwork_calc.py 30 -40 --freq 7.1e6
"""
import argparse
import cmath
import math

Z0 = 50.0
L_LSB = 0.05e-6     # must match rf_config.h
C_LSB = 10e-12
L_MAX = 127
C_MAX = 127


def zin(zl, w, l, c, side):
    zc = 1 / (1j * w * c) if c > 0 else 1e12
    zs = 1j * w * l
    if side == "C@load":
        return (zl * zc) / (zl + zc) + zs
    return ((zl + zs) * zc) / (zl + zs + zc)


def rl_db(z):
    g = abs((z - Z0) / (z + Z0))
    return -20 * math.log10(max(g, 1e-6))


def solve(zl, w):
    """Return a list of (side, L, C) exact solutions with L, C > 0."""
    out = []
    r, x = zl.real, zl.imag

    # shunt C across the load, then series L (needs parallel R >= 50)
    y = 1 / zl
    g, b = y.real, y.imag
    d = g / Z0 - g * g
    if d >= 0:
        for s in (+1, -1):
            wc = -b + s * math.sqrt(d)
            if wc <= 0:
                continue
            zp = 1 / complex(g, b + wc)
            xl = -zp.imag
            if xl > 0:
                out.append(("C@load", xl / w, wc / w))

    # series L to the load, then shunt C at the source (needs R <= 50)
    d = Z0 * r - r * r
    if d >= 0:
        xt = math.sqrt(d)                # X + wL must be positive for C > 0
        wl = xt - x
        if wl > 0:
            yp = 1 / complex(r, xt)
            wc = -yp.imag
            if wc > 0:
                out.append(("C@src", wl / w, wc / w))
    return out


def main():
    ap = argparse.ArgumentParser(description="L-network calculator")
    ap.add_argument("r", type=float, help="load resistance (ohm)")
    ap.add_argument("x", type=float, help="load reactance (ohm)")
    ap.add_argument("--freq", type=float, default=14.2e6)
    args = ap.parse_args()

    zl = complex(args.r, args.x)
    w = 2 * math.pi * args.freq
    print(f"load {zl.real:g} {zl.imag:+g}j ohm at {args.freq / 1e6:g} MHz, "
          f"unmatched RL {rl_db(zl):.1f} dB")

    sols = solve(zl, w)
    if not sols:
        print("no low-pass L-network solution")
        return

    for side, l, c in sols:
        lc = min(L_MAX, max(0, round(l / L_LSB)))
        cc = min(C_MAX, max(0, round(c / C_LSB)))
        q = rl_db(zin(zl, w, lc * L_LSB, cc * C_LSB, side))
        rng = "" if (l / L_LSB <= L_MAX and c / C_LSB <= C_MAX) else "  (outside bank range)"
        print(f"  {side:7s} L = {l * 1e6:6.3f} uH  C = {c * 1e12:7.1f} pF  "
              f"-> codes L={lc:3d} C={cc:3d}, RL {q:.1f} dB{rng}")


if __name__ == "__main__":
    main()
