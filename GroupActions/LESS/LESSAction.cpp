#include "LESSAction.hpp"

#include <algorithm>
#include <cstring>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <stdexcept>
#include <type_traits>

namespace group_actions {

namespace {

namespace lp = less_params;
using FqElement = std::remove_reference_t<decltype(generator_mat_t{}.values[0][0])>;
using Position = std::remove_reference_t<decltype(monomial_t{}.permutation[0])>;

constexpr std::size_t GROUP_SERIALIZED_SIZE =
    lp::n * sizeof(FqElement) + lp::n * sizeof(Position);
constexpr std::size_t SET_FULL_SERIALIZED_SIZE = lp::k * lp::n * sizeof(FqElement);
constexpr std::size_t SET_SERIALIZED_SIZE = lp::rref_mat_packedbytes;

void checked_rand_bytes(unsigned char* out, std::size_t len) {
    if (RAND_bytes(out, static_cast<int>(len)) != 1) {
        throw std::runtime_error("OpenSSL RAND_bytes failed");
    }
}

std::vector<unsigned char> expand_seed(const std::array<std::uint8_t, 16>& seed,
                                       std::size_t out_len) {
    std::vector<unsigned char> out(out_len);
    std::uint32_t counter = 0;
    std::size_t offset = 0;
    while (offset < out.size()) {
        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned int digest_len = 0;
        std::array<unsigned char, 20> input{};
        std::copy(seed.begin(), seed.end(), input.begin());
        input[16] = static_cast<unsigned char>((counter >> 24) & 0xff);
        input[17] = static_cast<unsigned char>((counter >> 16) & 0xff);
        input[18] = static_cast<unsigned char>((counter >> 8) & 0xff);
        input[19] = static_cast<unsigned char>(counter & 0xff);
        if (EVP_Digest(
                input.data(),
                input.size(),
                digest,
                &digest_len,
                EVP_sha256(),
                nullptr) != 1) {
            throw std::runtime_error("OpenSSL EVP_Digest failed");
        }
        const std::size_t take = std::min<std::size_t>(
            digest_len, out.size() - offset);
        std::memcpy(out.data() + offset, digest, take);
        offset += take;
        ++counter;
    }
    return out;
}

void validate_group_element(const monomial_t& g) {
    bool seen[lp::n] = {false};
    for (std::size_t i = 0; i < lp::n; ++i) {
        if (g.coefficients[i] == 0 || g.coefficients[i] >= lp::q) {
            throw std::runtime_error("invalid LESS monomial coefficient");
        }
        if (g.permutation[i] >= lp::n || seen[g.permutation[i]]) {
            throw std::runtime_error("invalid LESS monomial permutation");
        }
        seen[g.permutation[i]] = true;
    }
}

void validate_set_element(const generator_mat_t& G) {
    for (std::size_t row = 0; row < lp::k; ++row) {
        for (std::size_t col = 0; col < lp::n; ++col) {
            if (G.values[row][col] >= lp::q) {
                throw std::runtime_error("invalid LESS code matrix entry");
            }
        }
    }
}

monomial_t compose_monomials(const monomial_t& lhs, const monomial_t& rhs) {
    monomial_t out;
    for (std::size_t src = 0; src < lp::n; ++src) {
        const Position after_rhs = rhs.permutation[src];
        out.permutation[src] = lhs.permutation[after_rhs];
        out.coefficients[src] =
            fq_mul(rhs.coefficients[src], lhs.coefficients[after_rhs]);
    }
    return out;
}

generator_mat_t rref_or_throw(generator_mat_t G) {
    uint8_t is_pivot_column[lp::n_pad] = {0};
    if (generator_RREF(&G, is_pivot_column) != 1) {
        throw std::runtime_error("LESS action produced a non-full-rank matrix");
    }
    return G;
}

} // namespace

LESSSetElement::LESSSetElement() {
    std::memset(&G_, 0, sizeof(G_));
}

LESSSetElement::LESSSetElement(const generator_mat_t& G) : G_(G) {
    validate_set_element(G_);
}

std::vector<int> LESSSetElement::to_list() const {
    std::vector<int> out;
    out.reserve(lp::k * lp::n);
    for (std::size_t row = 0; row < lp::k; ++row) {
        for (std::size_t col = 0; col < lp::n; ++col) {
            out.push_back(G_.values[row][col]);
        }
    }
    return out;
}

std::vector<std::uint8_t> LESSSetElement::serialize() const {
    return serialize_full();
}

std::vector<std::uint8_t> LESSSetElement::serialize_full() const {
    std::vector<std::uint8_t> out(SET_FULL_SERIALIZED_SIZE);
    std::size_t offset = 0;
    for (std::size_t row = 0; row < lp::k; ++row) {
        std::memcpy(out.data() + offset, G_.values[row], lp::n * sizeof(FqElement));
        offset += lp::n * sizeof(FqElement);
    }
    return out;
}

std::vector<std::uint8_t> LESSSetElement::serialize_compressed() const {
    generator_mat_t rref = G_;
    uint8_t is_pivot_column[lp::n_pad] = {0};
    if (generator_RREF(&rref, is_pivot_column) != 1) {
        throw std::runtime_error("LESS set element is not full-rank");
    }

    std::vector<std::uint8_t> out(SET_SERIALIZED_SIZE);
    compress_rref(out.data(), &rref, is_pivot_column);
    return out;
}

LESSSetElement LESSSetElement::from_list(const std::vector<int>& xs) {
    if (xs.size() != lp::k * lp::n) {
        throw std::runtime_error("Invalid LESSSetElement length");
    }
    generator_mat_t G;
    std::memset(&G, 0, sizeof(G));
    for (std::size_t row = 0; row < lp::k; ++row) {
        for (std::size_t col = 0; col < lp::n; ++col) {
            const int value = xs[row * lp::n + col];
            if (value < 0 || value >= lp::q) {
                throw std::runtime_error("invalid LESS code matrix entry");
            }
            G.values[row][col] = static_cast<FqElement>(value);
        }
    }
    return LESSSetElement(G);
}

LESSSetElement LESSSetElement::deserialize(const std::vector<std::uint8_t>& blob) {
    if (blob.size() == SET_SERIALIZED_SIZE) {
        generator_mat_t G;
        std::memset(&G, 0, sizeof(G));
        uint8_t is_pivot_column[lp::n_pad] = {0};
        expand_to_rref(&G, blob.data(), is_pivot_column);
        std::size_t pivot_count = 0;
        for (std::size_t i = 0; i < lp::n; ++i) {
            pivot_count += is_pivot_column[i] != 0;
        }
        if (pivot_count != lp::k) {
            throw std::runtime_error("invalid LESS compressed RREF pivot count");
        }
        return LESSSetElement(G);
    }

    if (blob.size() != SET_FULL_SERIALIZED_SIZE) {
        throw std::runtime_error("Invalid LESSSetElement serialization length");
    }

    generator_mat_t G;
    std::memset(&G, 0, sizeof(G));
    std::size_t offset = 0;
    for (std::size_t row = 0; row < lp::k; ++row) {
        std::memcpy(G.values[row], blob.data() + offset, lp::n * sizeof(FqElement));
        offset += lp::n * sizeof(FqElement);
    }
    return LESSSetElement(G);
}

bool LESSSetElement::operator==(const LESSSetElement& other) const {
    return serialize() == other.serialize();
}

LESSGroupElement::LESSGroupElement() {
    for (std::size_t i = 0; i < lp::n; ++i) {
        monomial_.coefficients[i] = 1;
        monomial_.permutation[i] = static_cast<Position>(i);
    }
}

LESSGroupElement::LESSGroupElement(const monomial_t& monomial)
    : monomial_(monomial) {
    validate_group_element(monomial_);
}

LESSGroupElement LESSGroupElement::inverse() const {
    monomial_t out;
    monomial_inv(&out, &monomial_);
    return LESSGroupElement(out);
}

std::vector<int> LESSGroupElement::coefficients_list() const {
    return std::vector<int>(monomial_.coefficients, monomial_.coefficients + lp::n);
}

std::vector<int> LESSGroupElement::permutation_list() const {
    return std::vector<int>(monomial_.permutation, monomial_.permutation + lp::n);
}

std::vector<std::uint8_t> LESSGroupElement::serialize() const {
    std::vector<std::uint8_t> out(GROUP_SERIALIZED_SIZE);
    std::size_t offset = 0;
    std::memcpy(out.data() + offset, monomial_.coefficients, lp::n * sizeof(FqElement));
    offset += lp::n * sizeof(FqElement);
    std::memcpy(out.data() + offset, monomial_.permutation, lp::n * sizeof(Position));
    return out;
}

LESSGroupElement LESSGroupElement::from_lists(const std::vector<int>& coefficients,
                                              const std::vector<int>& permutation) {
    if (coefficients.size() != lp::n) {
        throw std::runtime_error("Invalid LESS coefficient length");
    }
    if (permutation.size() != lp::n) {
        throw std::runtime_error("Invalid LESS permutation length");
    }
    monomial_t g;
    for (std::size_t i = 0; i < lp::n; ++i) {
        if (coefficients[i] <= 0 || coefficients[i] >= lp::q) {
            throw std::runtime_error("invalid LESS monomial coefficient");
        }
        if (permutation[i] < 0 || permutation[i] >= static_cast<int>(lp::n)) {
            throw std::runtime_error("invalid LESS monomial permutation");
        }
        g.coefficients[i] = static_cast<FqElement>(coefficients[i]);
        g.permutation[i] = static_cast<Position>(permutation[i]);
    }
    return LESSGroupElement(g);
}

LESSGroupElement LESSGroupElement::deserialize(
    const std::vector<std::uint8_t>& blob) {
    if (blob.size() != GROUP_SERIALIZED_SIZE) {
        throw std::runtime_error("Invalid LESSGroupElement serialization length");
    }
    monomial_t g;
    std::size_t offset = 0;
    std::memcpy(g.coefficients, blob.data() + offset, lp::n * sizeof(FqElement));
    offset += lp::n * sizeof(FqElement);
    std::memcpy(g.permutation, blob.data() + offset, lp::n * sizeof(Position));
    return LESSGroupElement(g);
}

bool LESSGroupElement::operator==(const LESSGroupElement& other) const {
    return serialize() == other.serialize();
}

LESSGroupElement LESSGroup::sample() const {
    unsigned char seed[lp::private_key_seed_length_bytes];
    checked_rand_bytes(seed, sizeof(seed));
    monomial_t g;
    monomial_sample_prikey(&g, seed);
    return LESSGroupElement(g);
}

LESSGroupElement LESSGroup::op(const LESSGroupElement& lhs,
                               const LESSGroupElement& rhs) const {
    return LESSGroupElement(compose_monomials(lhs.data(), rhs.data()));
}

LESSGroupElement LESSGroup::inv(const LESSGroupElement& g) const {
    return g.inverse();
}

LESSGroupElement LESSGroup::identity() const {
    return LESSGroupElement();
}

LESSGroupElement LESSGroup::element_from_16_bytes(
    const std::array<std::uint8_t, 16>& seed) const {
    const std::vector<unsigned char> expanded =
        expand_seed(seed, lp::private_key_seed_length_bytes);
    monomial_t g;
    monomial_sample_prikey(&g, expanded.data());
    return LESSGroupElement(g);
}

std::vector<std::uint8_t> LESSGroup::serialize_group_element(
    const LESSGroupElement& g) const {
    return g.serialize();
}

LESSGroupElement LESSGroup::deserialize_group_element(
    const std::vector<std::uint8_t>& blob) const {
    return LESSGroupElement::deserialize(blob);
}

std::vector<std::uint8_t> LESSGroup::serialize(const LESSGroupElement& g) const {
    return g.serialize();
}

LESSGroupElement LESSGroup::deserialize(const std::vector<std::uint8_t>& blob) const {
    return LESSGroupElement::deserialize(blob);
}

bool LESSGroup::eq(const LESSGroupElement& lhs, const LESSGroupElement& rhs) const {
    return lhs == rhs;
}

LESSAction::LESSAction(std::shared_ptr<LESSGroup> group)
    : LESSAction(std::move(group), sample_less_base_element()) {}

LESSAction::LESSAction(std::shared_ptr<LESSGroup> group, LESSSetElement basepoint)
    : group_(std::move(group)), basepoint_(std::move(basepoint)) {
    if (!group_) {
        throw std::invalid_argument("group must not be null");
    }
}

const LESSGroup& LESSAction::group() const {
    return *group_;
}

LESSSetElement LESSAction::act(const LESSGroupElement& g,
                               const LESSSetElement& x) const {
    generator_mat_t product{};
    generator_monomial_mul(&product, &x.data(), &g.data());
    return LESSSetElement(rref_or_throw(product));
}

LESSSetElement LESSAction::basepoint() const {
    return basepoint_;
}

std::vector<std::uint8_t> LESSAction::serialize(const LESSSetElement& x) const {
    return x.serialize();
}

std::vector<std::uint8_t> LESSAction::serialize_public_key_element(
    const LESSSetElement& x) const {
    return x.serialize_compressed();
}

LESSSetElement LESSAction::deserialize(const std::vector<std::uint8_t>& blob) const {
    return LESSSetElement::deserialize(blob);
}

LESSSetElement sample_less_base_element() {
    unsigned char seed[lp::seed_length_bytes];
    checked_rand_bytes(seed, sizeof(seed));
    rref_generator_mat_t compact;
    generator_sample(&compact, seed);
    generator_mat_t full{};
    generator_rref_expand(&full, &compact);
    return LESSSetElement(full);
}

std::size_t less_group_serialized_size() {
    return GROUP_SERIALIZED_SIZE;
}

std::size_t less_set_serialized_size() {
    return SET_FULL_SERIALIZED_SIZE;
}

} // namespace group_actions
