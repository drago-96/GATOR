#include "ALTEQAction.hpp"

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

PYBIND11_MODULE(alteq_action_py, m) {
    m.doc() = "Python wrapper for the ALTEQ alternating trilinear form group action";

    py::class_<group_actions::ALTEQSetElement>(m, "SetElement", py::module_local())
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

    py::class_<group_actions::ALTEQGroupElement>(m, "GroupElement", py::module_local())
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

    m.def("sample_group_element", []() {
        return group_actions::ALTEQGroup().sample();
    });
    m.def("seed_to_group_element", [](py::bytes seed) {
        return group_actions::ALTEQGroup().element_from_16_bytes(seed_from_pybytes(seed));
    });
    m.def("compose", [](const group_actions::ALTEQGroupElement& lhs,
                        const group_actions::ALTEQGroupElement& rhs) {
        return group_actions::ALTEQGroup().op(lhs, rhs);
    });
    m.def("sample_base_element", &group_actions::sample_alteq_base_element);
    m.def("act", [](const group_actions::ALTEQGroupElement& g,
                    const group_actions::ALTEQSetElement& x) {
        auto group = std::make_shared<group_actions::ALTEQGroup>();
        return group_actions::ALTEQAction(group).act(g, x);
    });
    m.def("equal_set_elements", [](const group_actions::ALTEQSetElement& x,
                                   const group_actions::ALTEQSetElement& y) {
        return x == y;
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
}
