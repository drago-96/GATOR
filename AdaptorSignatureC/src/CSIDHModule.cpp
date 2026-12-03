// Python module adaptor_signature_c_csidh: the GATOR protocol over CSIDH and CSI-FiSh.
// Linked with this action's core only (see AdaptorSignatureC/CMakeLists.txt).

#include "CSIDHAction.hpp"
#include "CSIFiShAction.hpp"

#include "BindingHelpers.hpp"
#include "ProtocolInstantiation.hpp"

GATOR_INSTANTIATE_PROTOCOL(group_actions::CSIDHAction)
GATOR_INSTANTIATE_PROTOCOL(group_actions::CSIFiShAction)

using CSIDHParameters = Parameters<group_actions::CSIDHAction>;
using CSIFiShParameters = Parameters<group_actions::CSIFiShAction>;

PYBIND11_MODULE(adaptor_signature_c_csidh, m) {
    m.doc() = "Native C++ adaptor signature (GATOR) over CSIDH and CSI-FiSh";

    bind_operation_profile(m);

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
    m.def("csidh_base_curve", []() {
        return group_actions::CSIDHAction().basepoint();
    });
    m.attr("CSIDH_group_bytes") = group_actions::csidh_group_serialized_size();
    m.attr("CSIDH_curve_bytes") = group_actions::csidh_curve_serialized_size();
    m.attr("CSIFiSh_group_bytes") = group_actions::csifish_group_serialized_size();
    m.attr("CSIFiSh_curve_bytes") = group_actions::csidh_curve_serialized_size();
    m.attr("CSIFiSh_class_group_order") =
        py_int_from_decimal(class_group_order_decimal());
    m.attr("CSIFiSh_class_group_order_decimal") =
        py::str(class_group_order_decimal());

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

    bind_protocol<group_actions::CSIDHAction>(m, "CSIDH");
    bind_protocol<group_actions::CSIFiShAction>(m, "CSIFiSh");
}
