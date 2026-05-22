#include "LESSAction.hpp"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <array>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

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

} // namespace

PYBIND11_MODULE(less_action_py, m) {
    m.doc() = "Python wrapper for the LESS monomial group action";

    py::class_<group_actions::LESSSetElement>(m, "SetElement")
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
        .def("serialize_full", [](const group_actions::LESSSetElement& self) {
            return bytes_to_pybytes(self.serialize_full());
        })
        .def("serialize_compressed", [](const group_actions::LESSSetElement& self) {
            return bytes_to_pybytes(self.serialize_compressed());
        })
        .def_static("from_list", &group_actions::LESSSetElement::from_list)
        .def_static("deserialize", [](py::bytes blob) {
            return group_actions::LESSSetElement::deserialize(bytes_from_pybytes(blob));
        })
        .def_static("from_bytes", [](py::bytes blob) {
            return group_actions::LESSSetElement::deserialize(bytes_from_pybytes(blob));
        });

    py::class_<group_actions::LESSGroupElement>(m, "GroupElement")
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

    m.def("sample_group_element", []() {
        return group_actions::LESSGroup().sample();
    });
    m.def("seed_to_group_element", [](py::bytes seed) {
        return group_actions::LESSGroup().element_from_16_bytes(seed_from_pybytes(seed));
    });
    m.def("compose", [](const group_actions::LESSGroupElement& lhs,
                        const group_actions::LESSGroupElement& rhs) {
        return group_actions::LESSGroup().op(lhs, rhs);
    });
    m.def("sample_base_element", &group_actions::sample_less_base_element);
    m.def("act", [](const group_actions::LESSGroupElement& g,
                    const group_actions::LESSSetElement& x) {
        auto group = std::make_shared<group_actions::LESSGroup>();
        return group_actions::LESSAction(group).act(g, x);
    });
    m.def("equal_set_elements", [](const group_actions::LESSSetElement& x,
                                   const group_actions::LESSSetElement& y) {
        return x == y;
    });

    m.attr("LESS_N") = group_actions::less_params::n;
    m.attr("LESS_K") = group_actions::less_params::k;
    m.attr("LESS_Q") = group_actions::less_params::q;
    m.attr("LESS_group_bytes") = group_actions::less_group_serialized_size();
    m.attr("LESS_set_bytes") = group_actions::less_set_serialized_size();
}
