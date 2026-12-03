// Python module adaptor_signature_c_less: the GATOR protocol over LESS.
// Linked with this action's core only (see AdaptorSignatureC/CMakeLists.txt).

#include "LESSAction.hpp"

#include "BindingHelpers.hpp"
#include "ProtocolInstantiation.hpp"

GATOR_INSTANTIATE_PROTOCOL(group_actions::LESSAction)

using LESSParameters = Parameters<group_actions::LESSAction>;

PYBIND11_MODULE(adaptor_signature_c_less, m) {
    m.doc() = "Native C++ adaptor signature (GATOR) over LESS";

    bind_operation_profile(m);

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
    m.def("sample_less_base_element", &group_actions::sample_less_base_element);
    m.attr("LESS_N") = group_actions::less_params::n;
    m.attr("LESS_K") = group_actions::less_params::k;
    m.attr("LESS_Q") = group_actions::less_params::q;
    m.attr("LESS_group_bytes") = group_actions::less_group_serialized_size();
    m.attr("LESS_set_bytes") = group_actions::less_set_serialized_size();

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

    bind_protocol<group_actions::LESSAction>(m, "LESS");
}
