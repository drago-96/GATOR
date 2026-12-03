// Python module adaptor_signature_c_meds: the GATOR protocol over MEDS.
// Linked with this action's core only (see AdaptorSignatureC/CMakeLists.txt).

#include "MEDSAction.hpp"

#include "BindingHelpers.hpp"
#include "ProtocolInstantiation.hpp"

GATOR_INSTANTIATE_PROTOCOL(group_actions::MEDSAction)

using MEDSParameters = Parameters<group_actions::MEDSAction>;

PYBIND11_MODULE(adaptor_signature_c_meds, m) {
    m.doc() = "Native C++ adaptor signature (GATOR) over MEDS";

    bind_operation_profile(m);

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
    m.def("sample_meds_base_element", &group_actions::sample_meds_base_element);
    m.attr("MEDS_m") = MEDS_m;
    m.attr("MEDS_n") = MEDS_n;
    m.attr("MEDS_k") = MEDS_k;
    m.attr("MEDS_p") = MEDS_p;
    m.attr("MEDS_group_bytes") = group_actions::meds_group_serialized_size();
    m.attr("MEDS_set_bytes") = group_actions::meds_set_serialized_size();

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

    bind_protocol<group_actions::MEDSAction>(m, "MEDS");
}
