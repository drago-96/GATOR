from __future__ import annotations

import argparse
import sys
import time
from typing import Any, Callable

try:
    from bench._bootstrap import ensure_repo_root_on_path
except ModuleNotFoundError:
    from _bootstrap import ensure_repo_root_on_path

ensure_repo_root_on_path()

import AS


PROFILE_SECTIONS = [
    (
        "summary",
        [
            "total_seconds",
            "key_derivation_seconds",
            "pprf_eval_seconds",
            "element_from_seed_seconds",
            "act_seconds",
            "act_inv_seconds",
            "group_op_seconds",
            "hash_seconds",
            "puncture_seconds",
        ],
    ),
    (
        "honest rounds",
        [
            "honest_round_seconds",
            "honest_pprf_eval_seconds",
            "honest_element_from_seed_seconds",
            "honest_act_seconds",
            "honest_act_inv_seconds",
            "honest_group_op_seconds",
            "honest_hash_seconds",
            "honest_round_count",
        ],
    ),
    (
        "cheating rounds",
        [
            "cheating_round_seconds",
            "cheating_pprf_eval_seconds",
            "cheating_element_from_seed_seconds",
            "cheating_act_seconds",
            "cheating_act_inv_seconds",
            "cheating_group_op_seconds",
            "cheating_hash_seconds",
            "cheating_round_count",
            "full_resample_count",
        ],
    ),
    (
        "cheating hash breakdown",
        [
            "serialize_seconds",
            "prefix_hash_seconds",
            "candidate_hash_seconds",
            "challenge_hash_seconds",
            "shuffle_seconds",
            "cut_trials",
            "hash_calls",
            "accepted_i_star",
            "j_star",
        ],
    ),
]


class PerformanceMeter:
    def __init__(self, *, print_records: bool = True):
        self.print_records = print_records
        self.records: list[dict[str, Any]] = []

    def measure_call(
        self,
        name: str,
        func: Callable[..., Any],
        *args: Any,
        parameters: Any = None,
        role: str | None = None,
        **kwargs: Any,
    ) -> Any:
        start = time.perf_counter()
        result = func(*args, **kwargs)
        duration = time.perf_counter() - start
        self.record(name, duration, estimate_size(result, parameters, role))
        return result

    def record_size(self, name: str, obj: Any, parameters: Any = None, role: str | None = None) -> None:
        self.record(name, None, estimate_size(obj, parameters, role))

    def record(self, name: str, duration: float | None, size: int | None) -> None:
        record = {
            "function": name,
            "time_seconds": duration,
            "size_bytes": size,
        }
        self.records.append(record)
        if self.print_records:
            print_record(record)


def get_group(parameters: Any) -> Any:
    if hasattr(parameters, "G"):
        return parameters.G
    return parameters.action.group()


def estimate_size(obj: Any, parameters: Any = None, role: str | None = None) -> int | None:
    if obj is None:
        return 0
    if isinstance(obj, bytes):
        return len(obj)
    if isinstance(obj, bytearray):
        return len(obj)
    if isinstance(obj, bool):
        return 1
    if isinstance(obj, int) and parameters is None:
        return max(1, (obj.bit_length() + 7) // 8)
    if isinstance(obj, (list, tuple)):
        sizes = [estimate_size(item, parameters) for item in obj]
        if any(size is None for size in sizes):
            return None
        return sum(size for size in sizes if size is not None)

    if parameters is not None:
        try:
            return AS.serialized_size(obj, parameters, role)
        except Exception:
            pass

        serializers = []
        if role == "group_element":
            serializers.append(get_group(parameters).serialize)
        elif role == "set_element":
            serializers.append(parameters.action.serialize)
        elif role == "public_key":
            serializer = getattr(obj, "serialize", None)
            if serializer is not None:
                try:
                    data = serializer(parameters)
                except TypeError:
                    data = serializer()
                if isinstance(data, bytes):
                    return len(data)
            serializers.append(parameters.action.serialize)
        else:
            serializers.extend((parameters.action.serialize, get_group(parameters).serialize))

        for serializer in serializers:
            try:
                data = serializer(getattr(obj, "element", obj))
            except Exception:
                continue
            if isinstance(data, bytes):
                return len(data)

    try:
        return sys.getsizeof(obj)
    except Exception:
        return None


def run_adaptor_benchmark(
    action_name: str,
    impl_type: str,
    *,
    parameters: Any = None,
    n: int | None = None,
    R: int | None = None,
    s: int | None = None,
    message: str = "hello benchmark",
    profile: bool = False,
    print_records: bool = True,
) -> list[dict[str, Any]]:
    selected = AS.select_classes(action_name, impl_type)
    if parameters is None:
        parameters = AS.make_parameters(action_name, impl_type, n=n, R=R, s=s)

    meter = PerformanceMeter(print_records=print_records)
    signer = selected.Signer(parameters)
    buyer = selected.Buyer(parameters)
    verifier = selected.Verifier(parameters)
    seller = selected.Seller(parameters)
    group = get_group(parameters)

    sk, pk = meter.measure_call("keyGen", signer.keyGen, parameters=parameters)
    meter.record_size("secret_key", sk, parameters, "secret_key")
    meter.record_size("public_key", pk, parameters, "public_key")

    sig = meter.measure_call("sign", signer.sign, sk, message, parameters=parameters, role="signature")
    if profile:
        _print_available_profile("sign profile", signer, "last_sign_profile")
    meter.measure_call("verify", verifier.verify, sig, message, pk, parameters=parameters)

    witness = meter.measure_call(
        "sample_witness",
        group.sample,
        parameters=parameters,
        role="group_element",
    )
    instance = meter.measure_call(
        "compute_instance",
        parameters.action.act,
        witness,
        parameters.action.basepoint(),
        parameters=parameters,
        role="set_element",
    )

    presign_kwargs = {}
    if selected.impl_type == "python":
        presign_kwargs["profile"] = profile
    presig = meter.measure_call(
        "presign",
        buyer.presign,
        sk,
        message,
        instance,
        parameters=parameters,
        role="presignature",
        **presign_kwargs,
    )
    if profile:
        _print_available_profile("presign profile", buyer, "last_presign_profile")
    meter.measure_call("preverify", seller.preverify, pk, message, presig, instance, parameters=parameters)

    adapted_sig = meter.measure_call(
        "adapt",
        seller.adapt,
        witness,
        presig,
        instance,
        pk,
        message,
        parameters=parameters,
        role="signature",
    )
    meter.measure_call("verify_adapted", verifier.verify, adapted_sig, message, pk, parameters=parameters)
    meter.measure_call(
        "extract",
        buyer.extract,
        adapted_sig,
        presig,
        instance,
        pk,
        message,
        parameters=parameters,
        role="group_element",
    )
    return meter.records


def run_presign_sample(
    action_name: str,
    impl_type: str,
    *,
    parameters: Any,
    message: str = "hello benchmark",
) -> dict[str, float | int | None]:
    selected = AS.select_classes(action_name, impl_type)
    meter = PerformanceMeter(print_records=False)
    buyer = selected.Buyer(parameters)
    group = get_group(parameters)

    sk, pk = meter.measure_call("keyGen", buyer.keyGen, parameters=parameters)
    pk_size = estimate_size(pk, parameters, "public_key")
    while True:
        try:
            witness = meter.measure_call("sample_witness", group.sample, parameters=parameters, role="group_element")
            instance = meter.measure_call(
                "compute_instance",
                parameters.action.act,
                witness,
                parameters.action.basepoint(),
                parameters=parameters,
                role="set_element",
            )
            action_time = meter.records[-1]["time_seconds"]
            break
        except RuntimeError:
            continue

    presig = meter.measure_call(
        "presign",
        buyer.presign,
        sk,
        message,
        instance,
        parameters=parameters,
        role="presignature",
    )
    presign_record = meter.records[-1]
    return {
        "public_key_size_bytes": pk_size,
        "action_time_seconds": action_time,
        "presign_time_seconds": presign_record["time_seconds"],
        "presign_size_est_bytes": presign_record["size_bytes"],
        "presign_size_bytes": estimate_size(presig, parameters, "presignature"),
    }


def print_record(record: dict[str, Any]) -> None:
    duration = record["time_seconds"]
    duration_text = "-" if duration is None else f"{duration:.6f}"
    print(f"{record['function']:>16}  time={duration_text:>10}s  size={record['size_bytes']}", flush=True)


def print_profile(title: str, profile: Any) -> None:
    print(f"\n{title}:")
    if hasattr(profile, "as_rows"):
        for name, value in profile.as_rows():
            _print_profile_value(name, value, indent=2)
    else:
        for section, fields in PROFILE_SECTIONS:
            print(f"  {section}:")
            for field in fields:
                if hasattr(profile, field):
                    _print_profile_value(field, getattr(profile, field), indent=4)
    print()


def _print_available_profile(title: str, owner: Any, attr: str) -> None:
    profile = getattr(owner, attr, None)
    if callable(profile):
        profile = profile()
    if profile is not None:
        print_profile(title, profile)


def _print_profile_value(name: str, value: Any, *, indent: int) -> None:
    prefix = " " * indent
    if isinstance(value, float):
        value_text = f"{value:.6f}s" if name.endswith("_seconds") else f"{value:.6f}"
    else:
        value_text = str(value)
    print(f"{prefix}{name:>30}: {value_text}")


def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description="Benchmark adaptor-signature operations.")
    parser.add_argument("--action", choices=AS.ACTION_NAMES, default="zpstar")
    parser.add_argument("--impl", choices=AS.IMPL_TYPES, default="python")
    parser.add_argument("--n", type=int, default=None)
    parser.add_argument("--R", type=int, default=None)
    parser.add_argument("--s", type=int, default=None)
    parser.add_argument("--message", default="hello benchmark")
    parser.add_argument("--profile", action="store_true", help="Print available sign/presign phase timings.")
    args = parser.parse_args(argv)

    run_adaptor_benchmark(
        args.action,
        args.impl,
        n=args.n,
        R=args.R,
        s=args.s,
        message=args.message,
        profile=args.profile,
    )


if __name__ == "__main__":
    main()
