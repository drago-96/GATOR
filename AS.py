from __future__ import annotations

import argparse
import json
import math
import struct
import time
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path
from typing import Any, Callable

from AdaptorSignature.Buyer import Buyer as PythonBuyer
from AdaptorSignature.Seller import Seller as PythonSeller
from AdaptorSignature.Signer import Signer as PythonSigner
from AdaptorSignature.Verifier import Verifier as PythonVerifier
from AdaptorSignature.signature_types import (
    Parameters as PythonParameters,
    Presignature as PythonPresignature,
    PublicKey as PythonPublicKey,
    RowSignature as PythonRowSignature,
    SecretKey as PythonSecretKey,
    Signature as PythonSignature,
)
from GroupActions.ZpStar import DEFAULT_ZPSTAR_PRIME

try:
    from AdaptorSignatureC import (
        ALTEQParameters,
        ALTEQBuyer,
        ALTEQPresignature,
        ALTEQPublicKey,
        ALTEQRowSignature,
        ALTEQSecretKey,
        ALTEQSeller,
        ALTEQSignature,
        ALTEQSigner,
        ALTEQVerifier,
        CSIDHParameters,
        CSIDHBuyer,
        CSIDHPresignature,
        CSIDHPublicKey,
        CSIDHRowSignature,
        CSIDHSecretKey,
        CSIDHSeller,
        CSIDHSignature,
        CSIDHSigner,
        CSIDHVerifier,
        CSIFiShParameters,
        CSIFiShBuyer,
        CSIFiShPresignature,
        CSIFiShPublicKey,
        CSIFiShRowSignature,
        CSIFiShSecretKey,
        CSIFiShSeller,
        CSIFiShSignature,
        CSIFiShSigner,
        CSIFiShVerifier,
        LESSParameters,
        LESSBuyer,
        LESSPresignature,
        LESSPublicKey,
        LESSRowSignature,
        LESSSecretKey,
        LESSSeller,
        LESSSignature,
        LESSSigner,
        LESSVerifier,
        MEDSParameters,
        MEDSBuyer,
        MEDSPresignature,
        MEDSPublicKey,
        MEDSRowSignature,
        MEDSSecretKey,
        MEDSSeller,
        MEDSSignature,
        MEDSSigner,
        MEDSVerifier,
        ZpStarParameters,
        ZpStarBuyer,
        ZpStarPresignature,
        ZpStarPublicKey,
        ZpStarRowSignature,
        ZpStarSecretKey,
        ZpStarSeller,
        ZpStarSignature,
        ZpStarSigner,
        ZpStarVerifier,
    )

    _NATIVE_IMPORT_ERROR: Exception | None = None
except Exception as exc:
    _NATIVE_IMPORT_ERROR = exc


ACTION_NAMES = ("zpstar", "meds", "less", "alteq", "csidh", "csifish")
IMPL_TYPES = ("native", "python")
ZPSTAR_PRIME = DEFAULT_ZPSTAR_PRIME
STANDARD_PARAMS_PATH = Path(__file__).resolve().with_name("standard_params.json")


@dataclass(frozen=True)
class SelectedClasses:
    action_name: str
    impl_type: str
    Parameters: type
    Signer: type
    Verifier: type
    Buyer: type
    Seller: type
    make_parameters: Callable[..., Any]


@dataclass(frozen=True)
class StandardParameterChoice:
    action: str
    s: int
    n: int
    R: int

    @property
    def n_exponent(self) -> int:
        return int(math.log2(self.n))


def select_classes(action_name: str, impl_type: str) -> SelectedClasses:
    action_name = _normalize_action(action_name)
    impl_type = impl_type.lower()
    if impl_type not in IMPL_TYPES:
        raise ValueError(f"unsupported implementation type {impl_type!r}")

    if impl_type == "python":
        return SelectedClasses(
            action_name=action_name,
            impl_type=impl_type,
            Parameters=PythonParameters,
            Signer=PythonSigner,
            Verifier=PythonVerifier,
            Buyer=PythonBuyer,
            Seller=PythonSeller,
            make_parameters=_PYTHON_PARAMETER_FACTORIES[action_name],
        )

    if _NATIVE_IMPORT_ERROR is not None:
        raise ImportError("native adaptor-signature module is not available") from _NATIVE_IMPORT_ERROR

    parameters_cls, signer_cls, verifier_cls, buyer_cls, seller_cls = _NATIVE_CLASSES[action_name]
    return SelectedClasses(
        action_name=action_name,
        impl_type=impl_type,
        Parameters=parameters_cls,
        Signer=signer_cls,
        Verifier=verifier_cls,
        Buyer=buyer_cls,
        Seller=seller_cls,
        make_parameters=_NATIVE_PARAMETER_FACTORIES[action_name],
    )


def make_parameters(
    action_name: str,
    impl_type: str,
    *,
    n: int | None = None,
    R: int | None = None,
    s: int | None = None,
) -> Any:
    selected = select_classes(action_name, impl_type)
    if n is None and R is None and has_standard_parameters(selected.action_name, 1 if s is None else s):
        return make_standard_parameters(selected.action_name, impl_type, s=1 if s is None else s)

    defaults = _default_parameters(selected.action_name)
    return selected.make_parameters(
        n=defaults["n"] if n is None else n,
        R=defaults["R"] if R is None else R,
        s=defaults["s"] if s is None else s,
    )


def make_standard_parameters(action_name: str, impl_type: str = "native", *, s: int = 1) -> Any:
    selected = select_classes(action_name, impl_type)
    choice = standard_parameter_choice(selected.action_name, s)
    return selected.make_parameters(n=choice.n, R=choice.R, s=choice.s)


def run_protocol(
    action_name: str,
    impl_type: str,
    *,
    n: int | None = None,
    R: int | None = None,
    s: int | None = None,
    message: str = "hello adaptor signature",
) -> dict[str, Any]:
    selected = select_classes(action_name, impl_type)
    parameters = make_parameters(action_name, impl_type, n=n, R=R, s=s)
    buyer = selected.Buyer(parameters)
    seller = selected.Seller(parameters)
    group = _group(parameters)
    times: dict[str, float] = {}

    keypair, times["keygen"] = _time_call(buyer.keyGen)
    sk, pk = keypair

    witness = group.sample()
    instance = parameters.action.act(witness, parameters.action.basepoint())

    presignature, times["presign"] = _time_call(buyer.presign, sk, message, instance)
    preverify_ok, times["preverify"] = _time_call(
        seller.preverify,
        pk,
        message,
        presignature,
        instance,
    )
    if not preverify_ok:
        raise RuntimeError("presignature preverification failed")

    adapted_signature, times["adapt"] = _time_call(
        seller.adapt,
        witness,
        presignature,
        instance,
        pk,
        message,
    )
    extracted_witness, times["extract"] = _time_call(
        buyer.extract,
        adapted_signature,
        presignature,
        instance,
        pk,
        message,
    )
    if not _group_equal(group, witness, extracted_witness):
        raise RuntimeError("extracted witness does not match the original witness")

    sizes = {
        "secret_key": serialized_size(sk, parameters, "secret_key"),
        "public_key": serialized_size(pk, parameters, "public_key"),
        "witness": serialized_size(witness, parameters, "group_element"),
        "instance": serialized_size(instance, parameters, "set_element"),
        "presignature": serialized_size(presignature, parameters, "presignature"),
        "adapted_signature": serialized_size(adapted_signature, parameters, "signature"),
        "extracted_witness": serialized_size(extracted_witness, parameters, "group_element"),
    }

    return {
        "flow": "adaptor",
        "action": selected.action_name,
        "impl_type": selected.impl_type,
        "n": parameters.n,
        "R": parameters.R,
        "s": parameters.s,
        "times": times,
        "total_seconds": sum(times.values()),
        "sizes": sizes,
    }


def run_base_signature_scheme(
    action_name: str,
    impl_type: str,
    *,
    n: int | None = None,
    R: int | None = None,
    s: int | None = None,
    message: str = "hello adaptor signature",
) -> dict[str, Any]:
    selected = select_classes(action_name, impl_type)
    parameters = make_parameters(action_name, impl_type, n=n, R=R, s=s)
    signer = selected.Signer(parameters)
    verifier = selected.Verifier(parameters)
    times: dict[str, float] = {}

    keypair, times["keygen"] = _time_call(signer.keyGen)
    sk, pk = keypair
    signature, times["sign"] = _time_call(signer.sign, sk, message)
    verify_ok, times["verify"] = _time_call(verifier.verify, signature, message, pk)
    if not verify_ok:
        raise RuntimeError("signature verification failed")

    sizes = {
        "secret_key": serialized_size(sk, parameters, "secret_key"),
        "public_key": serialized_size(pk, parameters, "public_key"),
        "signature": serialized_size(signature, parameters, "signature"),
    }

    return {
        "flow": "base",
        "action": selected.action_name,
        "impl_type": selected.impl_type,
        "n": parameters.n,
        "R": parameters.R,
        "s": parameters.s,
        "times": times,
        "total_seconds": sum(times.values()),
        "sizes": sizes,
    }


def serialized_size(obj: Any, parameters: Any, role: str | None = None) -> int:
    return len(serialize_object(obj, parameters, role))


def serialize_object(obj: Any, parameters: Any, role: str | None = None) -> bytes:
    if role == "group_element":
        return _group(parameters).serialize(obj)
    if role == "set_element":
        return parameters.action.serialize(obj)
    if role == "public_key":
        serializer = getattr(obj, "serialize", None)
        if serializer is not None:
            try:
                return serializer(parameters)
            except TypeError:
                return serializer()
        return parameters.action.serialize(_public_key_element(obj))
    if isinstance(obj, PythonSecretKey):
        return obj.serialize(parameters)
    if isinstance(obj, PythonRowSignature):
        return _serialize_python_row_signature(obj, parameters)
    if isinstance(obj, PythonSignature):
        return _serialize_python_signature(obj, parameters)
    if isinstance(obj, PythonPresignature):
        return _serialize_python_presignature(obj, parameters)

    serializer = getattr(obj, "serialize", None)
    if serializer is not None:
        try:
            return serializer(parameters)
        except TypeError:
            return serializer()

    raise TypeError(f"no serializer available for {type(obj).__name__}")


def _make_python_zpstar_parameters(*, n: int, R: int, s: int = 1) -> PythonParameters:
    from GroupActions.ZpStar import ZpStarAction, ZpStarGroup

    group = ZpStarGroup()
    action = ZpStarAction(group)
    return PythonParameters(n=n, R=R, s=s, action=action, G=group)


def _make_python_meds_parameters(*, n: int, R: int, s: int = 1) -> PythonParameters:
    from GroupActions.MEDS import MEDSAction, MEDSGroup

    group = MEDSGroup()
    action = MEDSAction(group)
    return PythonParameters(n=n, R=R, s=s, action=action, G=group)


def _make_python_less_parameters(*, n: int, R: int, s: int = 1) -> PythonParameters:
    from GroupActions.LESS import LESSAction, LESSGroup

    group = LESSGroup()
    action = LESSAction(group)
    return PythonParameters(n=n, R=R, s=s, action=action, G=group)


def _make_python_alteq_parameters(*, n: int, R: int, s: int = 1) -> PythonParameters:
    from GroupActions.ALTEQ import ALTEQAction, ALTEQGroup

    group = ALTEQGroup()
    action = ALTEQAction(group)
    return PythonParameters(n=n, R=R, s=s, action=action, G=group)


def _make_python_csidh_parameters(*, n: int, R: int, s: int = 1) -> PythonParameters:
    from GroupActions.CSIDH import CSIDHAction, CSIDHGroup

    group = CSIDHGroup()
    action = CSIDHAction(group)
    return PythonParameters(n=n, R=R, s=s, action=action, G=group)


def _make_python_csifish_parameters(*, n: int, R: int, s: int = 1) -> PythonParameters:
    from GroupActions.CSIDH import CSIFiShAction, CSIFiShGroup

    group = CSIFiShGroup()
    action = CSIFiShAction(group)
    return PythonParameters(n=n, R=R, s=s, action=action, G=group)


def _make_native_zpstar_parameters(*, n: int, R: int, s: int = 1) -> Any:
    return ZpStarParameters(n=n, R=R, s=s)


def _make_native_meds_parameters(*, n: int, R: int, s: int = 1) -> Any:
    return MEDSParameters(n=n, R=R, s=s)


def _make_native_less_parameters(*, n: int, R: int, s: int = 1) -> Any:
    return LESSParameters(n=n, R=R, s=s)


def _make_native_alteq_parameters(*, n: int, R: int, s: int = 1) -> Any:
    return ALTEQParameters(n=n, R=R, s=s)


def _make_native_csidh_parameters(*, n: int, R: int, s: int = 1) -> Any:
    return CSIDHParameters(n=n, R=R, s=s)


def _make_native_csifish_parameters(*, n: int, R: int, s: int = 1) -> Any:
    return CSIFiShParameters(n=n, R=R, s=s)


def _serialize_python_row_signature(row: PythonRowSignature, parameters: Any) -> bytes:
    return b"ASR1" + b"".join(
        [
            _bytes(parameters.G.serialize(row.g_0)),
            _bytes(parameters.G.serialize(row.g_delta)),
            _bytes(_serialize_punctured_key(row.punctured_key)),
            _u64(row.i_star),
            _u64(row.pk_star),
        ]
    )


def _serialize_python_signature(signature: PythonSignature, parameters: Any) -> bytes:
    rows = b"".join(_bytes(_serialize_python_row_signature(row, parameters)) for row in signature.row_signatures)
    return b"ASS1" + _u64(len(signature.row_signatures)) + rows + _bytes(signature.commitment_hash)


def _serialize_python_presignature(presignature: PythonPresignature, parameters: Any) -> bytes:
    rows = b"".join(_bytes(_serialize_python_row_signature(row, parameters)) for row in presignature.presignature)
    return (
        b"ASP1"
        + _u64(presignature.j_star)
        + _u64(len(presignature.presignature))
        + rows
        + _bytes(presignature.commitment_hash)
    )


def _serialize_punctured_key(punctured_key: Any) -> bytes:
    if isinstance(punctured_key, bytes):
        return punctured_key
    if isinstance(punctured_key, bytearray):
        return bytes(punctured_key)
    serializer = getattr(punctured_key, "serialize", None)
    if serializer is not None:
        return serializer()
    raise TypeError(f"no serializer available for {type(punctured_key).__name__}")


def _time_call(func: Callable[..., Any], *args: Any, **kwargs: Any) -> tuple[Any, float]:
    start = time.perf_counter()
    result = func(*args, **kwargs)
    return result, time.perf_counter() - start


def _bytes(data: bytes | None) -> bytes:
    if data is None:
        data = b""
    return _u64(len(data)) + data


def _u64(value: int | None) -> bytes:
    if value is None:
        raise TypeError("cannot serialize None as uint64")
    return struct.pack(">Q", value)


def _group(parameters: Any) -> Any:
    if hasattr(parameters, "G"):
        return parameters.G
    return parameters.action.group()


def _public_key_element(obj: Any) -> Any:
    return getattr(obj, "element", obj)


def _group_equal(group: Any, lhs: Any, rhs: Any) -> bool:
    eq = getattr(group, "eq", None)
    if eq is not None:
        return bool(eq(lhs, rhs))
    return lhs == rhs


def _normalize_action(action_name: str) -> str:
    action_name = action_name.lower().replace("-", "").replace("_", "")
    aliases = {
        "zp": "zpstar",
        "zps": "zpstar",
        "zpstargroup": "zpstar",
        "csifish": "csifish",
        "csidh": "csidh",
        "meds": "meds",
        "less": "less",
        "alteq": "alteq",
    }
    action_name = aliases.get(action_name, action_name)
    if action_name not in ACTION_NAMES:
        raise ValueError(f"unsupported action {action_name!r}")
    return action_name


def _default_parameters(action_name: str) -> dict[str, int]:
    if action_name == "zpstar":
        return {"n": 32, "R": 4, "s": 1}
    return {"n": 4, "R": 2, "s": 1}


def security_rounds(n: int, s: int, security_bits: int = 128) -> int:
    if n <= 1 or n & (n - 1):
        raise ValueError("n must be a power of two larger than one")
    if s <= 0 or s & (s - 1):
        raise ValueError("s must be a power of two")
    return math.ceil(security_bits / (int(math.log2(n)) + int(math.log2(s))))


@lru_cache(maxsize=1)
def load_standard_parameter_config() -> dict[str, Any]:
    with STANDARD_PARAMS_PATH.open() as handle:
        return json.load(handle)


def standard_parameter_choice(action_name: str, s: int = 1) -> StandardParameterChoice:
    action_name = _normalize_action(action_name)
    config = load_standard_parameter_config()
    try:
        entry = config["actions"][action_name][str(s)]
    except KeyError as exc:
        raise ValueError(f"no standard parameter choice for action={action_name!r}, s={s}") from exc

    n = int(entry["n"])
    R = int(entry.get("R", entry.get("r", security_rounds(n, s))))
    return StandardParameterChoice(action=action_name, s=s, n=n, R=R)


def standard_s_values(action_name: str) -> tuple[int, ...]:
    action_name = _normalize_action(action_name)
    config = load_standard_parameter_config()
    try:
        entries = config["actions"][action_name]
    except KeyError as exc:
        raise ValueError(f"no standard parameter choices for action={action_name!r}") from exc
    return tuple(sorted(int(s) for s in entries))


def has_standard_parameters(action_name: str, s: int = 1) -> bool:
    try:
        standard_parameter_choice(action_name, s)
    except (FileNotFoundError, ValueError):
        return False
    return True


_PYTHON_PARAMETER_FACTORIES = {
    "zpstar": _make_python_zpstar_parameters,
    "meds": _make_python_meds_parameters,
    "less": _make_python_less_parameters,
    "alteq": _make_python_alteq_parameters,
    "csidh": _make_python_csidh_parameters,
    "csifish": _make_python_csifish_parameters,
}

if _NATIVE_IMPORT_ERROR is None:
    _NATIVE_CLASSES = {
        "zpstar": (ZpStarParameters, ZpStarSigner, ZpStarVerifier, ZpStarBuyer, ZpStarSeller),
        "meds": (MEDSParameters, MEDSSigner, MEDSVerifier, MEDSBuyer, MEDSSeller),
        "less": (LESSParameters, LESSSigner, LESSVerifier, LESSBuyer, LESSSeller),
        "alteq": (ALTEQParameters, ALTEQSigner, ALTEQVerifier, ALTEQBuyer, ALTEQSeller),
        "csidh": (CSIDHParameters, CSIDHSigner, CSIDHVerifier, CSIDHBuyer, CSIDHSeller),
        "csifish": (CSIFiShParameters, CSIFiShSigner, CSIFiShVerifier, CSIFiShBuyer, CSIFiShSeller),
    }
else:
    _NATIVE_CLASSES = {}

_NATIVE_PARAMETER_FACTORIES = {
    "zpstar": _make_native_zpstar_parameters,
    "meds": _make_native_meds_parameters,
    "less": _make_native_less_parameters,
    "alteq": _make_native_alteq_parameters,
    "csidh": _make_native_csidh_parameters,
    "csifish": _make_native_csifish_parameters,
}


def print_result(result: dict[str, Any]) -> None:
    print(
        f"{result['action']} {result['flow']} ({result['impl_type']}): "
        f"n={result['n']} R={result['R']} s={result['s']} total={result['total_seconds']:.6f}s"
    )
    print("times:")
    for name, seconds in result["times"].items():
        print(f"{name:>18}: {seconds:.6f}s")
    print("sizes:")
    for name, size in result["sizes"].items():
        print(f"{name:>18}: {size} bytes")


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Run one full adaptor-signature protocol.")
    parser.add_argument("--action", choices=ACTION_NAMES, default="zpstar")
    parser.add_argument("--impl", choices=IMPL_TYPES, default="native")
    parser.add_argument("--base", action="store_true", help="Run the base signature scheme instead of the adaptor flow.")
    parser.add_argument("--n", type=int, default=None)
    parser.add_argument("--R", type=int, default=None)
    parser.add_argument("--s", type=int, default=None)
    parser.add_argument("--message", default="hello adaptor signature")
    args = parser.parse_args(argv)

    if args.n is not None and args.n <= 0:
        raise SystemExit("--n must be positive")
    if args.R is not None and args.R <= 0:
        raise SystemExit("--R must be positive")
    if args.s is not None and args.s <= 0:
        raise SystemExit("--s must be positive")

    print_result(
        (
            run_base_signature_scheme
            if args.base
            else run_protocol
        )(
            args.action,
            args.impl,
            n=args.n,
            R=args.R,
            s=args.s,
            message=args.message,
        )
    )


__all__ = [
    "ACTION_NAMES",
    "IMPL_TYPES",
    "ZPSTAR_PRIME",
    "STANDARD_PARAMS_PATH",
    "SelectedClasses",
    "StandardParameterChoice",
    "select_classes",
    "security_rounds",
    "load_standard_parameter_config",
    "standard_parameter_choice",
    "standard_s_values",
    "make_standard_parameters",
    "make_parameters",
    "run_protocol",
    "run_base_signature_scheme",
    "serialize_object",
    "serialized_size",
    "PythonParameters",
    "PythonSigner",
    "PythonVerifier",
    "PythonBuyer",
    "PythonSeller",
    "PythonSecretKey",
    "PythonPublicKey",
    "PythonRowSignature",
    "PythonSignature",
    "PythonPresignature",
]

if _NATIVE_IMPORT_ERROR is None:
    __all__ += [
        "ZpStarParameters",
        "ZpStarSigner",
        "ZpStarVerifier",
        "ZpStarBuyer",
        "ZpStarSeller",
        "ZpStarSecretKey",
        "ZpStarPublicKey",
        "ZpStarRowSignature",
        "ZpStarSignature",
        "ZpStarPresignature",
        "MEDSParameters",
        "MEDSSigner",
        "MEDSVerifier",
        "MEDSBuyer",
        "MEDSSeller",
        "MEDSSecretKey",
        "MEDSPublicKey",
        "MEDSRowSignature",
        "MEDSSignature",
        "MEDSPresignature",
        "LESSParameters",
        "LESSSigner",
        "LESSVerifier",
        "LESSBuyer",
        "LESSSeller",
        "LESSSecretKey",
        "LESSPublicKey",
        "LESSRowSignature",
        "LESSSignature",
        "LESSPresignature",
        "ALTEQParameters",
        "ALTEQSigner",
        "ALTEQVerifier",
        "ALTEQBuyer",
        "ALTEQSeller",
        "ALTEQSecretKey",
        "ALTEQPublicKey",
        "ALTEQRowSignature",
        "ALTEQSignature",
        "ALTEQPresignature",
        "CSIDHParameters",
        "CSIDHSigner",
        "CSIDHVerifier",
        "CSIDHBuyer",
        "CSIDHSeller",
        "CSIDHSecretKey",
        "CSIDHPublicKey",
        "CSIDHRowSignature",
        "CSIDHSignature",
        "CSIDHPresignature",
        "CSIFiShParameters",
        "CSIFiShSigner",
        "CSIFiShVerifier",
        "CSIFiShBuyer",
        "CSIFiShSeller",
        "CSIFiShSecretKey",
        "CSIFiShPublicKey",
        "CSIFiShRowSignature",
        "CSIFiShSignature",
        "CSIFiShPresignature",
    ]


if __name__ == "__main__":
    main()
