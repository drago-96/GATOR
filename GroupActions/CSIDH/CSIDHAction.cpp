#include "CSIDHAction.hpp"

#include <cstring>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>

#include <gmp.h>

namespace group_actions {

namespace {

void check_bound(int bound, const char* label) {
    if (bound < 0 || bound > 127) {
        throw std::invalid_argument(std::string(label) + " must be in [0, 127]");
    }
}

void check_int8(int value) {
    if (value < -128 || value > 127) {
        throw std::invalid_argument("CSIDH group exponent out of int8 range");
    }
}

::GroupElement group_element_from_exponents(const std::vector<int>& values) {
    if (values.size() != static_cast<std::size_t>(NUM_PRIMES)) {
        throw std::invalid_argument("invalid CSIDH group element length");
    }

    private_key sk{};
    for (int i = 0; i < NUM_PRIMES; ++i) {
        check_int8(values[static_cast<std::size_t>(i)]);
        sk.e[i] = static_cast<int8_t>(values[static_cast<std::size_t>(i)]);
    }
    return ::GroupElement(sk);
}

::GroupElement bounded_element_from_seed(const std::array<std::uint8_t, 16>& seed, int bound) {
    check_bound(bound, "element_bound");
    const unsigned long base = static_cast<unsigned long>(2 * bound + 1);

    mpz_t x;
    mpz_init(x);
    mpz_import(x, seed.size(), 1, 1, 0, 0, seed.data());

    std::vector<int> values(static_cast<std::size_t>(NUM_PRIMES), 0);
    for (int i = 0; i < NUM_PRIMES; ++i) {
        unsigned long digit = 0;
        if (base > 1 && mpz_sgn(x) != 0) {
            digit = mpz_fdiv_q_ui(x, x, base);
        }
        values[static_cast<std::size_t>(i)] = static_cast<int>(digit) - bound;
    }

    mpz_clear(x);
    return group_element_from_exponents(values);
}

std::vector<std::uint8_t> group_element_bytes(const ::GroupElement& g) {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(NUM_PRIMES));
    const private_key& raw = g.raw();
    for (int i = 0; i < NUM_PRIMES; ++i) {
        out[static_cast<std::size_t>(i)] =
            static_cast<std::uint8_t>(static_cast<int>(raw.e[i]) + 128);
    }
    return out;
}

} // namespace

CSIDHGroup::CSIDHGroup() : CSIDHGroup(2, 2) {}

CSIDHGroup::CSIDHGroup(int sample_bound, int element_bound)
    : sample_bound_(sample_bound), element_bound_(element_bound) {
    check_bound(sample_bound_, "sample_bound");
    check_bound(element_bound_, "element_bound");
    ensure_csidh_context();
}

::GroupElement CSIDHGroup::sample() const {
    static thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(-sample_bound_, sample_bound_);

    std::vector<int> values(static_cast<std::size_t>(NUM_PRIMES));
    for (int& value : values) {
        value = dist(rng);
    }
    return group_element_from_exponents(values);
}

::GroupElement CSIDHGroup::op(const ::GroupElement& lhs, const ::GroupElement& rhs) const {
    return lhs.compose(rhs);
}

::GroupElement CSIDHGroup::inv(const ::GroupElement& g) const {
    return g.inverse();
}

::GroupElement CSIDHGroup::identity() const {
    return ::GroupElement::identity();
}

::GroupElement CSIDHGroup::element_from_16_bytes(
    const std::array<std::uint8_t, 16>& seed) const {
    return bounded_element_from_seed(seed, element_bound_);
}

std::vector<std::uint8_t> CSIDHGroup::serialize_group_element(const ::GroupElement& g) const {
    return group_element_bytes(g);
}

::GroupElement CSIDHGroup::deserialize_group_element(
    const std::vector<std::uint8_t>& blob) const {
    return deserialize(blob);
}

std::vector<int> CSIDHGroup::to_list(const ::GroupElement& g) const {
    std::vector<int> out;
    out.reserve(static_cast<std::size_t>(NUM_PRIMES));
    const private_key& raw = g.raw();
    for (int i = 0; i < NUM_PRIMES; ++i) {
        out.push_back(static_cast<int>(raw.e[i]));
    }
    return out;
}

::GroupElement CSIDHGroup::from_list(const std::vector<int>& values) const {
    return group_element_from_exponents(values);
}

std::vector<std::uint8_t> CSIDHGroup::serialize(const ::GroupElement& g) const {
    return serialize_group_element(g);
}

::GroupElement CSIDHGroup::deserialize(const std::vector<std::uint8_t>& blob) const {
    if (blob.size() != static_cast<std::size_t>(NUM_PRIMES)) {
        throw std::invalid_argument("invalid CSIDH group element serialization length");
    }

    std::vector<int> values(blob.size());
    for (std::size_t i = 0; i < blob.size(); ++i) {
        values[i] = static_cast<int>(blob[i]) - 128;
    }
    return group_element_from_exponents(values);
}

bool CSIDHGroup::eq(const ::GroupElement& lhs, const ::GroupElement& rhs) const {
    return std::memcmp(lhs.raw().e, rhs.raw().e, sizeof(lhs.raw().e)) == 0;
}

CSIDHAction::CSIDHAction(CSIDHGroup group) : group_(std::move(group)) {
    ensure_csidh_context();
}

const CSIDHGroup& CSIDHAction::group() const {
    return group_;
}

::Curve CSIDHAction::act(const ::GroupElement& g, const ::Curve& x) const {
    return ::act(g, x);
}

::Curve CSIDHAction::basepoint() const {
    return ::base_curve();
}

std::vector<std::uint8_t> CSIDHAction::serialize(const ::Curve& x) const {
    return serialize_csidh_curve(x);
}

::Curve CSIDHAction::deserialize(const std::vector<std::uint8_t>& blob) const {
    return deserialize_csidh_curve(blob);
}

std::vector<std::uint8_t> serialize_csidh_curve(const ::Curve& curve) {
    std::vector<std::uint8_t> out(sizeof(public_key));
    std::memcpy(out.data(), &curve.raw(), out.size());
    return out;
}

::Curve deserialize_csidh_curve(const std::vector<std::uint8_t>& blob) {
    if (blob.size() != sizeof(public_key)) {
        throw std::invalid_argument("invalid CSIDH curve serialization length");
    }
    public_key pk{};
    std::memcpy(&pk, blob.data(), sizeof(public_key));
    return ::Curve(pk);
}

bool csidh_curve_eq(const ::Curve& lhs, const ::Curve& rhs) {
    return std::memcmp(&lhs.raw(), &rhs.raw(), sizeof(public_key)) == 0;
}

void ensure_csidh_context() {
    static CSIDHContext ctx;
    (void)ctx;
}

std::size_t csidh_group_serialized_size() {
    return static_cast<std::size_t>(NUM_PRIMES);
}

std::size_t csidh_curve_serialized_size() {
    return sizeof(public_key);
}

} // namespace group_actions
