"""Native C++ implementation of the GATOR adaptor signature.

The protocol is compiled once per group action, into one extension module per
action (see CMakeLists.txt in this directory):

    adaptor_signature_c_zpstar   Z_p^* (toy action)
    adaptor_signature_c_less     LESS
    adaptor_signature_c_meds     MEDS
    adaptor_signature_c_alteq    ALTEQ
    adaptor_signature_c_csidh    CSIDH and CSI-FiSh

Each module links only its own action's core. This package re-exports their
contents under the usual flat names (LESSSigner, MEDSParameters, MEDS_m, ...).
"""

from importlib import import_module as _import_module

_MODULES = ("zpstar", "less", "meds", "alteq", "csidh")

__all__ = []
for _action in _MODULES:
    _module = _import_module(f".adaptor_signature_c_{_action}", __name__)
    for _name in dir(_module):
        # OperationProfile is module-local (one per action); reach it via the
        # profiles returned by the signers.
        if _name.startswith("_") or _name == "OperationProfile":
            continue
        if _name in globals():
            raise ImportError(f"{_name} is defined by more than one native module")
        globals()[_name] = getattr(_module, _name)
        __all__.append(_name)
del _action, _module, _name
