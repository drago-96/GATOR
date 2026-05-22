#include "CSIFiShAction.hpp"

#include <openssl/sha.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>
#include <utility>

#include <gmp.h>

namespace group_actions {

namespace {

void order_mpz(mpz_t out) {
    if (mpz_set_str(out, class_group_order_decimal().c_str(), 10) != 0) {
        throw std::runtime_error("invalid CSI-FiSH class-group order");
    }
}

std::string mpz_to_decimal(const mpz_t value) {
    char* raw = mpz_get_str(nullptr, 10, value);
    if (raw == nullptr) {
        throw std::runtime_error("mpz_get_str failed");
    }

    std::string out(raw);
    void (*freefunc)(void*, size_t);
    mp_get_memory_functions(nullptr, nullptr, &freefunc);
    freefunc(raw, out.size() + 1);
    return out;
}

std::vector<std::uint8_t> scalar_to_fixed_width_bytes(const ::ScalarGroupElement& g) {
    const std::size_t width = class_group_scalar_num_bytes();
    std::vector<std::uint8_t> out(width);

    mpz_t x;
    if (mpz_init_set_str(x, g.decimal().c_str(), 10) != 0) {
        mpz_clear(x);
        throw std::invalid_argument("invalid CSI-FiSH scalar decimal string");
    }

    std::size_t count = 0;
    std::vector<std::uint8_t> tmp(width);
    mpz_export(tmp.data(), &count, 1, 1, 1, 0, x);
    if (count > width) {
        mpz_clear(x);
        throw std::runtime_error("CSI-FiSH scalar serialization overflow");
    }
    if (count > 0) {
        std::copy(tmp.begin(), tmp.begin() + static_cast<std::ptrdiff_t>(count),
                  out.end() - static_cast<std::ptrdiff_t>(count));
    }

    mpz_clear(x);
    return out;
}

::ScalarGroupElement scalar_from_fixed_width_bytes(const std::vector<std::uint8_t>& blob) {
    const std::size_t width = class_group_scalar_num_bytes();
    if (blob.size() != width) {
        throw std::invalid_argument("invalid CSI-FiSH scalar serialization length");
    }

    mpz_t x;
    mpz_init(x);
    mpz_import(x, blob.size(), 1, 1, 1, 0, blob.data());
    ::ScalarGroupElement out(mpz_to_decimal(x));
    mpz_clear(x);
    return out;
}

std::array<std::uint8_t, SHA256_DIGEST_LENGTH> hash_seed_counter(
    const std::array<std::uint8_t, 16>& seed,
    std::uint32_t counter) {
    std::array<std::uint8_t, 20> payload{};
    std::copy(seed.begin(), seed.end(), payload.begin());
    payload[16] = static_cast<std::uint8_t>((counter >> 24) & 0xff);
    payload[17] = static_cast<std::uint8_t>((counter >> 16) & 0xff);
    payload[18] = static_cast<std::uint8_t>((counter >> 8) & 0xff);
    payload[19] = static_cast<std::uint8_t>(counter & 0xff);

    std::array<std::uint8_t, SHA256_DIGEST_LENGTH> digest{};
    SHA256(payload.data(), payload.size(), digest.data());
    return digest;
}

} // namespace

CSIFiShGroup::CSIFiShGroup() {
    ensure_csidh_context();
}

::ScalarGroupElement CSIFiShGroup::sample() const {
    return ::ScalarGroupElement::sample();
}

::ScalarGroupElement CSIFiShGroup::op(const ::ScalarGroupElement& lhs,
                                      const ::ScalarGroupElement& rhs) const {
    return lhs.compose(rhs);
}

::ScalarGroupElement CSIFiShGroup::inv(const ::ScalarGroupElement& g) const {
    return g.inverse();
}

::ScalarGroupElement CSIFiShGroup::identity() const {
    return ::ScalarGroupElement::identity();
}

::ScalarGroupElement CSIFiShGroup::element_from_16_bytes(
    const std::array<std::uint8_t, 16>& seed) const {
    mpz_t order;
    mpz_init(order);
    order_mpz(order);
    const std::size_t width = class_group_scalar_num_bytes();
    const std::size_t order_bits = mpz_sizeinbase(order, 2);

    std::uint32_t counter = 0;
    while (true) {
        std::vector<std::uint8_t> candidate_bytes;
        candidate_bytes.reserve(width);
        while (candidate_bytes.size() < width) {
            auto digest = hash_seed_counter(seed, counter);
            ++counter;
            candidate_bytes.insert(candidate_bytes.end(), digest.begin(), digest.end());
        }
        candidate_bytes.resize(width);

        mpz_t x;
        mpz_init(x);
        mpz_import(x, candidate_bytes.size(), 1, 1, 1, 0, candidate_bytes.data());
        if (8 * width > order_bits) {
            mpz_fdiv_r_2exp(x, x, static_cast<mp_bitcnt_t>(order_bits));
        }

        if (mpz_cmp(x, order) < 0) {
            ::ScalarGroupElement out(mpz_to_decimal(x));
            mpz_clear(x);
            mpz_clear(order);
            return out;
        }
        mpz_clear(x);
    }
}

std::vector<std::uint8_t> CSIFiShGroup::serialize_group_element(
    const ::ScalarGroupElement& g) const {
    return scalar_to_fixed_width_bytes(g);
}

::ScalarGroupElement CSIFiShGroup::deserialize_group_element(
    const std::vector<std::uint8_t>& blob) const {
    return scalar_from_fixed_width_bytes(blob);
}

std::vector<std::uint8_t> CSIFiShGroup::serialize(const ::ScalarGroupElement& g) const {
    return serialize_group_element(g);
}

::ScalarGroupElement CSIFiShGroup::deserialize(const std::vector<std::uint8_t>& blob) const {
    return scalar_from_fixed_width_bytes(blob);
}

bool CSIFiShGroup::eq(const ::ScalarGroupElement& lhs,
                      const ::ScalarGroupElement& rhs) const {
    return lhs.decimal() == rhs.decimal();
}

CSIFiShAction::CSIFiShAction(CSIFiShGroup group) : group_(std::move(group)) {
    ensure_csidh_context();
}

const CSIFiShGroup& CSIFiShAction::group() const {
    return group_;
}

::Curve CSIFiShAction::act(const ::ScalarGroupElement& g, const ::Curve& x) const {
    return ::act(g, x);
}

::Curve CSIFiShAction::basepoint() const {
    return ::base_curve();
}

std::vector<std::uint8_t> CSIFiShAction::serialize(const ::Curve& x) const {
    return serialize_csidh_curve(x);
}

::Curve CSIFiShAction::deserialize(const std::vector<std::uint8_t>& blob) const {
    return deserialize_csidh_curve(blob);
}

std::string csifish_group_element_decimal(const ::ScalarGroupElement& g) {
    return g.decimal();
}

::ScalarGroupElement csifish_group_element_from_decimal(const std::string& decimal) {
    return ::ScalarGroupElement(decimal);
}

std::size_t csifish_group_serialized_size() {
    return class_group_scalar_num_bytes();
}

} // namespace group_actions
