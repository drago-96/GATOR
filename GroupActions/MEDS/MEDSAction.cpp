#include "MEDSAction.hpp"

#include <algorithm>
#include <cstring>
#include <openssl/rand.h>
#include <stdexcept>

extern "C" {
#include "fips202.h"
#include "meds.h"
#include "meds_extensions.h"
#include "util.h"
}

namespace group_actions {

namespace {

constexpr std::size_t G_LEN = MEDS_k * MEDS_m * MEDS_n;
constexpr std::size_t A_LEN = MEDS_m * MEDS_m;
constexpr std::size_t B_LEN = MEDS_n * MEDS_n;
constexpr std::size_t FIELD_BITS = GFq_bits;
constexpr std::size_t GROUP_FIELD_COUNT = A_LEN + B_LEN;
constexpr std::size_t GROUP_PACKED_SIZE = (GROUP_FIELD_COUNT * FIELD_BITS + 7) / 8;
constexpr std::size_t GROUP_NATIVE_SIZE = GROUP_FIELD_COUNT * sizeof(pmod_mat_t);

// Fresh seeds from the OS (as for LESS and ALTEQ). MEDS's own randombytes() is the
// NIST KAT DRBG, which repeats the same sequence in every process unless seeded.
void checked_rand_bytes(unsigned char* out, std::size_t len) {
    if (RAND_bytes(out, static_cast<int>(len)) != 1) {
        throw std::runtime_error("OpenSSL RAND_bytes failed");
    }
}

template <class T>
std::vector<std::uint8_t> serialize_vector(const std::vector<T>& xs) {
    std::vector<std::uint8_t> out(xs.size() * sizeof(T));
    if (!out.empty()) {
        std::memcpy(out.data(), xs.data(), out.size());
    }
    return out;
}

template <class T>
std::vector<T> deserialize_vector(const std::vector<std::uint8_t>& blob,
                                  std::size_t expected_len,
                                  const char* label) {
    if (blob.size() != expected_len * sizeof(T)) {
        throw std::runtime_error(std::string("Invalid ") + label + " serialization length");
    }
    std::vector<T> out(expected_len);
    if (!blob.empty()) {
        std::memcpy(out.data(), blob.data(), blob.size());
    }
    return out;
}

std::vector<pmod_mat_t> identity_matrix(std::size_t size) {
    std::vector<pmod_mat_t> out(size * size);
    for (std::size_t row = 0; row < size; ++row) {
        for (std::size_t col = 0; col < size; ++col) {
            out[size * row + col] = row == col ? 1 : 0;
        }
    }
    return out;
}

void append_packed_field(std::vector<std::uint8_t>& out,
                         std::size_t& bit_offset,
                         pmod_mat_t value) {
    if (value >= MEDS_p) {
        throw std::runtime_error("MEDS field element out of range");
    }
    for (std::size_t bit = 0; bit < FIELD_BITS; ++bit) {
        if ((static_cast<std::uint64_t>(value) >> bit) & 1u) {
            out[bit_offset / 8] |= static_cast<std::uint8_t>(1u << (bit_offset % 8));
        }
        ++bit_offset;
    }
}

pmod_mat_t read_packed_field(const std::vector<std::uint8_t>& blob,
                             std::size_t& bit_offset) {
    std::uint64_t value = 0;
    for (std::size_t bit = 0; bit < FIELD_BITS; ++bit) {
        if ((blob[bit_offset / 8] >> (bit_offset % 8)) & 1u) {
            value |= std::uint64_t{1} << bit;
        }
        ++bit_offset;
    }
    if (value >= MEDS_p) {
        throw std::runtime_error("MEDS packed field element out of range");
    }
    return static_cast<pmod_mat_t>(value);
}

std::vector<std::uint8_t> serialize_group_matrices_packed(
    const std::vector<pmod_mat_t>& A,
    const std::vector<pmod_mat_t>& B) {
    std::vector<std::uint8_t> out(GROUP_PACKED_SIZE);
    std::size_t bit_offset = 0;
    for (pmod_mat_t value : A) {
        append_packed_field(out, bit_offset, value);
    }
    for (pmod_mat_t value : B) {
        append_packed_field(out, bit_offset, value);
    }
    return out;
}

MEDSGroupElement deserialize_group_matrices_packed(const std::vector<std::uint8_t>& blob) {
    if (blob.size() != GROUP_PACKED_SIZE) {
        throw std::runtime_error("Invalid packed GroupElement serialization length");
    }
    std::vector<pmod_mat_t> A(A_LEN);
    std::vector<pmod_mat_t> B(B_LEN);
    std::size_t bit_offset = 0;
    for (pmod_mat_t& value : A) {
        value = read_packed_field(blob, bit_offset);
    }
    for (pmod_mat_t& value : B) {
        value = read_packed_field(blob, bit_offset);
    }
    return MEDSGroupElement(std::move(A), std::move(B));
}

MEDSGroupElement deserialize_group_matrices_native(const std::vector<std::uint8_t>& blob) {
    if (blob.size() != GROUP_NATIVE_SIZE) {
        throw std::runtime_error("Invalid native GroupElement serialization length");
    }
    std::vector<pmod_mat_t> A(A_LEN);
    std::vector<pmod_mat_t> B(B_LEN);
    std::memcpy(A.data(), blob.data(), A_LEN * sizeof(pmod_mat_t));
    std::memcpy(
        B.data(),
        blob.data() + A_LEN * sizeof(pmod_mat_t),
        B_LEN * sizeof(pmod_mat_t));
    return MEDSGroupElement(std::move(A), std::move(B));
}

// void systematize_or_throw(std::vector<pmod_mat_t>& G) {
//     if (pmod_mat_syst_ct(G.data(), MEDS_k, MEDS_m * MEDS_n) != 0) {
//         throw std::runtime_error("MEDS action result is not systematizable");
//     }
// }

void systematize_or_throw(std::vector<pmod_mat_t>& G) {
    if (pmod_mat_rref(G.data(), MEDS_k, MEDS_m * MEDS_n, nullptr) != MEDS_k) {
        throw std::runtime_error("MEDS action result has not rank k");
    }
}

} // namespace

MEDSSetElement::MEDSSetElement() : G_(G_LEN) {}

MEDSSetElement::MEDSSetElement(std::vector<pmod_mat_t> G) : G_(std::move(G)) {
    if (G_.size() != G_LEN) {
        throw std::runtime_error("Invalid SetElement length");
    }
}

std::vector<int> MEDSSetElement::to_list() const {
    return std::vector<int>(G_.begin(), G_.end());
}

std::vector<std::uint8_t> MEDSSetElement::serialize() const {
    return serialize_vector(G_);
}

MEDSSetElement MEDSSetElement::from_list(const std::vector<int>& xs) {
    if (xs.size() != G_LEN) {
        throw std::runtime_error("Invalid SetElement length");
    }
    std::vector<pmod_mat_t> data(G_LEN);
    for (std::size_t i = 0; i < G_LEN; ++i) {
        data[i] = static_cast<pmod_mat_t>(xs[i]);
    }
    return MEDSSetElement(std::move(data));
}

MEDSSetElement MEDSSetElement::deserialize(const std::vector<std::uint8_t>& blob) {
    return MEDSSetElement(deserialize_vector<pmod_mat_t>(blob, G_LEN, "SetElement"));
}

bool MEDSSetElement::operator==(const MEDSSetElement& other) const {
    return G_ == other.G_;
}

MEDSGroupElement::MEDSGroupElement() : A_(A_LEN), B_(B_LEN) {}

MEDSGroupElement::MEDSGroupElement(std::vector<pmod_mat_t> A, std::vector<pmod_mat_t> B)
    : A_(std::move(A)), B_(std::move(B)) {
    if (A_.size() != A_LEN) {
        throw std::runtime_error("Invalid A length");
    }
    if (B_.size() != B_LEN) {
        throw std::runtime_error("Invalid B length");
    }
}

MEDSGroupElement MEDSGroupElement::inverse() const {
    MEDSGroupElement out;
    std::vector<pmod_mat_t> A_copy = A_;
    std::vector<pmod_mat_t> B_copy = B_;

    int retA = pmod_mat_inv(out.A_.data(), A_copy.data(), MEDS_m, MEDS_m);
    int retB = pmod_mat_inv(out.B_.data(), B_copy.data(), MEDS_n, MEDS_n);
    if (retA != 0 || retB != 0) {
        throw std::runtime_error("Failed to invert group element");
    }
    return out;
}

std::vector<int> MEDSGroupElement::A_list() const {
    return std::vector<int>(A_.begin(), A_.end());
}

std::vector<int> MEDSGroupElement::B_list() const {
    return std::vector<int>(B_.begin(), B_.end());
}

std::vector<std::uint8_t> MEDSGroupElement::serialize() const {
    return serialize_group_matrices_packed(A_, B_);
}

MEDSGroupElement MEDSGroupElement::from_lists(const std::vector<int>& A_in,
                                              const std::vector<int>& B_in) {
    if (A_in.size() != A_LEN) {
        throw std::runtime_error("Invalid A length");
    }
    if (B_in.size() != B_LEN) {
        throw std::runtime_error("Invalid B length");
    }
    std::vector<pmod_mat_t> A(A_LEN);
    std::vector<pmod_mat_t> B(B_LEN);
    for (std::size_t i = 0; i < A_LEN; ++i) {
        A[i] = static_cast<pmod_mat_t>(A_in[i]);
    }
    for (std::size_t i = 0; i < B_LEN; ++i) {
        B[i] = static_cast<pmod_mat_t>(B_in[i]);
    }
    return MEDSGroupElement(std::move(A), std::move(B));
}

MEDSGroupElement MEDSGroupElement::deserialize(const std::vector<std::uint8_t>& blob) {
    if (blob.size() == GROUP_PACKED_SIZE) {
        return deserialize_group_matrices_packed(blob);
    }
    if (blob.size() == GROUP_NATIVE_SIZE) {
        return deserialize_group_matrices_native(blob);
    }
    throw std::runtime_error("Invalid GroupElement serialization length");
}

bool MEDSGroupElement::operator==(const MEDSGroupElement& other) const {
    return A_ == other.A_ && B_ == other.B_;
}

MEDSGroupElement MEDSGroup::sample() const {
    MEDSGroupElement g;
    uint8_t seed_A[MEDS_pub_seed_bytes];
    uint8_t seed_B[MEDS_pub_seed_bytes];
    checked_rand_bytes(seed_A, MEDS_pub_seed_bytes);
    checked_rand_bytes(seed_B, MEDS_pub_seed_bytes);
    rnd_inv_matrix(g.A().data(), MEDS_m, MEDS_m, seed_A, MEDS_pub_seed_bytes);
    rnd_inv_matrix(g.B().data(), MEDS_n, MEDS_n, seed_B, MEDS_pub_seed_bytes);
    return g;
}

MEDSGroupElement MEDSGroup::op(const MEDSGroupElement& lhs,
                               const MEDSGroupElement& rhs) const {
    MEDSGroupElement out;
    std::vector<pmod_mat_t> lhs_A = lhs.A();
    std::vector<pmod_mat_t> lhs_B = lhs.B();
    std::vector<pmod_mat_t> rhs_A = rhs.A();
    std::vector<pmod_mat_t> rhs_B = rhs.B();

    pmod_mat_mul(
        out.A().data(), MEDS_m, MEDS_m,
        lhs_A.data(), MEDS_m, MEDS_m,
        rhs_A.data(), MEDS_m, MEDS_m);

    pmod_mat_mul(
        out.B().data(), MEDS_n, MEDS_n,
        rhs_B.data(), MEDS_n, MEDS_n,
        lhs_B.data(), MEDS_n, MEDS_n);

    return out;
}

MEDSGroupElement MEDSGroup::inv(const MEDSGroupElement& g) const {
    return g.inverse();
}

MEDSGroupElement MEDSGroup::identity() const {
    return MEDSGroupElement(identity_matrix(MEDS_m), identity_matrix(MEDS_n));
}

MEDSGroupElement MEDSGroup::element_from_16_bytes(const std::array<std::uint8_t, 16>& seed) const {
    MEDSGroupElement g;
    uint8_t seed_A[16];
    uint8_t seed_B[16];
    std::copy(seed.begin(), seed.end(), seed_A);
    std::copy(seed.begin(), seed.end(), seed_B);
    seed_B[0] ^= 0x01;

    rnd_inv_matrix(g.A().data(), MEDS_m, MEDS_m, seed_A, sizeof(seed_A));
    rnd_inv_matrix(g.B().data(), MEDS_n, MEDS_n, seed_B, sizeof(seed_B));
    return g;
}

std::vector<std::uint8_t> MEDSGroup::serialize_group_element(const MEDSGroupElement& g) const {
    return g.serialize();
}

MEDSGroupElement MEDSGroup::deserialize_group_element(
    const std::vector<std::uint8_t>& blob) const {
    return MEDSGroupElement::deserialize(blob);
}

std::vector<std::uint8_t> MEDSGroup::serialize(const MEDSGroupElement& g) const {
    return g.serialize();
}

MEDSGroupElement MEDSGroup::deserialize(const std::vector<std::uint8_t>& blob) const {
    return MEDSGroupElement::deserialize(blob);
}

bool MEDSGroup::eq(const MEDSGroupElement& lhs, const MEDSGroupElement& rhs) const {
    return lhs == rhs;
}

MEDSAction::MEDSAction(std::shared_ptr<MEDSGroup> group)
    : MEDSAction(std::move(group), sample_meds_base_element()) {}

MEDSAction::MEDSAction(std::shared_ptr<MEDSGroup> group, MEDSSetElement basepoint)
    : group_(std::move(group)), basepoint_(std::move(basepoint)) {
    if (!group_) {
        throw std::invalid_argument("group must not be null");
    }
}

const MEDSGroup& MEDSAction::group() const {
    return *group_;
}

MEDSSetElement MEDSAction::act(const MEDSGroupElement& g, const MEDSSetElement& x) const {
    MEDSSetElement out;
    // Upstream pi() takes non-const pointers but only reads A, B and G.
    pi(out.data().data(),
       const_cast<pmod_mat_t*>(g.A().data()),
       const_cast<pmod_mat_t*>(g.B().data()),
       const_cast<pmod_mat_t*>(x.data().data()));
    systematize_or_throw(out.data());
    return out;
}

MEDSSetElement MEDSAction::basepoint() const {
    return basepoint_;
}

std::vector<std::uint8_t> MEDSAction::serialize(const MEDSSetElement& x) const {
    return x.serialize();
}

MEDSSetElement MEDSAction::deserialize(const std::vector<std::uint8_t>& blob) const {
    return MEDSSetElement::deserialize(blob);
}

MEDSSetElement sample_meds_base_element() {
    MEDSSetElement X;
    uint8_t seed[MEDS_pub_seed_bytes];
    checked_rand_bytes(seed, MEDS_pub_seed_bytes);
    rnd_sys_mat(X.data().data(), MEDS_k, MEDS_m * MEDS_n, seed, MEDS_pub_seed_bytes);
    return X;
}

std::size_t meds_group_serialized_size() {
    return GROUP_PACKED_SIZE;
}

std::size_t meds_set_serialized_size() {
    return G_LEN * sizeof(pmod_mat_t);
}

} // namespace group_actions
