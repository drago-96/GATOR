"""Golden regression test for the native group actions (LESS, MEDS, ALTEQ, CSIDH,
CSI-FiSh), run on the per-action modules adaptor_signature_c_<action> that the
benchmarks use. It pins down their observable behaviour, e.g. across build changes.

    python3 -m tests.golden.golden_actions generate FILE
        sample one base point per action, compute a digest over a deterministic
        sequence of group and action operations starting from it, and write FILE
    python3 -m tests.golden.golden_actions check FILE
        recompute the digests from the base points stored in FILE and compare
        (exit status 1 on any mismatch)

Per action, the digest (SHA-256) covers: the base point; group elements derived from
fixed seeds (element_from_16_bytes) and their products and inverses; a chain of
forward actions; the reverse chain with act_inv, which must return to the base point;
and act(g0*g1, x0) next to act(g0, act(g1, x0)). Everything starts from the
*deserialized* base point, so both modes compute on identical inputs. Each item is
hashed as its 8-byte little-endian length followed by its bytes.
"""

from __future__ import annotations

import hashlib
import struct
import sys
from dataclasses import dataclass

import AdaptorSignatureC as native

MASK64 = (1 << 64) - 1
GOLDEN_GAMMA = 0x9E3779B97F4A7C15


def seed(tag: int, index: int) -> bytes:
    """Deterministic 16-byte seed (two splitmix64 outputs, little-endian)."""
    state = ((tag << 32) ^ index ^ GOLDEN_GAMMA) & MASK64
    out = b""
    for _ in range(2):
        state = (state + GOLDEN_GAMMA) & MASK64
        z = state
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & MASK64
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & MASK64
        z ^= z >> 31
        out += struct.pack("<Q", z)
    return out


class Recorder:
    def __init__(self) -> None:
        self._hash = hashlib.sha256()

    def add(self, data: bytes) -> None:
        self._hash.update(struct.pack("<Q", len(data)))
        self._hash.update(data)

    def flag(self, value: bool) -> None:
        self.add(bytes([int(value)]))

    def hex(self) -> str:
        return self._hash.hexdigest()


@dataclass
class Result:
    digest: str
    roundtrip: bool  # act_inv chain returns to the base point
    compatible: bool  # act(g0*g1, x0) == act(g0, act(g1, x0))


def run(group, action, base_blob: bytes, steps: int, tag: int) -> Result:
    rec = Recorder()
    x0 = action.deserialize(base_blob)
    rec.add(action.serialize(x0))

    gs = []
    for i in range(steps):
        gs.append(group.element_from_16_bytes(seed(tag, i)))
        rec.add(group.serialize(gs[-1]))
    for i in range(steps - 1):
        rec.add(group.serialize(group.op(gs[i], gs[i + 1])))
        rec.add(group.serialize(group.inv(gs[i])))

    x = x0
    for g in gs:
        x = action.act(g, x)
        rec.add(action.serialize(x))
    y = x
    for g in reversed(gs):
        y = action.act_inv(g, y)
        rec.add(action.serialize(y))
    roundtrip = action.serialize(y) == action.serialize(x0)
    rec.flag(roundtrip)

    lhs = action.act(group.op(gs[0], gs[1]), x0)
    rhs = action.act(gs[0], action.act(gs[1], x0))
    compatible = action.serialize(lhs) == action.serialize(rhs)
    rec.flag(compatible)
    rec.add(action.serialize(lhs))
    return Result(rec.hex(), roundtrip, compatible)


def entries() -> dict:
    """name -> (group, action, steps, tag)."""
    out = {}
    for name, prefix, steps, tag in (("less", "LESS", 8, 1), ("meds", "MEDS", 8, 2),
                                     ("alteq", "ALTEQ", 8, 3)):
        group = getattr(native, prefix + "Group")()
        out[name] = (group, getattr(native, prefix + "Action")(group), steps, tag)
    csidh_group = native.CSIDHGroup()
    out["csidh"] = (csidh_group, native.CSIDHAction(csidh_group), 3, 4)
    csifish_group = native.CSIFiShGroup()
    out["csifish"] = (csifish_group, native.CSIFiShAction(csifish_group), 3, 5)
    return out


def main(argv: list[str]) -> int:
    if len(argv) != 3 or argv[1] not in ("generate", "check"):
        print(f"usage: {argv[0]} generate|check FILE", file=sys.stderr)
        return 2
    mode, path = argv[1], argv[2]
    table = entries()
    ok = True

    if mode == "generate":
        with open(path, "w") as out:
            out.write("# Golden digests of the native group actions (tests/golden/golden_actions.py).\n"
                      "# Format: action digest base_point_hex\n")
            for name in sorted(table):
                group, action, steps, tag = table[name]
                base = action.serialize(action.basepoint())
                r = run(group, action, base, steps, tag)
                ok = ok and r.roundtrip
                print(f"{name}: {r.digest} roundtrip={int(r.roundtrip)} compatible={int(r.compatible)}")
                out.write(f"{name} {r.digest} {base.hex()}\n")
        return 0 if ok else 1

    checked = set()
    with open(path) as handle:
        for line in handle:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            name, expected, base_hex = line.split()
            if name not in table:
                print(f"{name}: unknown action", file=sys.stderr)
                ok = False
                continue
            group, action, steps, tag = table[name]
            r = run(group, action, bytes.fromhex(base_hex), steps, tag)
            match = r.digest == expected
            ok = ok and match and r.roundtrip
            checked.add(name)
            print(f"{name}: {'OK  ' if match else 'DIFF'} {r.digest} "
                  f"roundtrip={int(r.roundtrip)} compatible={int(r.compatible)}")
    if checked != set(table):
        print(f"not checked: {', '.join(sorted(set(table) - checked))}", file=sys.stderr)
        ok = False
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
