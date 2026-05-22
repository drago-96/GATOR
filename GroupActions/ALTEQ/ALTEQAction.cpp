#include "ALTEQAction.hpp"

#include <algorithm>
#include <cstring>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <stdexcept>
#include <string>

extern "C" {
#include "alteq_action_wrapper.h"
#include "field.h"
}

namespace group_actions {

namespace {

namespace ap = alteq_params;

constexpr std::size_t MATRIX_LEN = ap::n * ap::n;
constexpr std::size_t GROUP_SERIALIZED_SIZE = MATRIX_LEN * sizeof(std::uint32_t);
constexpr std::size_t SET_SERIALIZED_SIZE = ap::len * sizeof(std::uint32_t);

std::uint32_t sub_mod(std::uint32_t a, std::uint32_t b) {
    return a >= b
        ? static_cast<std::uint32_t>(a - b)
        : static_cast<std::uint32_t>(ap::prime - (static_cast<std::uint64_t>(b) - a));
}

std::uint32_t mul_mod(std::uint32_t a, std::uint32_t b) {
    std::uint32_t reduced = reductionModuloP(multiplicationModuloP(a, b));
    return reduced >= ap::prime ? static_cast<std::uint32_t>(reduced - ap::prime) : reduced;
}

void validate_field_vector(const std::vector<std::uint32_t>& xs,
                           std::size_t expected_len,
                           const char* label) {
    if (xs.size() != expected_len) {
        throw std::runtime_error(std::string("Invalid ") + label + " length");
    }
    for (std::uint32_t x : xs) {
        if (x >= ap::prime) {
            throw std::runtime_error(std::string("Invalid ") + label + " field element");
        }
    }
}

std::vector<std::uint8_t> serialize_u32(const std::vector<std::uint32_t>& xs) {
    std::vector<std::uint8_t> out(xs.size() * sizeof(std::uint32_t));
    if (!out.empty()) {
        std::memcpy(out.data(), xs.data(), out.size());
    }
    return out;
}

std::vector<std::uint32_t> deserialize_u32(const std::vector<std::uint8_t>& blob,
                                           std::size_t expected_len,
                                           const char* label) {
    if (blob.size() != expected_len * sizeof(std::uint32_t)) {
        throw std::runtime_error(std::string("Invalid ") + label + " serialization length");
    }
    std::vector<std::uint32_t> out(expected_len);
    if (!blob.empty()) {
        std::memcpy(out.data(), blob.data(), blob.size());
    }
    validate_field_vector(out, expected_len, label);
    return out;
}

std::vector<std::uint32_t> identity_matrix() {
    std::vector<std::uint32_t> out(MATRIX_LEN);
    for (std::size_t i = 0; i < ap::n; ++i) {
        out[i * ap::n + i] = 1;
    }
    return out;
}

std::vector<std::uint32_t> invert_matrix(const std::vector<std::uint32_t>& matrix) {
    std::vector<std::uint32_t> work = matrix;
    std::vector<std::uint32_t> inv = identity_matrix();

    for (std::size_t col = 0; col < ap::n; ++col) {
        std::size_t pivot = col;
        while (pivot < ap::n && work[pivot * ap::n + col] == 0) {
            ++pivot;
        }
        if (pivot == ap::n) {
            throw std::runtime_error("ALTEQ matrix is not invertible");
        }
        if (pivot != col) {
            for (std::size_t j = 0; j < ap::n; ++j) {
                std::swap(work[col * ap::n + j], work[pivot * ap::n + j]);
                std::swap(inv[col * ap::n + j], inv[pivot * ap::n + j]);
            }
        }

        const std::uint32_t pivot_inv = inversionModuloP(work[col * ap::n + col]);
        for (std::size_t j = 0; j < ap::n; ++j) {
            work[col * ap::n + j] = mul_mod(work[col * ap::n + j], pivot_inv);
            inv[col * ap::n + j] = mul_mod(inv[col * ap::n + j], pivot_inv);
        }

        for (std::size_t row = 0; row < ap::n; ++row) {
            if (row == col) {
                continue;
            }
            const std::uint32_t factor = work[row * ap::n + col];
            if (factor == 0) {
                continue;
            }
            for (std::size_t j = 0; j < ap::n; ++j) {
                work[row * ap::n + j] =
                    sub_mod(work[row * ap::n + j], mul_mod(factor, work[col * ap::n + j]));
                inv[row * ap::n + j] =
                    sub_mod(inv[row * ap::n + j], mul_mod(factor, inv[col * ap::n + j]));
            }
        }
    }
    return inv;
}

std::vector<std::uint32_t> identity_columns() {
    std::vector<std::uint32_t> out(MATRIX_LEN);
    alteq_identity_columns(out.data());
    return out;
}

bool has_nonzero_column_diagonal(const std::vector<std::uint32_t>& columns) {
    for (std::size_t j = 0; j < ap::n; ++j) {
        if (columns[j * ap::n + j] == 0) {
            return false;
        }
    }
    return true;
}

void validate_group_columns(const std::vector<std::uint32_t>& columns) {
    validate_field_vector(columns, MATRIX_LEN, "ALTEQGroupElement");
    if (!has_nonzero_column_diagonal(columns)) {
        throw std::runtime_error("ALTEQGroupElement column representation is singular");
    }
}

std::vector<std::uint32_t> columns_to_matrix(const std::vector<std::uint32_t>& columns) {
    std::vector<std::uint32_t> out(MATRIX_LEN);
    alteq_columns_to_matrix(out.data(), columns.data());
    validate_field_vector(out, MATRIX_LEN, "ALTEQ dense matrix");
    return out;
}

std::vector<std::uint32_t> matrix_to_columns(const std::vector<std::uint32_t>& matrix) {
    std::vector<std::uint32_t> out(MATRIX_LEN);
    if (!alteq_matrix_to_columns(out.data(), matrix.data())) {
        throw std::runtime_error("Failed to decompose ALTEQ matrix into columns");
    }
    validate_group_columns(out);
    return out;
}

std::vector<std::uint32_t> compose_columns(const std::vector<std::uint32_t>& lhs,
                                           const std::vector<std::uint32_t>& rhs) {
    std::vector<std::uint32_t> out(MATRIX_LEN);
    if (!alteq_compose_columns(out.data(), lhs.data(), rhs.data())) {
        throw std::runtime_error("Failed to compose ALTEQ column elements");
    }
    validate_group_columns(out);
    return out;
}

std::vector<std::uint32_t> canonicalize_factors(
    const std::vector<ALTEQGroupElement::ColumnFactor>& factors) {
    std::vector<std::uint32_t> out(MATRIX_LEN);
    std::vector<std::uint32_t> flat;
    std::vector<std::uint8_t> inverted;
    flat.reserve(factors.size() * MATRIX_LEN);
    inverted.reserve(factors.size());
    for (const auto& factor : factors) {
        validate_group_columns(factor.columns);
        flat.insert(flat.end(), factor.columns.begin(), factor.columns.end());
        inverted.push_back(factor.inverted ? 1 : 0);
    }
    if (!alteq_canonicalize_column_factors(
            out.data(),
            flat.empty() ? nullptr : flat.data(),
            inverted.empty() ? nullptr : inverted.data(),
            static_cast<int>(factors.size()))) {
        throw std::runtime_error("Failed to canonicalize ALTEQ column factors");
    }
    validate_group_columns(out);
    return out;
}

void checked_rand_bytes(unsigned char* out, std::size_t len) {
    if (RAND_bytes(out, static_cast<int>(len)) != 1) {
        throw std::runtime_error("OpenSSL RAND_bytes failed");
    }
}

std::vector<std::uint8_t> expand_seed(const std::array<std::uint8_t, 16>& seed,
                                      std::size_t out_len) {
    std::vector<std::uint8_t> out(out_len);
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
        if (EVP_Digest(input.data(), input.size(), digest, &digest_len, EVP_sha256(), nullptr) != 1) {
            throw std::runtime_error("OpenSSL EVP_Digest failed");
        }
        const std::size_t take = std::min<std::size_t>(digest_len, out.size() - offset);
        std::memcpy(out.data() + offset, digest, take);
        offset += take;
        ++counter;
    }
    return out;
}

std::vector<std::uint32_t> field_elements_from_bytes(const std::vector<std::uint8_t>& bytes,
                                                     std::size_t count) {
    std::vector<std::uint32_t> out;
    out.reserve(count);
    std::size_t offset = 0;
    while (out.size() < count) {
        if (offset + sizeof(std::uint32_t) > bytes.size()) {
            throw std::runtime_error("not enough random bytes for ALTEQ element");
        }
        std::uint32_t value = 0;
        std::memcpy(&value, bytes.data() + offset, sizeof(value));
        offset += sizeof(value);
        if (value < ap::prime) {
            out.push_back(value);
        }
    }
    return out;
}

std::vector<std::uint32_t> random_field_vector(std::size_t count) {
    std::vector<std::uint32_t> out;
    out.reserve(count);
    while (out.size() < count) {
        std::uint32_t value = 0;
        checked_rand_bytes(reinterpret_cast<unsigned char*>(&value), sizeof(value));
        if (value < ap::prime) {
            out.push_back(value);
        }
    }
    return out;
}

} // namespace

ALTEQSetElement::ALTEQSetElement() : coefficients_(ap::len) {}

ALTEQSetElement::ALTEQSetElement(std::vector<std::uint32_t> coefficients)
    : coefficients_(std::move(coefficients)) {
    validate_field_vector(coefficients_, ap::len, "ALTEQSetElement");
}

std::vector<std::uint64_t> ALTEQSetElement::to_list() const {
    return std::vector<std::uint64_t>(coefficients_.begin(), coefficients_.end());
}

std::vector<std::uint8_t> ALTEQSetElement::serialize() const {
    return serialize_u32(coefficients_);
}

ALTEQSetElement ALTEQSetElement::from_list(const std::vector<std::uint64_t>& xs) {
    if (xs.size() != ap::len) {
        throw std::runtime_error("Invalid ALTEQSetElement length");
    }
    std::vector<std::uint32_t> out(ap::len);
    for (std::size_t i = 0; i < ap::len; ++i) {
        if (xs[i] >= ap::prime) {
            throw std::runtime_error("invalid ALTEQ set coefficient");
        }
        out[i] = static_cast<std::uint32_t>(xs[i]);
    }
    return ALTEQSetElement(std::move(out));
}

ALTEQSetElement ALTEQSetElement::deserialize(const std::vector<std::uint8_t>& blob) {
    return ALTEQSetElement(deserialize_u32(blob, ap::len, "ALTEQSetElement"));
}

bool ALTEQSetElement::operator==(const ALTEQSetElement& other) const {
    return coefficients_ == other.coefficients_;
}

ALTEQGroupElement::ALTEQGroupElement() = default;

ALTEQGroupElement::ALTEQGroupElement(std::vector<std::uint32_t> matrix)
    : factors_({ColumnFactor{std::move(matrix), false}}) {
    validate_group_columns(factors_.front().columns);
}

ALTEQGroupElement::ALTEQGroupElement(std::vector<ColumnFactor> factors)
    : factors_(std::move(factors)) {
    for (const auto& factor : factors_) {
        validate_group_columns(factor.columns);
    }
}

const std::vector<std::uint32_t>& ALTEQGroupElement::data() const {
    if (!canonical_valid_) {
        canonical_cache_ = canonicalize_factors(factors_);
        canonical_valid_ = true;
    }
    return canonical_cache_;
}

std::vector<std::uint32_t>& ALTEQGroupElement::data() {
    if (!canonical_valid_) {
        canonical_cache_ = canonicalize_factors(factors_);
        canonical_valid_ = true;
    }
    factors_.clear();
    factors_.push_back(ColumnFactor{canonical_cache_, false});
    return canonical_cache_;
}

ALTEQGroupElement ALTEQGroupElement::inverse() const {
    std::vector<ColumnFactor> out;
    out.reserve(factors_.size());
    for (auto it = factors_.rbegin(); it != factors_.rend(); ++it) {
        out.push_back(ColumnFactor{it->columns, !it->inverted});
    }
    return ALTEQGroupElement(std::move(out));
}

std::vector<std::uint64_t> ALTEQGroupElement::to_list() const {
    const auto& canonical = data();
    return std::vector<std::uint64_t>(canonical.begin(), canonical.end());
}

std::vector<std::uint8_t> ALTEQGroupElement::serialize() const {
    return serialize_u32(data());
}

ALTEQGroupElement ALTEQGroupElement::from_list(const std::vector<std::uint64_t>& xs) {
    if (xs.size() != MATRIX_LEN) {
        throw std::runtime_error("Invalid ALTEQGroupElement length");
    }
    std::vector<std::uint32_t> out(MATRIX_LEN);
    for (std::size_t i = 0; i < MATRIX_LEN; ++i) {
        if (xs[i] >= ap::prime) {
            throw std::runtime_error("invalid ALTEQ matrix entry");
        }
        out[i] = static_cast<std::uint32_t>(xs[i]);
    }
    return ALTEQGroupElement(std::move(out));
}

ALTEQGroupElement ALTEQGroupElement::deserialize(const std::vector<std::uint8_t>& blob) {
    return ALTEQGroupElement(deserialize_u32(blob, MATRIX_LEN, "ALTEQGroupElement"));
}

bool ALTEQGroupElement::operator==(const ALTEQGroupElement& other) const {
    return data() == other.data();
}

ALTEQGroupElement ALTEQGroup::sample() const {
    for (;;) {
        std::vector<std::uint32_t> columns = random_field_vector(MATRIX_LEN);
        if (has_nonzero_column_diagonal(columns)) {
            return ALTEQGroupElement(std::move(columns));
        }
    }
}

ALTEQGroupElement ALTEQGroup::op(const ALTEQGroupElement& lhs,
                                 const ALTEQGroupElement& rhs) const {
    std::vector<ALTEQGroupElement::ColumnFactor> factors;
    factors.reserve(lhs.factors().size() + rhs.factors().size());
    factors.insert(factors.end(), lhs.factors().begin(), lhs.factors().end());
    factors.insert(factors.end(), rhs.factors().begin(), rhs.factors().end());
    return ALTEQGroupElement(std::move(factors));
}

ALTEQGroupElement ALTEQGroup::inv(const ALTEQGroupElement& g) const {
    return g.inverse();
}

ALTEQGroupElement ALTEQGroup::identity() const {
    return ALTEQGroupElement();
}

ALTEQGroupElement ALTEQGroup::element_from_16_bytes(
    const std::array<std::uint8_t, 16>& seed) const {
    for (std::uint32_t attempt = 0;; ++attempt) {
        std::array<std::uint8_t, 16> attempt_seed = seed;
        attempt_seed[0] ^= static_cast<std::uint8_t>(attempt & 0xff);
        attempt_seed[1] ^= static_cast<std::uint8_t>((attempt >> 8) & 0xff);
        const std::vector<std::uint8_t> bytes =
            expand_seed(attempt_seed, MATRIX_LEN * sizeof(std::uint32_t) * 2);
        std::vector<std::uint32_t> columns = field_elements_from_bytes(bytes, MATRIX_LEN);
        if (has_nonzero_column_diagonal(columns)) {
            return ALTEQGroupElement(std::move(columns));
        }
    }
}

std::vector<std::uint8_t> ALTEQGroup::serialize_group_element(
    const ALTEQGroupElement& g) const {
    return g.serialize();
}

ALTEQGroupElement ALTEQGroup::deserialize_group_element(
    const std::vector<std::uint8_t>& blob) const {
    return ALTEQGroupElement::deserialize(blob);
}

std::vector<std::uint8_t> ALTEQGroup::serialize(const ALTEQGroupElement& g) const {
    return g.serialize();
}

ALTEQGroupElement ALTEQGroup::deserialize(const std::vector<std::uint8_t>& blob) const {
    return ALTEQGroupElement::deserialize(blob);
}

bool ALTEQGroup::is_member(const ALTEQGroupElement& g) const {
    return has_nonzero_column_diagonal(g.data());
}

bool ALTEQGroup::eq(const ALTEQGroupElement& lhs, const ALTEQGroupElement& rhs) const {
    return lhs == rhs;
}

ALTEQAction::ALTEQAction(std::shared_ptr<ALTEQGroup> group)
    : ALTEQAction(std::move(group), sample_alteq_base_element()) {}

ALTEQAction::ALTEQAction(std::shared_ptr<ALTEQGroup> group, ALTEQSetElement basepoint)
    : group_(std::move(group)), basepoint_(std::move(basepoint)) {
    if (!group_) {
        throw std::invalid_argument("group must not be null");
    }
}

const ALTEQGroup& ALTEQAction::group() const {
    return *group_;
}

ALTEQSetElement ALTEQAction::act(const ALTEQGroupElement& g,
                                 const ALTEQSetElement& x) const {
    std::vector<std::uint32_t> current = x.data();
    std::vector<std::uint32_t> next(ap::len);
    const auto& factors = g.factors();
    for (auto it = factors.rbegin(); it != factors.rend(); ++it) {
        if (it->inverted) {
            alteq_act_inv_single(next.data(), it->columns.data(), current.data());
        } else {
            alteq_act_single(next.data(), it->columns.data(), current.data());
        }
        current.swap(next);
    }
    return ALTEQSetElement(std::move(current));
}

ALTEQSetElement ALTEQAction::basepoint() const {
    return basepoint_;
}

std::vector<std::uint8_t> ALTEQAction::serialize(const ALTEQSetElement& x) const {
    return x.serialize();
}

ALTEQSetElement ALTEQAction::deserialize(const std::vector<std::uint8_t>& blob) const {
    return ALTEQSetElement::deserialize(blob);
}

ALTEQSetElement sample_alteq_base_element() {
    return ALTEQSetElement(random_field_vector(ap::len));
}

std::size_t alteq_group_serialized_size() {
    return GROUP_SERIALIZED_SIZE;
}

std::size_t alteq_set_serialized_size() {
    return SET_SERIALIZED_SIZE;
}

} // namespace group_actions
