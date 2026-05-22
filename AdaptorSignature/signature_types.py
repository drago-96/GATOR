from __future__ import annotations

from dataclasses import dataclass
import struct

from typing import Any, ClassVar, Generic, Optional, TypeVar

from GroupActions.group_action import GroupAction
from GroupActions.group import Group


class SecretKeyError(Exception):
    pass


G = TypeVar("G")
X = TypeVar("X")


def _deserialize_action_element(params: "Parameters[Any, X]", data: bytes) -> X:
    action_deserialize = getattr(params.action, "deserialize", None)
    if callable(action_deserialize):
        return action_deserialize(data)

    basepoint = params.action.basepoint()
    class_deserialize = getattr(type(basepoint), "deserialize", None)
    if callable(class_deserialize):
        return class_deserialize(data)

    class_from_bytes = getattr(type(basepoint), "from_bytes", None)
    if callable(class_from_bytes):
        return class_from_bytes(data)

    if isinstance(basepoint, int):
        return int.from_bytes(data, "big", signed=False)  # type: ignore[return-value]

    raise TypeError("action elements do not provide a deserializer")


@dataclass(frozen=True)
class SecretKey(Generic[G]):
    VERSION: ClassVar[int] = 1
    MAGIC: ClassVar[bytes] = b"ASKY"

    params: "Parameters[G, Any]"
    elements: list[G]

    def __post_init__(self) -> None:
        if self.params is None:
            raise SecretKeyError("params must be provided")
        if len(self.elements) != self.params.s:
            raise SecretKeyError("secret key element count must match params.s")
        if not self.elements:
            raise SecretKeyError("secret key must contain at least one element")
        for element in self.elements:
            if not self.params.G.is_member(element):
                raise SecretKeyError("secret key element is not a member of the parameter group")

    @property
    def element(self) -> G:
        return self.elements[0]

    def to_bytes(self) -> bytes:
        return self.serialize()

    def serialize(self, params: Optional["Parameters[G, Any]"] = None) -> bytes:
        params = self.params if params is None else params
        if len(self.elements) != params.s:
            raise SecretKeyError("secret key element count must match params.s")

        out = bytearray(self.MAGIC)
        out.extend(struct.pack(">BQ", self.VERSION, len(self.elements)))
        for element in self.elements:
            group_blob = params.G.serialize(element)
            out.extend(struct.pack(">Q", len(group_blob)))
            out.extend(group_blob)
        return bytes(out)

    @classmethod
    def from_bytes(cls, data: bytes, params: "Parameters[G, Any]") -> "SecretKey[G]":
        return cls.deserialize(data, params)

    @classmethod
    def deserialize(cls, data: bytes, params: "Parameters[G, Any]") -> "SecretKey[G]":
        if len(data) < 13:
            raise SecretKeyError("Invalid serialized length")
        if data[:4] != cls.MAGIC:
            raise SecretKeyError("Invalid secret key magic")
        version = data[4]
        if version != cls.VERSION:
            raise SecretKeyError("Unsupported version")

        (count,) = struct.unpack(">Q", data[5:13])
        if count != params.s:
            raise SecretKeyError("Serialized secret key count does not match params.s")
        offset = 13
        elements = []
        for _ in range(count):
            if len(data) - offset < 8:
                raise SecretKeyError("Truncated secret key element length")
            (element_len,) = struct.unpack(">Q", data[offset:offset + 8])
            offset += 8
            if element_len > len(data) - offset:
                raise SecretKeyError("Truncated secret key element")
            elements.append(params.G.deserialize(data[offset:offset + element_len]))
            offset += element_len
        if offset != len(data):
            raise SecretKeyError("secret key has trailing bytes")
        return cls(params=params, elements=elements)


@dataclass(frozen=True)
class PublicKey(Generic[X]):
    VERSION: ClassVar[int] = 1
    MAGIC: ClassVar[bytes] = b"APKY"

    params: "Parameters[Any, X]"
    elements: list[X]

    def __post_init__(self) -> None:
        if self.params is None:
            raise ValueError("params must be provided")
        if len(self.elements) != self.params.s:
            raise ValueError("public key element count must match params.s")
        if not self.elements:
            raise ValueError("public key must contain at least one element")

    @property
    def element(self) -> X:
        return self.elements[0]

    def to_bytes(self) -> bytes:
        return self.serialize()

    def serialize(self, params: Optional["Parameters[Any, X]"] = None) -> bytes:
        params = self.params if params is None else params
        if len(self.elements) != params.s:
            raise ValueError("public key element count must match params.s")

        out = bytearray(self.MAGIC)
        out.extend(struct.pack(">BQ", self.VERSION, len(self.elements)))
        serialize_public_key_element = getattr(
            params.action,
            "serialize_public_key_element",
            params.action.serialize,
        )
        for element in self.elements:
            element_blob = serialize_public_key_element(element)
            out.extend(struct.pack(">Q", len(element_blob)))
            out.extend(element_blob)
        return bytes(out)

    @classmethod
    def from_bytes(cls, data: bytes, params: "Parameters[Any, X]") -> "PublicKey[X]":
        return cls.deserialize(data, params)

    @classmethod
    def deserialize(cls, data: bytes, params: "Parameters[Any, X]") -> "PublicKey[X]":
        if len(data) < 13:
            raise ValueError("Invalid serialized public key length")
        if data[:4] != cls.MAGIC:
            raise ValueError("Invalid public key magic")
        version = data[4]
        if version != cls.VERSION:
            raise ValueError("Unsupported public key version")

        (count,) = struct.unpack(">Q", data[5:13])
        if count != params.s:
            raise ValueError("Serialized public key count does not match params.s")
        offset = 13
        elements = []
        for _ in range(count):
            if len(data) - offset < 8:
                raise ValueError("Truncated public key element length")
            (element_len,) = struct.unpack(">Q", data[offset:offset + 8])
            offset += 8
            if element_len > len(data) - offset:
                raise ValueError("Truncated public key element")
            elements.append(_deserialize_action_element(params, data[offset:offset + element_len]))
            offset += element_len
        if offset != len(data):
            raise ValueError("public key has trailing bytes")
        return cls(params=params, elements=elements)


@dataclass(frozen=True)
class Parameters(Generic[G, X]):
    """
    Public parameters for the scheme.

    Fields:
      - n: PRF expansion length parameter
      - action: GroupAction instance
      - G: group instance (must match action.group())
      - R: number of rounds
      - s: number of public key set elements
    """
    PROTOCOL_ID = b"MPCitH-AS-FS-v1"
    n: int
    action: "GroupAction[G, X]"
    G: "Group[G]"
    R: int
    s: int = 1
    def __post_init__(self) -> None:
        if not isinstance(self.n, int) or self.n <= 0:
            raise ValueError("n must be a positive integer")
        if not isinstance(self.s, int) or self.s <= 0:
            raise ValueError("s must be a positive integer")

        if self.action.group() is not self.G:
            raise ValueError("G must match action.group()")

@dataclass
class RowSignature(Generic[G]):
    g_0: Optional[G] = None
    g_delta: Optional[G] = None
    punctured_key: Optional[Any] = None
    i_star: Optional[int] = None
    pk_star: Optional[int] = 0


@dataclass
class Signature(Generic[G]):
    row_signatures: list[RowSignature[G]]
    commitment_hash: Optional[bytes] = None


@dataclass
class Presignature(Generic[G]):
    presignature: list[RowSignature[G]]
    j_star: int
    commitment_hash: Optional[bytes] = None
