#include "AdaptorSignatureC/SignatureTypes.hpp"

#include <pprf.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace adaptor_signature_c {

Bytes bytes_from_pybytes(const py::bytes& value) {
    std::string s = value;
    return Bytes(s.begin(), s.end());
}

py::bytes bytes_to_pybytes(const Bytes& bytes) {
    return py::bytes(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

Seed seed_from_pybytes(const py::bytes& value) {
    std::string s = value;
    if (s.size() != pprf::OUT_LEN) {
        throw std::invalid_argument("seed must be exactly 16 bytes");
    }
    Seed out{};
    std::memcpy(out.data(), s.data(), pprf::OUT_LEN);
    return out;
}

py::bytes seed_to_pybytes(const Seed& seed) {
    return py::bytes(reinterpret_cast<const char*>(seed.data()), seed.size());
}

} // namespace adaptor_signature_c
