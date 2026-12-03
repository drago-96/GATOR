#include "MEDSAction.hpp"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <array>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" {
#include "matrixmod.h"
#include "meds.h"
#include "meds_extensions.h"
}

namespace py = pybind11;

namespace {

std::vector<std::uint8_t> bytes_from_pybytes(const py::bytes& value) {
    std::string s = value;
    return std::vector<std::uint8_t>(s.begin(), s.end());
}

py::bytes bytes_to_pybytes(const std::vector<std::uint8_t>& bytes) {
    return py::bytes(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

std::array<std::uint8_t, 16> seed_from_pybytes(const py::bytes& value) {
    std::string s = value;
    if (s.size() != 16) {
        throw std::invalid_argument("seed must be exactly 16 bytes");
    }
    std::array<std::uint8_t, 16> out{};
    std::memcpy(out.data(), s.data(), out.size());
    return out;
}

bool is_systematizable(const group_actions::MEDSSetElement& x) {
    std::vector<pmod_mat_t> tmp = x.data();
    return pmod_mat_syst_ct(tmp.data(), MEDS_k, MEDS_m * MEDS_n) == 0;
}

bool is_systematic(const group_actions::MEDSSetElement& x) {
    const std::vector<pmod_mat_t>& data = x.data();
    for (int row = 0; row < MEDS_k; ++row) {
        for (int col = 0; col < MEDS_k; ++col) {
            const pmod_mat_t expected = row == col ? 1 : 0;
            if (data[row * MEDS_m * MEDS_n + col] != expected) {
                return false;
            }
        }
    }
    return true;
}

bool has_correct_rank(const group_actions::MEDSSetElement& x) {
    std::vector<pmod_mat_t> tmp = x.data();
    return pmod_mat_rref(tmp.data(), MEDS_k, MEDS_m * MEDS_n, nullptr) == MEDS_k;
}

} // namespace

PYBIND11_MODULE(meds_action_py, m) {
    m.doc() = "Python wrapper for the MEDS group action";

    py::class_<group_actions::MEDSSetElement>(m, "SetElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const group_actions::MEDSSetElement& self,
                          const group_actions::MEDSSetElement& other) {
            return self == other;
        })
        .def("__deepcopy__", [](const group_actions::MEDSSetElement& self, py::dict) {
            return self;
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
        })
        .def(py::pickle(
            [](const group_actions::MEDSSetElement& self) {
                return bytes_to_pybytes(self.serialize());
            },
            [](py::bytes blob) {
                return group_actions::MEDSSetElement::deserialize(bytes_from_pybytes(blob));
            }));

    py::class_<group_actions::MEDSGroupElement>(m, "GroupElement", py::module_local())
        .def(py::init<>())
        .def("__eq__", [](const group_actions::MEDSGroupElement& self,
                          const group_actions::MEDSGroupElement& other) {
            return self == other;
        })
        .def("__deepcopy__", [](const group_actions::MEDSGroupElement& self, py::dict) {
            return self;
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
        })
        .def(py::pickle(
            [](const group_actions::MEDSGroupElement& self) {
                return bytes_to_pybytes(self.serialize());
            },
            [](py::bytes blob) {
                return group_actions::MEDSGroupElement::deserialize(bytes_from_pybytes(blob));
            }));

    m.def("sample_base_element", &group_actions::sample_meds_base_element);
    m.def("sample_group_element", []() {
        return group_actions::MEDSGroup().sample();
    });
    m.def("act", [](const group_actions::MEDSGroupElement& g,
                    const group_actions::MEDSSetElement& x) {
        auto group = std::make_shared<group_actions::MEDSGroup>();
        return group_actions::MEDSAction(group).act(g, x);
    });
    m.def("compose", [](const group_actions::MEDSGroupElement& lhs,
                        const group_actions::MEDSGroupElement& rhs) {
        return group_actions::MEDSGroup().op(lhs, rhs);
    });
    m.def("equal", [](const group_actions::MEDSSetElement& x,
                      const group_actions::MEDSSetElement& y) {
        return x == y;
    });
    m.def("is_systematizable", &is_systematizable);
    m.def("is_systematic", &is_systematic);
    m.def("has_correct_rank", &has_correct_rank);
    m.def("seed_to_group_element", [](py::bytes seed) {
        return group_actions::MEDSGroup().element_from_16_bytes(seed_from_pybytes(seed));
    });

    m.attr("MEDS_k") = MEDS_k;
    m.attr("MEDS_m") = MEDS_m;
    m.attr("MEDS_n") = MEDS_n;
    m.attr("MEDS_p") = MEDS_p;
}
