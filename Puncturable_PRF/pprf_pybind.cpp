// #include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <cstring>

#include "pprf.h"

namespace py = pybind11;


pprf::Bytes bytes_from_pybytes(const py::bytes& value) {
    std::string s = value;
    return pprf::Bytes(s.begin(), s.end());
}

py::bytes bytes_to_pybytes(const pprf::Bytes& bytes) {
    return py::bytes(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}


static pprf::Seed seed_from_pybytes(const py::bytes& value) {
    std::string s = value;
    if (s.size() != pprf::OUT_LEN) {
        throw std::invalid_argument("seed must be exactly 16 bytes");
    }
    pprf::Seed out{};
    std::memcpy(out.data(), s.data(), pprf::OUT_LEN);
    return out;
}


py::bytes seed_to_pybytes(const pprf::Seed& seed) {
    return py::bytes(reinterpret_cast<const char*>(seed.data()), seed.size());
}

static py::bytes bytes_from_output(const pprf::Output& out) {
    return py::bytes(reinterpret_cast<const char*>(out.data()), out.size());
}


PYBIND11_MODULE(pprf_native, m) {
    m.doc() = "Puncturable PRF bindings";

    // Map your C++ errors to Python ValueError for clean debugging
    py::register_exception_translator([](std::exception_ptr p) {
        try {
            if (p) std::rethrow_exception(p);
        } catch (const pprf::OutOfRange& e) {
            PyErr_SetString(PyExc_ValueError, e.what());
        } catch (const pprf::InvalidKeyBlob& e) {
            PyErr_SetString(PyExc_ValueError, e.what());
        }
    });


    py::class_<pprf::NodeKey>(m, "NodeKey", py::module_local())
        .def(py::init<>())
        .def_readwrite("index", &pprf::NodeKey::index)
        .def_readwrite("level", &pprf::NodeKey::level)
        .def_property("key",
            [](const pprf::NodeKey& self) {
                // return bytes_from_output(self.key);
                return seed_to_pybytes(self.key);
            },
            [](pprf::NodeKey& self, py::bytes value) {
                self.key = seed_from_pybytes(value);
            });


    py::class_<pprf::PuncturablePRF>(m, "PuncturablePRF")
        .def(py::init<>())
        .def(py::init([](py::bytes seed) {
            return pprf::PuncturablePRF(seed_from_pybytes(seed));
        }), py::arg("seed"))
        .def_property("seed",
            [](const pprf::PuncturablePRF& self) {
                return seed_to_pybytes(self.seed);
            },
            [](pprf::PuncturablePRF& self, py::bytes seed) {
                self.seed = seed_from_pybytes(seed);
            })
        .def("serialize", [](const pprf::PuncturablePRF& self) {
            return bytes_to_pybytes(self.serialize());
        })
        .def("eval", [](const pprf::PuncturablePRF& self, std::uint64_t n, std::uint64_t pos) {
            return seed_to_pybytes(self.eval(n, pos));
        }, py::arg("n"), py::arg("pos"))
        .def("puncture", &pprf::PuncturablePRF::puncture, py::arg("n"), py::arg("punctured_index"))
        .def("puncture_standard",
             &pprf::PuncturablePRF::puncture_standard,
             py::arg("n"),
             py::arg("punctured_index"))
        .def("puncture_minimal_cover",
             &pprf::PuncturablePRF::puncture_minimal_cover,
             py::arg("n"),
             py::arg("punctured_index"))
        .def_static("generate", &pprf::PuncturablePRF::generate)
        .def_static("deserialize", [](py::bytes blob) {
            return pprf::PuncturablePRF::deserialize(bytes_from_pybytes(blob));
        }, py::arg("blob"))
        .def_static("from_bytes", [](py::bytes blob) {
            return pprf::PuncturablePRF::deserialize(bytes_from_pybytes(blob));
        }, py::arg("blob"));


    py::class_<pprf::PuncturedKey>(m, "PuncturedKey")
        .def(py::init([](py::bytes blob) {
            return pprf::PuncturedKey::deserialize(bytes_from_pybytes(blob));
        }), py::arg("blob"))
        .def_property_readonly("n", &pprf::PuncturedKey::n)
        .def_property_readonly("punctured_index", &pprf::PuncturedKey::punctured_index)
        .def_property_readonly("tree_level", &pprf::PuncturedKey::tree_level)
        .def_property_readonly("path_keys", [](const pprf::PuncturedKey& self) {
            return self.path_keys();
        })
        .def("serialize", [](const pprf::PuncturedKey& self) {
            return bytes_to_pybytes(self.serialize());
        })
        .def("partial_evaluate", [](const pprf::PuncturedKey& self,
                                    std::uint64_t pos) -> py::object {
            auto out_opt = self.partial_evaluate(pos);
            if (!out_opt.has_value()) {
                return py::none();
            }
            return bytes_from_output(*out_opt);
        }, py::arg("pos"))
        .def("eval", [](const pprf::PuncturedKey& self, std::uint64_t pos) -> py::object {
            auto out_opt = self.eval(pos);
            if (!out_opt.has_value()) {
                return py::none();
            }
            return bytes_from_output(*out_opt);
        }, py::arg("pos"))
        .def_static("deserialize", [](py::bytes blob) {
            return pprf::PuncturedKey::deserialize(bytes_from_pybytes(blob));
        }, py::arg("blob"))
        .def_static("from_bytes", [](py::bytes blob) {
            return pprf::PuncturedKey::deserialize(bytes_from_pybytes(blob));
        }, py::arg("blob"));


    m.def("generate_seed", []() {
        auto seed = pprf::generate_seed();
        return py::bytes(reinterpret_cast<const char*>(seed.data()), seed.size());
    });

    m.def("serialize_seed", [](py::bytes seed_bytes) {
        return bytes_to_pybytes(pprf::serialize_seed(seed_from_pybytes(seed_bytes)));
    });

    m.def("deserialize_seed", [](py::bytes blob) {
        return bytes_from_output(pprf::deserialize_seed(bytes_from_pybytes(blob)));
    });

    m.def("puncture", [](py::bytes seed_bytes, std::uint64_t n, std::uint64_t i_star) {
        auto seed = seed_from_pybytes(seed_bytes);
        auto blob = pprf::puncture(seed, n, i_star);
        return bytes_to_pybytes(blob);
    });

    m.def("puncture_standard", [](py::bytes seed_bytes, std::uint64_t n, std::uint64_t i_star) {
        auto seed = seed_from_pybytes(seed_bytes);
        auto blob = pprf::puncture_standard(seed, n, i_star);
        return bytes_to_pybytes(blob);
    });

    m.def("puncture_minimal_cover", [](py::bytes seed_bytes, std::uint64_t n, std::uint64_t i_star) {
        auto seed = seed_from_pybytes(seed_bytes);
        auto blob = pprf::puncture_minimal_cover(seed, n, i_star);
        return bytes_to_pybytes(blob);
    });

    m.def("puncture_key", [](py::bytes seed_bytes, std::uint64_t n, std::uint64_t i_star) {
        auto seed = seed_from_pybytes(seed_bytes);
        return pprf::puncture_key(seed, n, i_star);
    });

    m.def("puncture_key_standard", [](py::bytes seed_bytes, std::uint64_t n, std::uint64_t i_star) {
        auto seed = seed_from_pybytes(seed_bytes);
        return pprf::puncture_key_standard(seed, n, i_star);
    });

    m.def("puncture_key_minimal_cover", [](py::bytes seed_bytes, std::uint64_t n, std::uint64_t i_star) {
        auto seed = seed_from_pybytes(seed_bytes);
        return pprf::puncture_key_minimal_cover(seed, n, i_star);
    });

    m.def("eval", [](py::bytes pk_bytes, std::uint64_t pos) -> py::object {
        auto blob = bytes_from_pybytes(pk_bytes);
        auto out_opt = pprf::eval(blob, pos);
        if (!out_opt.has_value()) {
            return py::none();
        }
        return bytes_from_output(*out_opt);
    });

    m.def("eval_full", [](py::bytes seed_bytes, std::uint64_t n, std::uint64_t pos) {
        auto seed = seed_from_pybytes(seed_bytes);
        auto out = pprf::eval_full(seed, n, pos);
        return bytes_from_output(out);
    });
}
