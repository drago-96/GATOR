// Python module adaptor_signature_c_zpstar: the GATOR protocol over ZpStar.
// Linked with this action's core only (see AdaptorSignatureC/CMakeLists.txt).

#include "ZpStarAction.hpp"

#include "BindingHelpers.hpp"
#include "ProtocolInstantiation.hpp"

GATOR_INSTANTIATE_PROTOCOL(group_actions::ZpStarAction)

using ZpStarParameters = Parameters<group_actions::ZpStarAction>;

PYBIND11_MODULE(adaptor_signature_c_zpstar, m) {
    m.doc() = "Native C++ adaptor signature (GATOR) over ZpStar";

    bind_operation_profile(m);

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

    bind_protocol<group_actions::ZpStarAction>(m, "ZpStar");
}
