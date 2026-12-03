#pragma once
// Helpers shared by the per-action Python modules (src/*Module.cpp). Each module
// includes this header once; the helpers live in an anonymous namespace.

#include "AdaptorSignatureC/Buyer.hpp"
#include "AdaptorSignatureC/Seller.hpp"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <cstring>
#include <stdexcept>
#include <string>
#include <utility>

namespace py = pybind11;
using namespace adaptor_signature_c;

namespace {

inline Bytes bytes_from_pybytes(const py::bytes& value) {
    std::string s = value;
    return Bytes(s.begin(), s.end());
}

inline py::bytes bytes_to_pybytes(const Bytes& bytes) {
    return py::bytes(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

inline Seed seed_from_pybytes(const py::bytes& value) {
    std::string s = value;
    if (s.size() != pprf::OUT_LEN) {
        throw std::invalid_argument("seed must be exactly 16 bytes");
    }
    Seed out{};
    std::memcpy(out.data(), s.data(), pprf::OUT_LEN);
    return out;
}

inline py::bytes seed_to_pybytes(const Seed& seed) {
    return py::bytes(reinterpret_cast<const char*>(seed.data()), seed.size());
}


template <class SecretKeyT>
void bind_secret_key(py::module_& m, const char* name) {
    py::class_<SecretKeyT>(m, name)
        .def(py::init<std::vector<typename SecretKeyT::GroupElement>>(), py::arg("elements"))
        .def(py::init<typename SecretKeyT::GroupElement>(), py::arg("element"))
        .def_readwrite("elements", &SecretKeyT::elements)
        .def_property("element",
            [](SecretKeyT& self) -> typename SecretKeyT::GroupElement& {
                return self.first_element();
            },
            [](SecretKeyT& self, typename SecretKeyT::GroupElement element) {
                if (self.elements.empty()) {
                    self.elements.push_back(std::move(element));
                } else {
                    self.elements.front() = std::move(element);
                }
            },
            py::return_value_policy::reference_internal)
        .def("serialize",
            [](const SecretKeyT& self, const typename SecretKeyT::Params& params) {
                return bytes_to_pybytes(self.serialize(params));
            },
            py::arg("params"))
        .def_static("deserialize",
            [](const typename SecretKeyT::Params& params, py::bytes blob) {
                return SecretKeyT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"))
        .def_static("from_bytes",
            [](const typename SecretKeyT::Params& params, py::bytes blob) {
                return SecretKeyT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"));
}

template <class PublicKeyT>
void bind_public_key(py::module_& m, const char* name) {
    py::class_<PublicKeyT>(m, name)
        .def(py::init<std::vector<typename PublicKeyT::SetElement>>(), py::arg("elements"))
        .def(py::init<typename PublicKeyT::SetElement>(), py::arg("element"))
        .def_readwrite("elements", &PublicKeyT::elements)
        .def_property("element",
            [](PublicKeyT& self) -> typename PublicKeyT::SetElement& {
                return self.first_element();
            },
            [](PublicKeyT& self, typename PublicKeyT::SetElement element) {
                if (self.elements.empty()) {
                    self.elements.push_back(std::move(element));
                } else {
                    self.elements.front() = std::move(element);
                }
            },
            py::return_value_policy::reference_internal)
        .def("serialize",
            [](const PublicKeyT& self, const typename PublicKeyT::Params& params) {
                return bytes_to_pybytes(self.serialize(params));
            },
            py::arg("params"))
        .def_static("deserialize",
            [](const typename PublicKeyT::Params& params, py::bytes blob) {
                return PublicKeyT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"))
        .def_static("from_bytes",
            [](const typename PublicKeyT::Params& params, py::bytes blob) {
                return PublicKeyT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"));
}

template <class RowSignatureT>
void bind_row_signature_common(py::class_<RowSignatureT>& cls) {
    cls.def(py::init<>())
        .def_readwrite("g_0", &RowSignatureT::g_0)
        .def_readwrite("g_delta", &RowSignatureT::g_delta)
        .def_property("punctured_key",
            [](const RowSignatureT& self) {
                return bytes_to_pybytes(self.punctured_key.serialize());
            },
            [](RowSignatureT& self, py::bytes value) {
                self.punctured_key = PuncturedKey::deserialize(bytes_from_pybytes(value));
            })
        .def_readwrite("punctured_key_obj", &RowSignatureT::punctured_key)
        .def("serialize",
            [](const RowSignatureT& self, const typename RowSignatureT::Params& params) {
                return bytes_to_pybytes(self.serialize(params));
            },
            py::arg("params"))
        .def_static("deserialize",
            [](const typename RowSignatureT::Params& params, py::bytes blob) {
                return RowSignatureT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"))
        .def_static("from_bytes",
            [](const typename RowSignatureT::Params& params, py::bytes blob) {
                return RowSignatureT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"))
        .def_readwrite("i_star", &RowSignatureT::i_star)
        .def_readwrite("pk_star", &RowSignatureT::pk_star);
}

template <class SignatureT>
void bind_signature(py::module_& m, const char* name) {
    py::class_<SignatureT>(m, name)
        .def(py::init<>())
        .def_readwrite("row_signatures", &SignatureT::row_signatures)
        .def_property("commitment_hash",
            [](const SignatureT& self) {
                return bytes_to_pybytes(self.commitment_hash);
            },
            [](SignatureT& self, py::bytes value) {
                self.commitment_hash = bytes_from_pybytes(value);
            })
        .def("serialize",
            [](const SignatureT& self, const typename SignatureT::Params& params) {
                return bytes_to_pybytes(self.serialize(params));
            },
            py::arg("params"))
        .def_static("deserialize",
            [](const typename SignatureT::Params& params, py::bytes blob) {
                return SignatureT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"))
        .def_static("from_bytes",
            [](const typename SignatureT::Params& params, py::bytes blob) {
                return SignatureT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"));
}

template <class PresignatureT>
void bind_presignature(py::module_& m, const char* name) {
    py::class_<PresignatureT>(m, name)
        .def(py::init<>())
        .def_readwrite("presignature", &PresignatureT::presignature)
        .def_readwrite("j_star", &PresignatureT::j_star)
        .def_property("commitment_hash",
            [](const PresignatureT& self) {
                return bytes_to_pybytes(self.commitment_hash);
            },
            [](PresignatureT& self, py::bytes value) {
                self.commitment_hash = bytes_from_pybytes(value);
            })
        .def("serialize",
            [](const PresignatureT& self, const typename PresignatureT::Params& params) {
                return bytes_to_pybytes(self.serialize(params));
            },
            py::arg("params"))
        .def_static("deserialize",
            [](const typename PresignatureT::Params& params, py::bytes blob) {
                return PresignatureT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"))
        .def_static("from_bytes",
            [](const typename PresignatureT::Params& params, py::bytes blob) {
                return PresignatureT::deserialize(params, bytes_from_pybytes(blob));
            },
            py::arg("params"),
            py::arg("blob"));
}

template <class SignerT>
void bind_signer(py::module_& m, const char* name) {
    py::class_<SignerT>(m, name)
        .def(py::init<typename SignerT::Params>())
        .def("keyGen", &SignerT::keyGen)
        .def("sign", &SignerT::sign, py::arg("secret_key"), py::arg("message"))
        .def("last_sign_profile", &SignerT::last_sign_profile,
             py::return_value_policy::reference_internal);
}

template <class VerifierT>
void bind_verifier(py::module_& m, const char* name) {
    py::class_<VerifierT>(m, name)
        .def(py::init<typename VerifierT::Params>())
        .def("verify", &VerifierT::verify, py::arg("sig"), py::arg("message"), py::arg("pk"));
}

template <class BuyerT, class SignerT>
void bind_buyer(py::module_& m, const char* name) {
    py::class_<BuyerT, SignerT>(m, name)
        .def(py::init<typename BuyerT::Params>())
        .def("keyGen", &BuyerT::keyGen)
        .def("sign", &BuyerT::sign, py::arg("secret_key"), py::arg("message"))
        .def("presign", &BuyerT::presign,
             py::arg("secret_key"),
             py::arg("message"),
             py::arg("instance"))
        .def("last_presign_profile", &BuyerT::last_presign_profile,
             py::return_value_policy::reference_internal)
        .def("extract", &BuyerT::extract,
             py::arg("sig"),
             py::arg("presignature"),
             py::arg("instance"),
             py::arg("pk"),
             py::arg("message"));
}

template <class SellerT, class VerifierT>
void bind_seller(py::module_& m, const char* name) {
    py::class_<SellerT, VerifierT>(m, name)
        .def(py::init<typename SellerT::Params>())
        .def("verify", &SellerT::verify, py::arg("sig"), py::arg("message"), py::arg("pk"))
        .def("preverify", &SellerT::preverify,
             py::arg("pk"),
             py::arg("message"),
             py::arg("presignature"),
             py::arg("instance"))
        .def("adapt", &SellerT::adapt,
             py::arg("witness"),
             py::arg("presignature"),
             py::arg("instance"),
             py::arg("pk"),
             py::arg("message"));
}

inline py::object py_int_from_decimal(const std::string& decimal) {
    py::object int_type = py::module_::import("builtins").attr("int");
    return int_type(decimal);
}

inline std::string decimal_from_py_int(py::object value) {
    py::object int_type = py::module_::import("builtins").attr("int");
    py::object normalized = int_type(value);
    return py::str(normalized).cast<std::string>();
}

// Per-operation timing profile returned by last_sign_profile/last_presign_profile.
// Module-local: every per-action module registers its own copy.
inline void bind_operation_profile(py::module_& m) {
    py::class_<OperationProfile>(m, "OperationProfile", py::module_local())
        .def_readonly("total_seconds", &OperationProfile::total_seconds)
        .def_readonly("key_derivation_seconds", &OperationProfile::key_derivation_seconds)
        .def_readonly("honest_round_seconds", &OperationProfile::honest_round_seconds)
        .def_readonly("cheating_round_seconds", &OperationProfile::cheating_round_seconds)
        .def_readonly("pprf_eval_seconds", &OperationProfile::pprf_eval_seconds)
        .def_readonly("element_from_seed_seconds", &OperationProfile::element_from_seed_seconds)
        .def_readonly("act_seconds", &OperationProfile::act_seconds)
        .def_readonly("act_inv_seconds", &OperationProfile::act_inv_seconds)
        .def_readonly("group_op_seconds", &OperationProfile::group_op_seconds)
        .def_readonly("hash_seconds", &OperationProfile::hash_seconds)
        .def_readonly("honest_pprf_eval_seconds", &OperationProfile::honest_pprf_eval_seconds)
        .def_readonly("honest_element_from_seed_seconds", &OperationProfile::honest_element_from_seed_seconds)
        .def_readonly("honest_act_seconds", &OperationProfile::honest_act_seconds)
        .def_readonly("honest_act_inv_seconds", &OperationProfile::honest_act_inv_seconds)
        .def_readonly("honest_group_op_seconds", &OperationProfile::honest_group_op_seconds)
        .def_readonly("honest_hash_seconds", &OperationProfile::honest_hash_seconds)
        .def_readonly("cheating_pprf_eval_seconds", &OperationProfile::cheating_pprf_eval_seconds)
        .def_readonly("cheating_element_from_seed_seconds", &OperationProfile::cheating_element_from_seed_seconds)
        .def_readonly("cheating_act_seconds", &OperationProfile::cheating_act_seconds)
        .def_readonly("cheating_act_inv_seconds", &OperationProfile::cheating_act_inv_seconds)
        .def_readonly("cheating_group_op_seconds", &OperationProfile::cheating_group_op_seconds)
        .def_readonly("cheating_hash_seconds", &OperationProfile::cheating_hash_seconds)
        .def_readonly("serialize_seconds", &OperationProfile::serialize_seconds)
        .def_readonly("prefix_hash_seconds", &OperationProfile::prefix_hash_seconds)
        .def_readonly("candidate_hash_seconds", &OperationProfile::candidate_hash_seconds)
        .def_readonly("challenge_hash_seconds", &OperationProfile::challenge_hash_seconds)
        .def_readonly("shuffle_seconds", &OperationProfile::shuffle_seconds)
        .def_readonly("puncture_seconds", &OperationProfile::puncture_seconds)
        .def_readonly("honest_round_count", &OperationProfile::honest_round_count)
        .def_readonly("cheating_round_count", &OperationProfile::cheating_round_count)
        .def_readonly("full_resample_count", &OperationProfile::full_resample_count)
        .def_readonly("cut_trials", &OperationProfile::cut_trials)
        .def_readonly("hash_calls", &OperationProfile::hash_calls)
        .def_readonly("accepted_i_star", &OperationProfile::accepted_i_star)
        .def_readonly("j_star", &OperationProfile::j_star);
}

// Keys, row signatures, (pre)signatures, signer, verifier, buyer and seller of the
// protocol over Action, registered as <prefix>SecretKey, <prefix>Signer, ...
template <class Action>
void bind_protocol(py::module_& m, const std::string& prefix) {
    const auto name = [&prefix](const char* suffix) { return prefix + suffix; };
    bind_secret_key<SecretKey<Action>>(m, name("SecretKey").c_str());
    bind_public_key<PublicKey<Action>>(m, name("PublicKey").c_str());

    auto row_sig = py::class_<RowSignature<Action>>(m, name("RowSignature").c_str());
    bind_row_signature_common(row_sig);

    bind_signature<Signature<Action>>(m, name("Signature").c_str());
    bind_presignature<Presignature<Action>>(m, name("Presignature").c_str());

    bind_signer<Signer<Action>>(m, name("Signer").c_str());
    bind_verifier<Verifier<Action>>(m, name("Verifier").c_str());
    bind_buyer<Buyer<Action>, Signer<Action>>(m, name("Buyer").c_str());
    bind_seller<Seller<Action>, Verifier<Action>>(m, name("Seller").c_str());
}

} // namespace
