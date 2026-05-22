#include "AdaptorSignatureC/ConcreteTypes.hpp"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <string>
#include <utility>

namespace py = pybind11;
using namespace adaptor_signature_c;

namespace {

Bytes bytes_from_pybytes(const py::bytes& value) {
    std::string s = value;
    return Bytes(s.begin(), s.end());
}

py::bytes bytes_to_pybytes(const Bytes& bytes) {
    return py::bytes(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

Seed seed_from_pybytes(const py::bytes& value) {
    std::string s = value;
    if (s.size() != pprf::OUT_LEN) {
        throw std::invalid_argument("seed must be exactly 16 bytes");
    }
    Seed out{};
    std::memcpy(out.data(), s.data(), pprf::OUT_LEN);
    return out;
}

py::bytes seed_to_pybytes(const Seed& seed) {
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

py::object py_int_from_decimal(const std::string& decimal) {
    py::object int_type = py::module_::import("builtins").attr("int");
    return int_type(decimal);
}

std::string decimal_from_py_int(py::object value) {
    py::object int_type = py::module_::import("builtins").attr("int");
    py::object normalized = int_type(value);
    return py::str(normalized).cast<std::string>();
}

} // namespace

PYBIND11_MODULE(adaptor_signature_c, m) {
    m.doc() = "Native C++ adaptor-signature implementation over compile-time group actions";

    // py::class_<pprf::NodeKey>(m, "PPRFPathKey", py::module_local())
    //     .def(py::init<>())
    //     .def_readwrite("index", &pprf::NodeKey::index)
    //     .def_readwrite("level", &pprf::NodeKey::level)
    //     .def_property("key",
    //         [](const pprf::NodeKey& self) {
    //             return seed_to_pybytes(self.key);
    //         },
    //         [](pprf::NodeKey& self, py::bytes value) {
    //             self.key = seed_from_pybytes(value, "path key");
    //         });

    // py::class_<PuncturablePRF>(m, "PuncturablePRF")
    //     .def(py::init<>())
    //     .def(py::init([](py::bytes seed) {
    //         return PuncturablePRF(seed_from_pybytes(seed, "seed"));
    //     }), py::arg("seed"))
    //     .def_property("seed",
    //         [](const PuncturablePRF& self) {
    //             return seed_to_pybytes(self.seed);
    //         },
    //         [](PuncturablePRF& self, py::bytes seed) {
    //             self.seed = seed_from_pybytes(seed, "seed");
    //         })
    //     .def("serialize", [](const PuncturablePRF& self) {
    //         return bytes_to_pybytes(self.serialize());
    //     })
    //     .def("eval", [](const PuncturablePRF& self, std::uint64_t n, std::uint64_t pos) {
    //         return seed_to_pybytes(self.eval(n, pos));
    //     }, py::arg("n"), py::arg("pos"))
    //     .def("puncture", &PuncturablePRF::puncture, py::arg("n"), py::arg("punctured_index"))
    //     .def_static("generate", &PuncturablePRF::generate)
    //     .def_static("deserialize", [](py::bytes blob) {
    //         return PuncturablePRF::deserialize(bytes_from_pybytes(blob));
    //     }, py::arg("blob"))
    //     .def_static("from_bytes", [](py::bytes blob) {
    //         return PuncturablePRF::deserialize(bytes_from_pybytes(blob));
    //     }, py::arg("blob"));

    py::class_<OperationProfile>(m, "OperationProfile")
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

    py::class_<group_actions::ALTEQSetElement>(m, "ALTEQSetElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const group_actions::ALTEQSetElement& self,
                          const group_actions::ALTEQSetElement& other) {
            return self == other;
        })
        .def("__deepcopy__", [](const group_actions::ALTEQSetElement& self, py::dict) {
            return self;
        })
        .def("to_list", &group_actions::ALTEQSetElement::to_list)
        .def("serialize", [](const group_actions::ALTEQSetElement& self) {
            return bytes_to_pybytes(self.serialize());
        })
        .def_static("from_list", &group_actions::ALTEQSetElement::from_list)
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::ALTEQSetElement::deserialize(bytes_from_pybytes(blob));
        })
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::ALTEQSetElement::deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::ALTEQGroupElement>(m, "ALTEQGroupElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const group_actions::ALTEQGroupElement& self,
                          const group_actions::ALTEQGroupElement& other) {
            return self == other;
        })
        .def("__deepcopy__", [](const group_actions::ALTEQGroupElement& self, py::dict) {
            return self;
        })
        .def("inverse", &group_actions::ALTEQGroupElement::inverse)
        .def("to_list", &group_actions::ALTEQGroupElement::to_list)
        .def("serialize", [](const group_actions::ALTEQGroupElement& self) {
            return bytes_to_pybytes(self.serialize());
        })
        .def_static("from_list", &group_actions::ALTEQGroupElement::from_list)
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::ALTEQGroupElement::deserialize(bytes_from_pybytes(blob));
        })
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::ALTEQGroupElement::deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::ALTEQGroup, std::shared_ptr<group_actions::ALTEQGroup>>(m, "ALTEQGroup")
        .def(py::init<>())
        .def("sample", &group_actions::ALTEQGroup::sample)
        .def("op", &group_actions::ALTEQGroup::op)
        .def("inv", &group_actions::ALTEQGroup::inv)
        .def("identity", &group_actions::ALTEQGroup::identity)
        .def("element_from_16_bytes", [](const group_actions::ALTEQGroup& self, py::bytes seed) {
            return self.element_from_16_bytes(seed_from_pybytes(seed));
        })
        .def("serialize", [](const group_actions::ALTEQGroup& self,
                             const group_actions::ALTEQGroupElement& g) {
            return bytes_to_pybytes(self.serialize(g));
        })
        .def("deserialize", [](const group_actions::ALTEQGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::ALTEQGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("eq", &group_actions::ALTEQGroup::eq)
        .def("is_member", &group_actions::ALTEQGroup::is_member);

    py::class_<group_actions::ALTEQAction>(m, "ALTEQAction")
        .def(py::init<std::shared_ptr<group_actions::ALTEQGroup>>(), py::arg("group"))
        .def("group", &group_actions::ALTEQAction::group_ptr)
        .def("act", &group_actions::ALTEQAction::act)
        .def("act_inv", [](const group_actions::ALTEQAction& self,
                           const group_actions::ALTEQGroupElement& g,
                           const group_actions::ALTEQSetElement& x) {
            return self.act_inv(g, x);
        })
        .def("basepoint", &group_actions::ALTEQAction::basepoint)
        .def("serialize", [](const group_actions::ALTEQAction& self,
                             const group_actions::ALTEQSetElement& x) {
            return bytes_to_pybytes(self.serialize(x));
        })
        .def("deserialize", [](const group_actions::ALTEQAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::ALTEQAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::LESSSetElement>(m, "LESSSetElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const group_actions::LESSSetElement& self,
                          const group_actions::LESSSetElement& other) {
            return self == other;
        })
        .def("__deepcopy__", [](const group_actions::LESSSetElement& self, py::dict) {
            return self;
        })
        .def("to_list", &group_actions::LESSSetElement::to_list)
        .def("serialize", [](const group_actions::LESSSetElement& self) {
            return bytes_to_pybytes(self.serialize());
        })
        .def_static("from_list", &group_actions::LESSSetElement::from_list)
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::LESSSetElement::deserialize(bytes_from_pybytes(blob));
        })
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::LESSSetElement::deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::LESSGroupElement>(m, "LESSGroupElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const group_actions::LESSGroupElement& self,
                          const group_actions::LESSGroupElement& other) {
            return self == other;
        })
        .def("__deepcopy__", [](const group_actions::LESSGroupElement& self, py::dict) {
            return self;
        })
        .def("inverse", &group_actions::LESSGroupElement::inverse)
        .def("coefficients_list", &group_actions::LESSGroupElement::coefficients_list)
        .def("permutation_list", &group_actions::LESSGroupElement::permutation_list)
        .def("serialize", [](const group_actions::LESSGroupElement& self) {
            return bytes_to_pybytes(self.serialize());
        })
        .def_static("from_lists", &group_actions::LESSGroupElement::from_lists)
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::LESSGroupElement::deserialize(bytes_from_pybytes(blob));
        })
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::LESSGroupElement::deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::LESSGroup, std::shared_ptr<group_actions::LESSGroup>>(m, "LESSGroup")
        .def(py::init<>())
        .def("sample", &group_actions::LESSGroup::sample)
        .def("op", &group_actions::LESSGroup::op)
        .def("inv", &group_actions::LESSGroup::inv)
        .def("identity", &group_actions::LESSGroup::identity)
        .def("element_from_16_bytes", [](const group_actions::LESSGroup& self, py::bytes seed) {
            return self.element_from_16_bytes(seed_from_pybytes(seed));
        })
        .def("serialize", [](const group_actions::LESSGroup& self,
                             const group_actions::LESSGroupElement& g) {
            return bytes_to_pybytes(self.serialize(g));
        })
        .def("deserialize", [](const group_actions::LESSGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::LESSGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("eq", &group_actions::LESSGroup::eq)
        .def("is_member", &group_actions::LESSGroup::is_member);

    py::class_<group_actions::LESSAction>(m, "LESSAction")
        .def(py::init<std::shared_ptr<group_actions::LESSGroup>>(), py::arg("group"))
        .def("group", &group_actions::LESSAction::group_ptr)
        .def("act", &group_actions::LESSAction::act)
        .def("act_inv", [](const group_actions::LESSAction& self,
                           const group_actions::LESSGroupElement& g,
                           const group_actions::LESSSetElement& x) {
            return self.act_inv(g, x);
        })
        .def("basepoint", &group_actions::LESSAction::basepoint)
        .def("serialize", [](const group_actions::LESSAction& self,
                             const group_actions::LESSSetElement& x) {
            return bytes_to_pybytes(self.serialize(x));
        })
        .def("deserialize", [](const group_actions::LESSAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::LESSAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::MEDSSetElement>(m, "MEDSSetElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const group_actions::MEDSSetElement& self,
                          const group_actions::MEDSSetElement& other) {
            return self == other;
        })
        .def("to_list", &group_actions::MEDSSetElement::to_list)
        .def("serialize", [](const group_actions::MEDSSetElement& self) {
            return bytes_to_pybytes(self.serialize());
        })
        .def_static("from_list", &group_actions::MEDSSetElement::from_list)
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::MEDSSetElement::deserialize(bytes_from_pybytes(blob));
        })
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::MEDSSetElement::deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::MEDSGroupElement>(m, "MEDSGroupElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const group_actions::MEDSGroupElement& self,
                          const group_actions::MEDSGroupElement& other) {
            return self == other;
        })
        .def("inverse", &group_actions::MEDSGroupElement::inverse)
        .def("A_list", &group_actions::MEDSGroupElement::A_list)
        .def("B_list", &group_actions::MEDSGroupElement::B_list)
        .def("serialize", [](const group_actions::MEDSGroupElement& self) {
            return bytes_to_pybytes(self.serialize());
        })
        .def_static("from_lists", &group_actions::MEDSGroupElement::from_lists)
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::MEDSGroupElement::deserialize(bytes_from_pybytes(blob));
        })
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::MEDSGroupElement::deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::MEDSGroup, std::shared_ptr<group_actions::MEDSGroup>>(m, "MEDSGroup")
        .def(py::init<>())
        .def("sample", &group_actions::MEDSGroup::sample)
        .def("op", &group_actions::MEDSGroup::op)
        .def("inv", &group_actions::MEDSGroup::inv)
        .def("identity", &group_actions::MEDSGroup::identity)
        .def("element_from_16_bytes", [](const group_actions::MEDSGroup& self, py::bytes seed) {
            return self.element_from_16_bytes(seed_from_pybytes(seed));
        })
        .def("serialize", [](const group_actions::MEDSGroup& self,
                             const group_actions::MEDSGroupElement& g) {
            return bytes_to_pybytes(self.serialize(g));
        })
        .def("deserialize", [](const group_actions::MEDSGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::MEDSGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("eq", &group_actions::MEDSGroup::eq)
        .def("is_member", &group_actions::MEDSGroup::is_member);

    py::class_<group_actions::MEDSAction>(m, "MEDSAction")
        .def(py::init<std::shared_ptr<group_actions::MEDSGroup>>(), py::arg("group"))
        .def("group", &group_actions::MEDSAction::group_ptr)
        .def("act", &group_actions::MEDSAction::act)
        .def("act_inv", [](const group_actions::MEDSAction& self,
                           const group_actions::MEDSGroupElement& g,
                           const group_actions::MEDSSetElement& x) {
            return self.act_inv(g, x);
        })
        .def("basepoint", &group_actions::MEDSAction::basepoint)
        .def("serialize", [](const group_actions::MEDSAction& self,
                             const group_actions::MEDSSetElement& x) {
            return bytes_to_pybytes(self.serialize(x));
        })
        .def("deserialize", [](const group_actions::MEDSAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::MEDSAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::ZpStarGroup>(m, "ZpStarGroup")
        .def(py::init<std::uint64_t>(), py::arg("p") = group_actions::kDefaultZpStarPrime)
        .def("sample", &group_actions::ZpStarGroup::sample)
        .def("op", &group_actions::ZpStarGroup::op)
        .def("inv", &group_actions::ZpStarGroup::inv)
        .def("identity", &group_actions::ZpStarGroup::identity)
        .def("element_from_16_bytes", [](const group_actions::ZpStarGroup& self, py::bytes seed) {
            return self.element_from_16_bytes(seed_from_pybytes(seed));
        })
        .def("serialize", [](const group_actions::ZpStarGroup& self, std::uint64_t g) {
            return bytes_to_pybytes(self.serialize_group_element(g));
        })
        .def("deserialize", [](const group_actions::ZpStarGroup& self, py::bytes blob) {
            return self.deserialize_group_element(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::ZpStarGroup& self, py::bytes blob) {
            return self.deserialize_group_element(bytes_from_pybytes(blob));
        })
        .def_property_readonly("p", &group_actions::ZpStarGroup::p);

    py::class_<group_actions::ZpStarAction>(m, "ZpStarAction")
        .def(py::init<group_actions::ZpStarGroup>(), py::arg("group"))
        .def("group", [](const group_actions::ZpStarAction& self) {
            return self.group();
        })
        .def("act", &group_actions::ZpStarAction::act)
        .def("act_inv", [](const group_actions::ZpStarAction& self, std::uint64_t g, std::uint64_t x) {
            return self.act_inv(g, x);
        })
        .def("basepoint", &group_actions::ZpStarAction::basepoint)
        .def("serialize", [](const group_actions::ZpStarAction& self, std::uint64_t x) {
            return bytes_to_pybytes(self.serialize(x));
        })
        .def("deserialize", [](const group_actions::ZpStarAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::ZpStarAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        });

    py::class_<::GroupElement>(m, "CSIDHGroupElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const ::GroupElement& self, const ::GroupElement& other) {
            return group_actions::CSIDHGroup().eq(self, other);
        })
        .def("inverse", &::GroupElement::inverse)
        .def("compose", &::GroupElement::compose, py::arg("other"))
        .def("reduce", &::GroupElement::reduce)
        .def("to_list", [](const ::GroupElement& self) {
            return group_actions::CSIDHGroup().to_list(self);
        })
        .def("serialize", [](const ::GroupElement& self) {
            return bytes_to_pybytes(group_actions::CSIDHGroup().serialize(self));
        })
        .def("to_bytes", [](const ::GroupElement& self) {
            return bytes_to_pybytes(group_actions::CSIDHGroup().serialize(self));
        })
        .def_static("from_list", [](const std::vector<int>& values) {
            return group_actions::CSIDHGroup().from_list(values);
        }, py::arg("values"))
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::CSIDHGroup().deserialize(bytes_from_pybytes(blob));
        }, py::arg("blob"))
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::CSIDHGroup().deserialize(bytes_from_pybytes(blob));
        }, py::arg("blob"));
    m.attr("CSIDHElement") = m.attr("CSIDHGroupElement");

    py::class_<::ScalarGroupElement>(m, "CSIFiShGroupElement", py::module_local())
        .def(py::init<>())
        .def(py::init([](py::object value) {
            return group_actions::csifish_group_element_from_decimal(decimal_from_py_int(value));
        }), py::arg("value"))
        .def("__eq__", [](const ::ScalarGroupElement& self, const ::ScalarGroupElement& other) {
            return group_actions::CSIFiShGroup().eq(self, other);
        })
        .def("inverse", &::ScalarGroupElement::inverse)
        .def("compose", &::ScalarGroupElement::compose, py::arg("other"))
        .def("to_int", [](const ::ScalarGroupElement& self) {
            return py_int_from_decimal(group_actions::csifish_group_element_decimal(self));
        })
        .def("__int__", [](const ::ScalarGroupElement& self) {
            return py_int_from_decimal(group_actions::csifish_group_element_decimal(self));
        })
        .def("to_decimal", &group_actions::csifish_group_element_decimal)
        .def("to_group_element", &::ScalarGroupElement::to_vector)
        .def("to_vector", &::ScalarGroupElement::to_vector)
        .def("to_csidh", &::ScalarGroupElement::to_vector)
        .def("serialize", [](const ::ScalarGroupElement& self) {
            return bytes_to_pybytes(group_actions::CSIFiShGroup().serialize(self));
        })
        .def("to_bytes", [](const ::ScalarGroupElement& self) {
            return bytes_to_pybytes(group_actions::CSIFiShGroup().serialize(self));
        })
        .def_static("from_decimal", &group_actions::csifish_group_element_from_decimal,
                    py::arg("decimal"))
        .def_static("from_group_element", &::ScalarGroupElement::from_vector, py::arg("g"))
        .def_static("from_vector", &::ScalarGroupElement::from_vector, py::arg("g"))
        .def_static("from_csidh", &::ScalarGroupElement::from_vector, py::arg("g"))
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::CSIFiShGroup().deserialize(bytes_from_pybytes(blob));
        }, py::arg("blob"))
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::CSIFiShGroup().deserialize(bytes_from_pybytes(blob));
        }, py::arg("blob"));
    m.attr("CSIFiShElement") = m.attr("CSIFiShGroupElement");

    py::class_<::Curve>(m, "CSIDHCurve", py::module_local())
        .def(py::init<>())
        .def("__eq__", &group_actions::csidh_curve_eq)
        .def("serialize", [](const ::Curve& self) {
            return bytes_to_pybytes(group_actions::serialize_csidh_curve(self));
        })
        .def("to_bytes", [](const ::Curve& self) {
            return bytes_to_pybytes(group_actions::serialize_csidh_curve(self));
        })
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::deserialize_csidh_curve(bytes_from_pybytes(blob));
        }, py::arg("blob"))
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::deserialize_csidh_curve(bytes_from_pybytes(blob));
        }, py::arg("blob"));
    m.attr("CSIFiShCurve") = m.attr("CSIDHCurve");

    py::class_<group_actions::CSIDHGroup>(m, "CSIDHGroup")
        .def(py::init<int, int>(), py::arg("sample_bound") = 2, py::arg("element_bound") = 2)
        .def("sample", &group_actions::CSIDHGroup::sample)
        .def("op", &group_actions::CSIDHGroup::op)
        .def("inv", &group_actions::CSIDHGroup::inv)
        .def("identity", &group_actions::CSIDHGroup::identity)
        .def("element_from_16_bytes", [](const group_actions::CSIDHGroup& self, py::bytes seed) {
            return self.element_from_16_bytes(seed_from_pybytes(seed));
        })
        .def("serialize", [](const group_actions::CSIDHGroup& self, const ::GroupElement& g) {
            return bytes_to_pybytes(self.serialize(g));
        })
        .def("deserialize", [](const group_actions::CSIDHGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::CSIDHGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("eq", &group_actions::CSIDHGroup::eq)
        .def("is_member", &group_actions::CSIDHGroup::is_member)
        .def_property_readonly("sample_bound", &group_actions::CSIDHGroup::sample_bound)
        .def_property_readonly("element_bound", &group_actions::CSIDHGroup::element_bound);

    py::class_<group_actions::CSIDHAction>(m, "CSIDHAction")
        .def(py::init<group_actions::CSIDHGroup>(), py::arg("group") = group_actions::CSIDHGroup())
        .def("group", [](const group_actions::CSIDHAction& self) -> const group_actions::CSIDHGroup& {
            return self.group();
        }, py::return_value_policy::reference_internal)
        .def("act", &group_actions::CSIDHAction::act)
        .def("act_inv", [](const group_actions::CSIDHAction& self,
                           const ::GroupElement& g,
                           const ::Curve& x) {
            return self.act_inv(g, x);
        })
        .def("basepoint", &group_actions::CSIDHAction::basepoint)
        .def("serialize", [](const group_actions::CSIDHAction& self, const ::Curve& x) {
            return bytes_to_pybytes(self.serialize(x));
        })
        .def("deserialize", [](const group_actions::CSIDHAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::CSIDHAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::CSIFiShGroup>(m, "CSIFiShGroup")
        .def(py::init<>())
        .def("sample", &group_actions::CSIFiShGroup::sample)
        .def("op", &group_actions::CSIFiShGroup::op)
        .def("inv", &group_actions::CSIFiShGroup::inv)
        .def("identity", &group_actions::CSIFiShGroup::identity)
        .def("element_from_16_bytes", [](const group_actions::CSIFiShGroup& self, py::bytes seed) {
            return self.element_from_16_bytes(seed_from_pybytes(seed));
        })
        .def("serialize", [](const group_actions::CSIFiShGroup& self,
                             const ::ScalarGroupElement& g) {
            return bytes_to_pybytes(self.serialize(g));
        })
        .def("deserialize", [](const group_actions::CSIFiShGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::CSIFiShGroup& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("eq", &group_actions::CSIFiShGroup::eq)
        .def("is_member", &group_actions::CSIFiShGroup::is_member);
    py::class_<group_actions::CSIFiShAction>(m, "CSIFiShAction")
        .def(py::init<group_actions::CSIFiShGroup>(), py::arg("group") = group_actions::CSIFiShGroup())
        .def("group", [](const group_actions::CSIFiShAction& self) -> const group_actions::CSIFiShGroup& {
            return self.group();
        }, py::return_value_policy::reference_internal)
        .def("act", &group_actions::CSIFiShAction::act)
        .def("act_inv", [](const group_actions::CSIFiShAction& self,
                           const ::ScalarGroupElement& g,
                           const ::Curve& x) {
            return self.act_inv(g, x);
        })
        .def("basepoint", &group_actions::CSIFiShAction::basepoint)
        .def("serialize", [](const group_actions::CSIFiShAction& self, const ::Curve& x) {
            return bytes_to_pybytes(self.serialize(x));
        })
        .def("deserialize", [](const group_actions::CSIFiShAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        })
        .def("from_bytes", [](const group_actions::CSIFiShAction& self, py::bytes blob) {
            return self.deserialize(bytes_from_pybytes(blob));
        });
    m.def("sample_less_base_element", &group_actions::sample_less_base_element);
    m.def("sample_meds_base_element", &group_actions::sample_meds_base_element);
    m.def("sample_alteq_base_element", &group_actions::sample_alteq_base_element);
    m.def("csidh_base_curve", []() {
        return group_actions::CSIDHAction().basepoint();
    });
    m.attr("ALTEQ_LAMBDA") = group_actions::alteq_params::lambda;
    m.attr("ALTEQ_N") = group_actions::alteq_params::n;
    m.attr("ALTEQ_LEN") = group_actions::alteq_params::len;
    m.attr("ALTEQ_PRIME") = group_actions::alteq_params::prime;
    m.attr("ALTEQ_C") = group_actions::alteq_params::c;
    m.attr("ALTEQ_K") = group_actions::alteq_params::k;
    m.attr("ALTEQ_ROUND") = group_actions::alteq_params::round;
    m.attr("ALTEQ_group_bytes") = group_actions::alteq_group_serialized_size();
    m.attr("ALTEQ_set_bytes") = group_actions::alteq_set_serialized_size();
    m.attr("LESS_N") = group_actions::less_params::n;
    m.attr("LESS_K") = group_actions::less_params::k;
    m.attr("LESS_Q") = group_actions::less_params::q;
    m.attr("LESS_group_bytes") = group_actions::less_group_serialized_size();
    m.attr("LESS_set_bytes") = group_actions::less_set_serialized_size();
    m.attr("MEDS_m") = MEDS_m;
    m.attr("MEDS_n") = MEDS_n;
    m.attr("MEDS_k") = MEDS_k;
    m.attr("MEDS_p") = MEDS_p;
    m.attr("MEDS_group_bytes") = group_actions::meds_group_serialized_size();
    m.attr("MEDS_set_bytes") = group_actions::meds_set_serialized_size();
    m.attr("CSIDH_group_bytes") = group_actions::csidh_group_serialized_size();
    m.attr("CSIDH_curve_bytes") = group_actions::csidh_curve_serialized_size();
    m.attr("CSIFiSh_group_bytes") = group_actions::csifish_group_serialized_size();
    m.attr("CSIFiSh_curve_bytes") = group_actions::csidh_curve_serialized_size();
    m.attr("CSIFiSh_class_group_order") =
        py_int_from_decimal(class_group_order_decimal());
    m.attr("CSIFiSh_class_group_order_decimal") =
        py::str(class_group_order_decimal());

    py::class_<ALTEQParameters>(m, "ALTEQParameters")
        .def(py::init([](std::uint64_t n, std::uint64_t R, std::uint64_t s) {
            auto group = std::make_shared<group_actions::ALTEQGroup>();
            return ALTEQParameters(n, group_actions::ALTEQAction(group), R, s);
        }), py::arg("n"), py::arg("R"), py::arg("s") = 1)
        .def_readwrite("n", &ALTEQParameters::n)
        .def_readwrite("R", &ALTEQParameters::R)
        .def_readwrite("s", &ALTEQParameters::s)
        .def_readwrite("action", &ALTEQParameters::action)
        .def_property_readonly("PROTOCOL_ID", [](const ALTEQParameters& self) {
            return bytes_to_pybytes(self.protocol_id);
        });

    py::class_<MEDSParameters>(m, "MEDSParameters")
        .def(py::init([](std::uint64_t n, std::uint64_t R, std::uint64_t s) {
            auto group = std::make_shared<group_actions::MEDSGroup>();
            return MEDSParameters(n, group_actions::MEDSAction(group), R, s);
        }), py::arg("n"), py::arg("R"), py::arg("s") = 1)
        .def_readwrite("n", &MEDSParameters::n)
        .def_readwrite("R", &MEDSParameters::R)
        .def_readwrite("s", &MEDSParameters::s)
        .def_readwrite("action", &MEDSParameters::action)
        .def_property_readonly("PROTOCOL_ID", [](const MEDSParameters& self) {
            return bytes_to_pybytes(self.protocol_id);
        });

    py::class_<LESSParameters>(m, "LESSParameters")
        .def(py::init([](std::uint64_t n, std::uint64_t R, std::uint64_t s) {
            auto group = std::make_shared<group_actions::LESSGroup>();
            return LESSParameters(n, group_actions::LESSAction(group), R, s);
        }), py::arg("n"), py::arg("R"), py::arg("s") = 1)
        .def_readwrite("n", &LESSParameters::n)
        .def_readwrite("R", &LESSParameters::R)
        .def_readwrite("s", &LESSParameters::s)
        .def_readwrite("action", &LESSParameters::action)
        .def_property_readonly("PROTOCOL_ID", [](const LESSParameters& self) {
            return bytes_to_pybytes(self.protocol_id);
        });

    py::class_<ZpStarParameters>(m, "ZpStarParameters")
        .def(py::init([](std::uint64_t n, std::uint64_t R, std::uint64_t s) {
            group_actions::ZpStarGroup group;
            return ZpStarParameters(n, group_actions::ZpStarAction(group), R, s);
        }), py::arg("n"), py::arg("R"), py::arg("s") = 1)
        .def_readwrite("n", &ZpStarParameters::n)
        .def_readwrite("R", &ZpStarParameters::R)
        .def_readwrite("s", &ZpStarParameters::s)
        .def_readwrite("action", &ZpStarParameters::action)
        .def_property_readonly("PROTOCOL_ID", [](const ZpStarParameters& self) {
            return bytes_to_pybytes(self.protocol_id);
        });

    py::class_<CSIDHParameters>(m, "CSIDHParameters")
        .def(py::init([](std::uint64_t n,
                         std::uint64_t R,
                         std::uint64_t s,
                         int sample_bound,
                         int element_bound) {
            group_actions::CSIDHGroup group(sample_bound, element_bound);
            return CSIDHParameters(n, group_actions::CSIDHAction(group), R, s);
        }), py::arg("n"), py::arg("R"), py::arg("s") = 1, py::arg("sample_bound") = 2,
            py::arg("element_bound") = 2)
        .def_readwrite("n", &CSIDHParameters::n)
        .def_readwrite("R", &CSIDHParameters::R)
        .def_readwrite("s", &CSIDHParameters::s)
        .def_readwrite("action", &CSIDHParameters::action)
        .def_property_readonly("PROTOCOL_ID", [](const CSIDHParameters& self) {
            return bytes_to_pybytes(self.protocol_id);
        });

    py::class_<CSIFiShParameters>(m, "CSIFiShParameters")
        .def(py::init([](std::uint64_t n, std::uint64_t R, std::uint64_t s) {
            group_actions::CSIFiShGroup group;
            return CSIFiShParameters(n, group_actions::CSIFiShAction(group), R, s);
        }), py::arg("n"), py::arg("R"), py::arg("s") = 1)
        .def_readwrite("n", &CSIFiShParameters::n)
        .def_readwrite("R", &CSIFiShParameters::R)
        .def_readwrite("s", &CSIFiShParameters::s)
        .def_readwrite("action", &CSIFiShParameters::action)
        .def_property_readonly("PROTOCOL_ID", [](const CSIFiShParameters& self) {
            return bytes_to_pybytes(self.protocol_id);
        });
    bind_secret_key<ALTEQSecretKey>(m, "ALTEQSecretKey");
    bind_public_key<ALTEQPublicKey>(m, "ALTEQPublicKey");
    bind_secret_key<MEDSSecretKey>(m, "MEDSSecretKey");
    bind_public_key<MEDSPublicKey>(m, "MEDSPublicKey");
    bind_secret_key<LESSSecretKey>(m, "LESSSecretKey");
    bind_public_key<LESSPublicKey>(m, "LESSPublicKey");
    bind_secret_key<ZpStarSecretKey>(m, "ZpStarSecretKey");
    bind_public_key<ZpStarPublicKey>(m, "ZpStarPublicKey");
    bind_secret_key<CSIDHSecretKey>(m, "CSIDHSecretKey");
    bind_public_key<CSIDHPublicKey>(m, "CSIDHPublicKey");
    bind_secret_key<CSIFiShSecretKey>(m, "CSIFiShSecretKey");
    bind_public_key<CSIFiShPublicKey>(m, "CSIFiShPublicKey");

    auto alteq_row_sig = py::class_<ALTEQRowSignature>(m, "ALTEQRowSignature");
    bind_row_signature_common(alteq_row_sig);
    auto meds_row_sig = py::class_<MEDSRowSignature>(m, "MEDSRowSignature");
    bind_row_signature_common(meds_row_sig);
    auto less_row_sig = py::class_<LESSRowSignature>(m, "LESSRowSignature");
    bind_row_signature_common(less_row_sig);
    auto zp_row_sig = py::class_<ZpStarRowSignature>(m, "ZpStarRowSignature");
    bind_row_signature_common(zp_row_sig);
    auto csidh_row_sig = py::class_<CSIDHRowSignature>(m, "CSIDHRowSignature");
    bind_row_signature_common(csidh_row_sig);
    auto csifish_row_sig = py::class_<CSIFiShRowSignature>(m, "CSIFiShRowSignature");
    bind_row_signature_common(csifish_row_sig);

    bind_signature<ALTEQSignature>(m, "ALTEQSignature");
    bind_signature<MEDSSignature>(m, "MEDSSignature");
    bind_signature<LESSSignature>(m, "LESSSignature");
    bind_signature<ZpStarSignature>(m, "ZpStarSignature");
    bind_signature<CSIDHSignature>(m, "CSIDHSignature");
    bind_signature<CSIFiShSignature>(m, "CSIFiShSignature");

    bind_presignature<ALTEQPresignature>(m, "ALTEQPresignature");
    bind_presignature<MEDSPresignature>(m, "MEDSPresignature");
    bind_presignature<LESSPresignature>(m, "LESSPresignature");
    bind_presignature<ZpStarPresignature>(m, "ZpStarPresignature");
    bind_presignature<CSIDHPresignature>(m, "CSIDHPresignature");
    bind_presignature<CSIFiShPresignature>(m, "CSIFiShPresignature");

    bind_signer<ALTEQSigner>(m, "ALTEQSigner");
    bind_verifier<ALTEQVerifier>(m, "ALTEQVerifier");
    bind_buyer<ALTEQBuyer, ALTEQSigner>(m, "ALTEQBuyer");
    bind_seller<ALTEQSeller, ALTEQVerifier>(m, "ALTEQSeller");

    bind_signer<MEDSSigner>(m, "MEDSSigner");
    bind_verifier<MEDSVerifier>(m, "MEDSVerifier");
    bind_buyer<MEDSBuyer, MEDSSigner>(m, "MEDSBuyer");
    bind_seller<MEDSSeller, MEDSVerifier>(m, "MEDSSeller");

    bind_signer<LESSSigner>(m, "LESSSigner");
    bind_verifier<LESSVerifier>(m, "LESSVerifier");
    bind_buyer<LESSBuyer, LESSSigner>(m, "LESSBuyer");
    bind_seller<LESSSeller, LESSVerifier>(m, "LESSSeller");

    bind_signer<ZpStarSigner>(m, "ZpStarSigner");
    bind_verifier<ZpStarVerifier>(m, "ZpStarVerifier");
    bind_buyer<ZpStarBuyer, ZpStarSigner>(m, "ZpStarBuyer");
    bind_seller<ZpStarSeller, ZpStarVerifier>(m, "ZpStarSeller");

    bind_signer<CSIDHSigner>(m, "CSIDHSigner");
    bind_verifier<CSIDHVerifier>(m, "CSIDHVerifier");
    bind_buyer<CSIDHBuyer, CSIDHSigner>(m, "CSIDHBuyer");
    bind_seller<CSIDHSeller, CSIDHVerifier>(m, "CSIDHSeller");

    bind_signer<CSIFiShSigner>(m, "CSIFiShSigner");
    bind_verifier<CSIFiShVerifier>(m, "CSIFiShVerifier");
    bind_buyer<CSIFiShBuyer, CSIFiShSigner>(m, "CSIFiShBuyer");
    bind_seller<CSIFiShSeller, CSIFiShVerifier>(m, "CSIFiShSeller");
}
