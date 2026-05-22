#include "CSIDHAction.hpp"
#include "CSIFiShAction.hpp"

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace py = pybind11;

namespace {

class PrivateKeyCompat {
public:
    PrivateKeyCompat() : g_(group_actions::CSIDHGroup().identity()) {}
    explicit PrivateKeyCompat(const GroupElement& g) : g_(g) {}

    const GroupElement& group() const { return g_; }

private:
    GroupElement g_;
};

std::vector<std::uint8_t> bytes_from_pybytes(py::bytes b) {
    std::string s = b;
    return std::vector<std::uint8_t>(s.begin(), s.end());
}

py::bytes bytes_to_pybytes(const std::vector<std::uint8_t>& bytes) {
    return py::bytes(reinterpret_cast<const char*>(bytes.data()), bytes.size());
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

group_actions::CSIDHGroup csidh_group() {
    return group_actions::CSIDHGroup();
}

group_actions::CSIFiShGroup csifish_group() {
    return group_actions::CSIFiShGroup();
}

group_actions::CSIDHAction csidh_action() {
    return group_actions::CSIDHAction(csidh_group());
}

group_actions::CSIFiShAction csifish_action() {
    return group_actions::CSIFiShAction(csifish_group());
}

std::vector<int> group_element_to_list(const GroupElement& g) {
    return csidh_group().to_list(g);
}

GroupElement group_element_from_list(const std::vector<int>& values) {
    return csidh_group().from_list(values);
}

py::bytes group_element_to_bytes(const GroupElement& g) {
    return bytes_to_pybytes(csidh_group().serialize(g));
}

GroupElement group_element_from_bytes(py::bytes b) {
    return csidh_group().deserialize(bytes_from_pybytes(b));
}

bool group_element_equal(const GroupElement& a, const GroupElement& b) {
    return csidh_group().eq(a, b);
}

std::string group_element_repr(const GroupElement& g) {
    const std::vector<int> exponents = group_element_to_list(g);
    std::ostringstream oss;
    oss << "CSIDHElement([";
    for (std::size_t i = 0; i < exponents.size(); ++i) {
        if (i != 0) {
            oss << ", ";
        }
        oss << exponents[i];
    }
    oss << "])";
    return oss.str();
}

bool group_element_is_representable(const GroupElement&) {
    return true;
}

PrivateKeyCompat group_element_to_private_key(const GroupElement& g) {
    return PrivateKeyCompat(g);
}

GroupElement group_element_from_private_key(const PrivateKeyCompat& k) {
    return k.group();
}

ScalarGroupElement scalar_element_from_group_element(const GroupElement& g) {
    return ScalarGroupElement::from_vector(g);
}

GroupElement group_element_from_scalar_element(const ScalarGroupElement& g) {
    return g.to_vector();
}

ScalarGroupElement scalar_element_from_int(py::object value) {
    return group_actions::csifish_group_element_from_decimal(decimal_from_py_int(value));
}

py::object scalar_element_to_int(const ScalarGroupElement& g) {
    return py_int_from_decimal(group_actions::csifish_group_element_decimal(g));
}

std::string scalar_element_to_decimal(const ScalarGroupElement& g) {
    return group_actions::csifish_group_element_decimal(g);
}

ScalarGroupElement scalar_element_from_decimal(const std::string& decimal) {
    return group_actions::csifish_group_element_from_decimal(decimal);
}

py::bytes scalar_element_to_bytes(const ScalarGroupElement& g) {
    return bytes_to_pybytes(csifish_group().serialize(g));
}

ScalarGroupElement scalar_element_from_bytes(py::bytes b) {
    return csifish_group().deserialize(bytes_from_pybytes(b));
}

bool scalar_element_equal(const ScalarGroupElement& a, const ScalarGroupElement& b) {
    return csifish_group().eq(a, b);
}

std::string scalar_element_repr(const ScalarGroupElement& g) {
    return "CSIFiShElement(" + group_actions::csifish_group_element_decimal(g) + ")";
}

std::vector<int> private_key_to_list(const PrivateKeyCompat& k) {
    return group_element_to_list(k.group());
}

PrivateKeyCompat private_key_from_list(const std::vector<int>& values) {
    return PrivateKeyCompat(group_element_from_list(values));
}

py::bytes private_key_to_bytes(const PrivateKeyCompat& k) {
    return group_element_to_bytes(k.group());
}

PrivateKeyCompat private_key_from_bytes(py::bytes b) {
    return PrivateKeyCompat(group_element_from_bytes(b));
}

bool private_key_equal(const PrivateKeyCompat& a, const PrivateKeyCompat& b) {
    return group_element_equal(a.group(), b.group());
}

std::string private_key_repr(const PrivateKeyCompat& k) {
    const std::vector<int> exponents = private_key_to_list(k);
    std::ostringstream oss;
    oss << "PrivateKey([";
    for (std::size_t i = 0; i < exponents.size(); ++i) {
        if (i != 0) {
            oss << ", ";
        }
        oss << exponents[i];
    }
    oss << "])";
    return oss.str();
}

py::bytes curve_to_bytes(const Curve& curve) {
    return bytes_to_pybytes(group_actions::serialize_csidh_curve(curve));
}

Curve curve_from_bytes(py::bytes b) {
    return group_actions::deserialize_csidh_curve(bytes_from_pybytes(b));
}

bool curve_equal(const Curve& a, const Curve& b) {
    return group_actions::csidh_curve_eq(a, b);
}

std::string curve_repr(const Curve& curve) {
    const std::vector<std::uint8_t> bytes = group_actions::serialize_csidh_curve(curve);
    std::ostringstream oss;
    oss << "Curve(0x";
    constexpr char hex[] = "0123456789abcdef";
    for (std::uint8_t byte : bytes) {
        oss << hex[(byte >> 4) & 0x0f] << hex[byte & 0x0f];
    }
    oss << ")";
    return oss.str();
}

GroupElement sample_element() {
    return csidh_group().sample();
}

PrivateKeyCompat sample_private_key() {
    return PrivateKeyCompat(sample_element());
}

ScalarGroupElement sample_scalar_element() {
    return csifish_group().sample();
}

Curve base_curve_action() {
    return csidh_action().basepoint();
}

Curve act_group(const GroupElement& g, const Curve& curve) {
    return csidh_action().act(g, curve);
}

Curve act_scalar(const ScalarGroupElement& g, const Curve& curve) {
    return csifish_action().act(g, curve);
}

Curve act_private(const PrivateKeyCompat& priv, const Curve& curve) {
    return act_group(priv.group(), curve);
}

} // namespace

PYBIND11_MODULE(csidh_py, m) {
    group_actions::ensure_csidh_context();

    m.doc() = "pybind11 bindings for CSIDH vectors and CSI-FiSH scalar class-group elements";

    m.attr("GROUP_ELEMENT_NUM_EXPONENTS") = py::int_(NUM_PRIMES);
    m.attr("PRIVATE_KEY_NUM_BYTES") = py::int_(group_actions::csidh_group_serialized_size());
    m.attr("CURVE_NUM_BYTES") = py::int_(group_actions::csidh_curve_serialized_size());
    m.attr("CLASS_GROUP_ORDER") = py_int_from_decimal(class_group_order_decimal());
    m.attr("CLASS_GROUP_ORDER_DECIMAL") = py::str(class_group_order_decimal());
    m.attr("SCALAR_NUM_BYTES") = py::int_(group_actions::csifish_group_serialized_size());

    py::class_<GroupElement>(m, "GroupElement", py::module_local())
        .def(py::init<>())
        .def("inverse", &GroupElement::inverse)
        .def("compose", &GroupElement::compose, py::arg("other"))
        .def("to_list", &group_element_to_list)
        .def("to_bytes", &group_element_to_bytes)
        .def("serialize", &group_element_to_bytes)
        .def_static("from_list", &group_element_from_list, py::arg("values"))
        .def_static("from_bytes", &group_element_from_bytes, py::arg("data"))
        .def_static("deserialize", &group_element_from_bytes, py::arg("data"))
        .def("is_representable", &group_element_is_representable)
        .def("to_private_key", &group_element_to_private_key)
        .def("to_scalar", &scalar_element_from_group_element)
        .def("to_csifish", &scalar_element_from_group_element)
        .def_static("from_private_key", &group_element_from_private_key, py::arg("priv"))
        .def_static("from_scalar", &group_element_from_scalar_element, py::arg("scalar"))
        .def_static("from_csifish", &group_element_from_scalar_element, py::arg("scalar"))
        .def("__repr__", &group_element_repr)
        .def("__eq__", &group_element_equal, py::is_operator())
        .def("reduce", &GroupElement::reduce)
        .def(py::pickle(
            [](const GroupElement& g) {
                return py::make_tuple(group_element_to_bytes(g));
            },
            [](py::tuple t) {
                if (t.size() != 1) {
                    throw std::runtime_error("Invalid GroupElement state");
                }
                return group_element_from_bytes(t[0].cast<py::bytes>());
            }));

    m.attr("CSIDHElement") = m.attr("GroupElement");

    py::class_<ScalarGroupElement>(m, "ScalarGroupElement", py::module_local())
        .def(py::init<>())
        .def(py::init(&scalar_element_from_int), py::arg("value"))
        .def("inverse", &ScalarGroupElement::inverse)
        .def("compose", &ScalarGroupElement::compose, py::arg("other"))
        .def("to_int", &scalar_element_to_int)
        .def("__int__", &scalar_element_to_int)
        .def("to_decimal", &scalar_element_to_decimal)
        .def_static("from_decimal", &scalar_element_from_decimal, py::arg("decimal"))
        .def("to_bytes", &scalar_element_to_bytes)
        .def("serialize", &scalar_element_to_bytes)
        .def_static("from_bytes", &scalar_element_from_bytes, py::arg("data"))
        .def_static("deserialize", &scalar_element_from_bytes, py::arg("data"))
        .def("to_group_element", &group_element_from_scalar_element)
        .def("to_vector", &group_element_from_scalar_element)
        .def("to_csidh", &group_element_from_scalar_element)
        .def_static("from_group_element", &scalar_element_from_group_element, py::arg("g"))
        .def_static("from_vector", &scalar_element_from_group_element, py::arg("g"))
        .def_static("from_csidh", &scalar_element_from_group_element, py::arg("g"))
        .def("__repr__", &scalar_element_repr)
        .def("__eq__", &scalar_element_equal, py::is_operator())
        .def(py::pickle(
            [](const ScalarGroupElement& g) {
                return py::make_tuple(scalar_element_to_bytes(g));
            },
            [](py::tuple t) {
                if (t.size() != 1) {
                    throw std::runtime_error("Invalid ScalarGroupElement state");
                }
                return scalar_element_from_bytes(t[0].cast<py::bytes>());
            }));

    m.attr("CSIFiShElement") = m.attr("ScalarGroupElement");

    py::class_<PrivateKeyCompat>(m, "PrivateKey", py::module_local())
        .def(py::init<>())
        .def("to_list", &private_key_to_list)
        .def_static("from_list", &private_key_from_list, py::arg("values"))
        .def("to_bytes", &private_key_to_bytes)
        .def_static("from_bytes", &private_key_from_bytes, py::arg("data"))
        .def("to_group_element", &group_element_from_private_key)
        .def("__repr__", &private_key_repr)
        .def("__eq__", &private_key_equal, py::is_operator())
        .def(py::pickle(
            [](const PrivateKeyCompat& k) {
                return py::make_tuple(private_key_to_bytes(k));
            },
            [](py::tuple t) {
                if (t.size() != 1) {
                    throw std::runtime_error("Invalid PrivateKey state");
                }
                return private_key_from_bytes(t[0].cast<py::bytes>());
            }));

    py::class_<Curve>(m, "Curve", py::module_local())
        .def(py::init<>())
        .def("to_bytes", &curve_to_bytes)
        .def("serialize", &curve_to_bytes)
        .def_static("from_bytes", &curve_from_bytes, py::arg("data"))
        .def_static("deserialize", &curve_from_bytes, py::arg("data"))
        .def("__repr__", &curve_repr)
        .def("__eq__", &curve_equal, py::is_operator())
        .def(py::pickle(
            [](const Curve& curve) {
                return py::make_tuple(curve_to_bytes(curve));
            },
            [](py::tuple t) {
                if (t.size() != 1) {
                    throw std::runtime_error("Invalid Curve state");
                }
                return curve_from_bytes(t[0].cast<py::bytes>());
            }));

    m.def("sample_element", &sample_element);
    m.def("sample_csidh_element", &sample_element);
    m.def("sample_scalar_element", &sample_scalar_element);
    m.def("sample_csifish_element", &sample_scalar_element);
    m.def("sample_private_key", &sample_private_key);
    m.def("base_curve", &base_curve_action);
    m.def("act", &act_group, py::arg("g"), py::arg("E"));
    m.def("act", &act_scalar, py::arg("g"), py::arg("E"));
    m.def("act_scalar", &act_scalar, py::arg("g"), py::arg("E"));
    m.def("act_private", &act_private, py::arg("priv"), py::arg("E"));
    m.def("scalar_from_group_element", &scalar_element_from_group_element, py::arg("g"));
    m.def("group_element_from_scalar", &group_element_from_scalar_element, py::arg("scalar"));

    py::module_ low = m.def_submodule("lowlevel", "Low-level-compatible CSIDH bindings");
    low.def("csidh_private", &sample_private_key);
    low.def("csidh", [](const Curve& in_curve, const PrivateKeyCompat& priv) {
        return act_private(priv, in_curve);
    }, py::arg("in_curve"), py::arg("priv"));
    low.def("base", &base_curve_action);
    low.def("mod_cn_to_vector", &group_element_from_scalar_element, py::arg("scalar"));

    low.attr("NUM_PRIMES") = py::int_(NUM_PRIMES);
    low.attr("PRIVATE_KEY_NUM_BYTES") = py::int_(group_actions::csidh_group_serialized_size());
    low.attr("PUBLIC_KEY_NUM_BYTES") = py::int_(group_actions::csidh_curve_serialized_size());
    low.attr("CLASS_GROUP_ORDER") = py_int_from_decimal(class_group_order_decimal());
    low.attr("SCALAR_NUM_BYTES") = py::int_(group_actions::csifish_group_serialized_size());
}
