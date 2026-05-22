#pragma once

#include "GroupActionTemplate.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

extern "C" {
#include "api.h"
}

namespace group_actions::alteq_params {
static constexpr int lambda = LAMBDA;
static constexpr std::size_t n = N;
static constexpr std::size_t len = LEN;
static constexpr std::uint64_t prime = PRIME;
static constexpr int c = C;
static constexpr int k = K;
static constexpr int round = ROUND;
} // namespace group_actions::alteq_params

#undef LAMBDA
#undef N
#undef LOG_Q
#undef PRIME
#undef C
#undef K
#undef ROUND
#undef LEN
#undef ALT_SIZE
#undef MAT_SIZE
#undef USE_SALT
#undef SALT_SIZE
#undef MSG_HASH_SIZE
#undef CHLG_SIZE
#undef PK_SEED_SIZE
#undef SK_SEED_SIZE
#undef MAT_SK_SEED_SIZE
#undef SIG_SEED_SIZE
#undef EXPCOL_SIG_SEED_SIZE
#undef SHAKE_FOR_EXPANDERS
#undef CRYPTO_ALGNAME
#undef CRYPTO_SECRETKEYBYTES
#undef CRYPTO_PUBLICKEYBYTES
#undef CRYPTO_BYTES

namespace group_actions {

class ALTEQSetElement {
public:
    ALTEQSetElement();
    explicit ALTEQSetElement(std::vector<std::uint32_t> coefficients);

    const std::vector<std::uint32_t>& data() const { return coefficients_; }
    std::vector<std::uint32_t>& data() { return coefficients_; }

    std::vector<std::uint64_t> to_list() const;
    std::vector<std::uint8_t> serialize() const;

    static ALTEQSetElement from_list(const std::vector<std::uint64_t>& xs);
    static ALTEQSetElement deserialize(const std::vector<std::uint8_t>& blob);

    bool operator==(const ALTEQSetElement& other) const;

private:
    std::vector<std::uint32_t> coefficients_;
};

class ALTEQGroupElement {
public:
    // Factors are stored in product order. Acting applies them from right to left.
    struct ColumnFactor {
        std::vector<std::uint32_t> columns;
        bool inverted = false;
    };

    ALTEQGroupElement();
    explicit ALTEQGroupElement(std::vector<std::uint32_t> matrix);
    explicit ALTEQGroupElement(std::vector<ColumnFactor> factors);

    const std::vector<std::uint32_t>& data() const;
    std::vector<std::uint32_t>& data();
    const std::vector<ColumnFactor>& factors() const { return factors_; }

    ALTEQGroupElement inverse() const;
    std::vector<std::uint64_t> to_list() const;
    std::vector<std::uint8_t> serialize() const;

    static ALTEQGroupElement from_list(const std::vector<std::uint64_t>& xs);
    static ALTEQGroupElement deserialize(const std::vector<std::uint8_t>& blob);

    bool operator==(const ALTEQGroupElement& other) const;

private:
    std::vector<ColumnFactor> factors_;
    mutable std::vector<std::uint32_t> canonical_cache_;
    mutable bool canonical_valid_ = false;
};

class ALTEQGroup final : public GroupTemplate<ALTEQGroupElement> {
public:
    ALTEQGroupElement sample() const override;
    ALTEQGroupElement op(const ALTEQGroupElement& lhs,
                         const ALTEQGroupElement& rhs) const override;
    ALTEQGroupElement inv(const ALTEQGroupElement& g) const override;
    ALTEQGroupElement identity() const override;
    ALTEQGroupElement element_from_16_bytes(
        const std::array<std::uint8_t, 16>& seed) const override;
    std::vector<std::uint8_t> serialize_group_element(
        const ALTEQGroupElement& g) const override;
    ALTEQGroupElement deserialize_group_element(
        const std::vector<std::uint8_t>& blob) const override;

    std::vector<std::uint8_t> serialize(const ALTEQGroupElement& g) const;
    ALTEQGroupElement deserialize(const std::vector<std::uint8_t>& blob) const;
    bool is_member(const ALTEQGroupElement& g) const;
    bool eq(const ALTEQGroupElement& lhs, const ALTEQGroupElement& rhs) const;
};

class ALTEQAction final : public GroupActionTemplate<ALTEQGroup, ALTEQSetElement> {
public:
    explicit ALTEQAction(std::shared_ptr<ALTEQGroup> group);
    ALTEQAction(std::shared_ptr<ALTEQGroup> group, ALTEQSetElement basepoint);

    const ALTEQGroup& group() const override;
    std::shared_ptr<ALTEQGroup> group_ptr() const { return group_; }
    ALTEQSetElement act(const ALTEQGroupElement& g,
                        const ALTEQSetElement& x) const override;
    ALTEQSetElement basepoint() const override;
    std::vector<std::uint8_t> serialize(const ALTEQSetElement& x) const override;
    ALTEQSetElement deserialize(const std::vector<std::uint8_t>& blob) const override;

private:
    std::shared_ptr<ALTEQGroup> group_;
    ALTEQSetElement basepoint_;
};

ALTEQSetElement sample_alteq_base_element();

std::size_t alteq_group_serialized_size();
std::size_t alteq_set_serialized_size();

} // namespace group_actions
