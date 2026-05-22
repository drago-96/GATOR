# import _hashlib
from dataclasses import dataclass
from hashlib import sha256
import time
from typing import Any, Callable, Iterable, List, Optional, Sequence, TypeVar

G = TypeVar("G")
X = TypeVar("X")

# sha256 = _hashlib.openssl_sha256

HASH_DIGEST_SIZE = 32


@dataclass
class CommitmentRowTree:
    row_len: int
    leaf_count: int
    nodes: list[bytes]

    def root(self) -> bytes:
        if len(self.nodes) <= 1:
            raise ValueError("Merkle tree is empty")
        return self.nodes[1]


def _validate_challenge_inputs(
    PROTOCOL_ID: bytes,
    R: int,
    n: int,
    s: int,
    message: str,
) -> None:
    if not isinstance(PROTOCOL_ID, (bytes, bytearray)) or len(PROTOCOL_ID) == 0:
        raise ValueError("PROTOCOL_ID must be non-empty bytes")

    if not isinstance(message, str):
        raise ValueError("message must be a string")
    if not isinstance(R, int) or R <= 0:
        raise ValueError("R must be a positive int")
    if not isinstance(n, int) or n <= 0:
        raise ValueError("n must be a positive int")
    if not isinstance(s, int) or s <= 0:
        raise ValueError("s must be a positive int")


def _add_profile_seconds(profile: Any, attr: str, seconds: float) -> None:
    if profile is not None:
        setattr(profile, attr, getattr(profile, attr, 0.0) + seconds)


def _profiled_hash_update(hasher: Any, payload: bytes, profile: Any = None) -> None:
    if profile is None:
        hasher.update(payload)
        return

    start = time.perf_counter()
    hasher.update(payload)
    _add_profile_seconds(profile, "hash_compute_seconds", time.perf_counter() - start)


def _profiled_hash_digest(hasher: Any, profile: Any = None) -> bytes:
    if profile is None:
        return hasher.digest()

    start = time.perf_counter()
    digest = hasher.digest()
    _add_profile_seconds(profile, "hash_compute_seconds", time.perf_counter() - start)
    return digest


def _encode_challenge_element(
    value: X,
    serialize_element: Optional[Callable[[X], bytes]],
    profile: Any = None,
) -> bytes:
    start = time.perf_counter() if profile is not None else None

    if serialize_element is not None:
        data = serialize_element(value)
        if not isinstance(data, bytes):
            raise TypeError("serialize_element must return bytes")
        if profile is not None:
            _add_profile_seconds(profile, "hash_serialize_seconds", time.perf_counter() - start)
        return data

    if isinstance(value, bytes):
        if profile is not None:
            _add_profile_seconds(profile, "hash_serialize_seconds", time.perf_counter() - start)
        return value
    if isinstance(value, bytearray):
        data = bytes(value)
        if profile is not None:
            _add_profile_seconds(profile, "hash_serialize_seconds", time.perf_counter() - start)
        return data
    if isinstance(value, int):
        data = str(value).encode("ascii")
        if profile is not None:
            _add_profile_seconds(profile, "hash_serialize_seconds", time.perf_counter() - start)
        return data

    to_bytes = getattr(value, "to_bytes", None)
    if callable(to_bytes):
        data = to_bytes()
        if isinstance(data, bytes):
            if profile is not None:
                _add_profile_seconds(profile, "hash_serialize_seconds", time.perf_counter() - start)
            return data

    data = repr(value).encode("utf-8")
    if profile is not None:
        _add_profile_seconds(profile, "hash_serialize_seconds", time.perf_counter() - start)
    return data


def _update_tagged(hasher: Any, tag: bytes, payload: bytes, profile: Any = None) -> None:
    _profiled_hash_update(hasher, tag, profile)
    _profiled_hash_update(hasher, len(payload).to_bytes(4, "big"), profile)
    _profiled_hash_update(hasher, payload, profile)


def _hash_digest(hasher: Any, profile: Any = None) -> bytes:
    digest = _profiled_hash_digest(hasher, profile)
    if len(digest) != HASH_DIGEST_SIZE:
        raise ValueError("SHA-256 digest size was not 32 bytes")
    return digest


def _challenge_scalar_from_digest(
    base_digest: bytes,
    counter: int,
    modulus: int,
    profile: Any = None,
) -> int:
    payload = base_digest + counter.to_bytes(4, "big")
    if profile is None:
        h = sha256(payload).digest()
    else:
        start = time.perf_counter()
        h = sha256(payload).digest()
        _add_profile_seconds(profile, "hash_compute_seconds", time.perf_counter() - start)
    return int.from_bytes(h, "big") % modulus


def _challenge_vector_from_digest(
    base_digest: bytes,
    R: int,
    n: int,
    s: int,
    profile: Any = None,
) -> List[tuple[int, int]]:
    out: List[tuple[int, int]] = []
    counter = 0

    while len(out) < R:
        i_star = _challenge_scalar_from_digest(base_digest, counter, n, profile)
        counter += 1
        pk_star = _challenge_scalar_from_digest(base_digest, counter, s, profile)
        counter += 1
        out.append((i_star, pk_star))

    return out


def _next_power_of_two_at_least_one(n: int) -> int:
    out = 1
    while out < n:
        out *= 2
    return out


def _hash_leaf(index: int, payload: bytes, profile: Any = None) -> bytes:
    h = sha256()
    _profiled_hash_update(h, b"commitment_leaf_merkle_v1", profile)
    _update_tagged(h, b"i", index.to_bytes(8, "big", signed=False), profile)
    _update_tagged(h, b"x", payload, profile)
    return _hash_digest(h, profile)


def _hash_pad_leaf(index: int, profile: Any = None) -> bytes:
    h = sha256()
    _profiled_hash_update(h, b"commitment_pad_leaf_merkle_v1", profile)
    _update_tagged(h, b"i", index.to_bytes(8, "big", signed=False), profile)
    return _hash_digest(h, profile)


def _hash_node(left: bytes, right: bytes, profile: Any = None) -> bytes:
    h = sha256()
    _profiled_hash_update(h, b"commitment_node_merkle_v1", profile)
    _update_tagged(h, b"L", left, profile)
    _update_tagged(h, b"R", right, profile)
    return _hash_digest(h, profile)


def _hash_row_tree_root(row_len: int, root: bytes, profile: Any = None) -> bytes:
    h = sha256()
    _profiled_hash_update(h, b"commitment_row_merkle_v1", profile)
    _update_tagged(h, b"row_len", row_len.to_bytes(8, "big", signed=False), profile)
    _update_tagged(h, b"root", root, profile)
    return _profiled_hash_digest(h, profile)


def serialize_row(
    row: Sequence[X],
    serialize_element: Optional[Callable[[X], bytes]] = None,
    profile: Any = None,
) -> list[bytes]:
    return [
        _encode_challenge_element(x, serialize_element, profile)
        for x in row
    ]


def build_commitment_row_tree(
    row_serialized: Sequence[bytes],
    profile: Any = None,
) -> CommitmentRowTree:
    row_len = len(row_serialized)
    leaf_count = _next_power_of_two_at_least_one(row_len)
    nodes = [b""] * (2 * leaf_count)

    for i in range(leaf_count):
        if i < row_len:
            payload = row_serialized[i]
            if not isinstance(payload, bytes):
                raise TypeError("serialized row entries must be bytes")
            nodes[leaf_count + i] = _hash_leaf(i, payload, profile)
        else:
            nodes[leaf_count + i] = _hash_pad_leaf(i, profile)

    for i in range(leaf_count - 1, 0, -1):
        nodes[i] = _hash_node(nodes[2 * i], nodes[2 * i + 1], profile)

    return CommitmentRowTree(row_len=row_len, leaf_count=leaf_count, nodes=nodes)


def hash_serialized_row(row_serialized: Sequence[bytes], profile: Any = None) -> bytes:
    tree = build_commitment_row_tree(row_serialized, profile)
    return _hash_row_tree_root(tree.row_len, tree.root(), profile)


def hash_row(
    row: Sequence[X],
    serialize_element: Optional[Callable[[X], bytes]] = None,
    profile: Any = None,
) -> bytes:
    return hash_serialized_row(serialize_row(row, serialize_element, profile), profile)


def _validate_cut_trees(
    forward_tree: CommitmentRowTree,
    backward_tree: CommitmentRowTree,
    i_star: int,
) -> None:
    if forward_tree.row_len != backward_tree.row_len:
        raise ValueError("Merkle cut trees have different row lengths")
    if forward_tree.leaf_count != backward_tree.leaf_count:
        raise ValueError("Merkle cut trees have different leaf counts")
    if len(forward_tree.nodes) != len(backward_tree.nodes):
        raise ValueError("Merkle cut trees have different node counts")
    if forward_tree.row_len < 2:
        raise ValueError("Merkle cut row is too short")
    if i_star < 0 or i_star >= forward_tree.row_len - 1:
        raise ValueError("Merkle cut i_star out of range")


def _mixed_cut_root(
    forward_tree: CommitmentRowTree,
    backward_tree: CommitmentRowTree,
    node: int,
    lo: int,
    hi: int,
    split: int,
    profile: Any = None,
) -> bytes:
    if hi <= split:
        return forward_tree.nodes[node]
    if lo >= split:
        return backward_tree.nodes[node]

    mid = lo + (hi - lo) // 2
    left = _mixed_cut_root(forward_tree, backward_tree, 2 * node, lo, mid, split, profile)
    right = _mixed_cut_root(forward_tree, backward_tree, 2 * node + 1, mid, hi, split, profile)
    return _hash_node(left, right, profile)


def hash_serialized_cut_row(
    forward_tree: CommitmentRowTree,
    backward_tree: CommitmentRowTree,
    i_star: int,
    profile: Any = None,
) -> bytes:
    _validate_cut_trees(forward_tree, backward_tree, i_star)
    split = i_star + 1
    root = _mixed_cut_root(
        forward_tree,
        backward_tree,
        1,
        0,
        forward_tree.leaf_count,
        split,
        profile,
    )
    return _hash_row_tree_root(forward_tree.row_len, root, profile)


def hash_commitment(row_hashes: Sequence[bytes], profile: Any = None) -> bytes:
    h = sha256()
    _profiled_hash_update(h, b"commitment", profile)
    _update_tagged(h, b"rows", len(row_hashes).to_bytes(4, "big"), profile)
    for row_hash in row_hashes:
        if not isinstance(row_hash, bytes):
            raise TypeError("row hashes must be bytes")
        _update_tagged(h, b"row_hash", row_hash, profile)
    return _profiled_hash_digest(h, profile)


def derive_challenges_from_serialized_inputs(
    PROTOCOL_ID: bytes,
    R: int,
    n: int,
    s: int,
    commitment_hash: bytes,
    pk_serialized: bytes,
    message: str,
    profile: Any = None,
) -> List[tuple[int, int]]:
    _validate_challenge_inputs(PROTOCOL_ID, R, n, s, message)
    if not isinstance(commitment_hash, bytes) or len(commitment_hash) != HASH_DIGEST_SIZE:
        raise ValueError("commitment hash must be 32 bytes")

    base = sha256()
    _update_tagged(base, b"proto", bytes(PROTOCOL_ID), profile)
    _update_tagged(base, b"R", R.to_bytes(8, "big", signed=False), profile)
    _update_tagged(base, b"n", n.to_bytes(8, "big", signed=False), profile)
    _update_tagged(base, b"s", s.to_bytes(8, "big", signed=False), profile)
    _update_tagged(base, b"msg", message.encode("utf-8"), profile)
    _update_tagged(base, b"commitment_hash", commitment_hash, profile)
    _update_tagged(base, b"pk", pk_serialized, profile)
    return _challenge_vector_from_digest(_profiled_hash_digest(base, profile), R, n, s, profile)


def derive_challenges(
    PROTOCOL_ID: bytes,
    commitment_hash: bytes,
    pk_serialized: bytes,
    R: int,
    n: int,
    s: int,
    message: str,
    profile: Any = None,
) -> List[tuple[int, int]]:
    return derive_challenges_from_serialized_inputs(
        PROTOCOL_ID,
        R,
        n,
        s,
        commitment_hash,
        pk_serialized,
        message,
        profile,
    )


def hash_to_range_1_to_n(
    elems: Iterable[Any],
    message: str,
    pk: Any,
    n: int,
    protocol_version: str = "MPCitHAdaptorSignature-v1",
) -> int:
    """
    Deterministically hash (protocol_version, elems (ordered), message, pk)
    to an integer in {1, ..., n}, with domain separation.

    Assumes elems and pk have stable string representations (e.g., ints).
    """
    if not isinstance(n, int) or n <= 0:
        raise ValueError("n must be a positive integer")

    if not isinstance(message, str):
        raise ValueError("message must be a string")

    if not isinstance(protocol_version, str) or not protocol_version:
        raise ValueError("protocol_version must be a non-empty string")

    h = sha256()

    def upd(tag: bytes, payload: bytes) -> None:
        # tag + length-prefixing to avoid ambiguity
        h.update(tag)
        h.update(len(payload).to_bytes(4, "big"))
        h.update(payload)

    upd(b"proto", protocol_version.encode("utf-8"))
    upd(b"msg", message.encode("utf-8"))

    # ordered elems
    h.update(b"elems")
    count = 0
    for e in elems:
        s = str(e).encode("utf-8")
        upd(b"e", s)
        count += 1
    upd(b"elems_count", count.to_bytes(4, "big"))

    # pk
    upd(b"pk", str(pk).encode("utf-8"))

    digest = h.digest()
    x = int.from_bytes(digest, "big") % n
    return x + 1
