// Python module adaptor_signature_c_alteq: the GATOR protocol over ALTEQ.
// Linked with this action's core only (see AdaptorSignatureC/CMakeLists.txt).

#include "ALTEQAction.hpp"

#include "BindingHelpers.hpp"
#include "ProtocolInstantiation.hpp"

GATOR_INSTANTIATE_PROTOCOL(group_actions::ALTEQAction)

using ALTEQParameters = Parameters<group_actions::ALTEQAction>;

PYBIND11_MODULE(adaptor_signature_c_alteq, m) {
    m.doc() = "Native C++ adaptor signature (GATOR) over ALTEQ";

    bind_operation_profile(m);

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
    m.def("sample_alteq_base_element", &group_actions::sample_alteq_base_element);
    m.attr("ALTEQ_LAMBDA") = group_actions::alteq_params::lambda;
    m.attr("ALTEQ_N") = group_actions::alteq_params::n;
    m.attr("ALTEQ_LEN") = group_actions::alteq_params::len;
    m.attr("ALTEQ_PRIME") = group_actions::alteq_params::prime;
    m.attr("ALTEQ_C") = group_actions::alteq_params::c;
    m.attr("ALTEQ_K") = group_actions::alteq_params::k;
    m.attr("ALTEQ_ROUND") = group_actions::alteq_params::round;
    m.attr("ALTEQ_group_bytes") = group_actions::alteq_group_serialized_size();
    m.attr("ALTEQ_set_bytes") = group_actions::alteq_set_serialized_size();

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

    bind_protocol<group_actions::ALTEQAction>(m, "ALTEQ");
}
