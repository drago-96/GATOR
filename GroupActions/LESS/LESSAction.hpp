#pragma once

#include "GroupActionTemplate.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

extern "C" {
#include "codes.h"
#include "monomial_mat.h"
}

namespace group_actions::less_params {
static constexpr int category = CATEGORY;
static constexpr int target = TARGET;
static constexpr std::size_t n = N;
static constexpr std::size_t k = K;
static constexpr std::size_t n_pad = N_pad;
static constexpr int q = Q;
static constexpr std::size_t seed_length_bytes = SEED_LENGTH_BYTES;
static constexpr std::size_t private_key_seed_length_bytes = PRIVATE_KEY_SEED_LENGTH_BYTES;
static constexpr std::size_t rref_mat_packedbytes = RREF_MAT_PACKEDBYTES;
} // namespace group_actions::less_params

#undef N
#undef K
#undef T
#undef W
#undef Q
#undef Qm1
#undef K8
#undef N8
#undef N_K_pad
#undef N_pad
#undef K_pad
#undef Q_pad
#undef HASH_DIGEST_LENGTH
#undef SALT_LENGTH_BYTES
#undef PRIVATE_KEY_SEED_LENGTH_BYTES
#undef SEED_LENGTH_BYTES
#undef NUM_KEYPAIRS
#undef CATEGORY
#undef TARGET

namespace group_actions {

class LESSSetElement {
public:
    LESSSetElement();
    explicit LESSSetElement(const generator_mat_t& G);

    const generator_mat_t& data() const { return G_; }
    generator_mat_t& data() { return G_; }

    std::vector<int> to_list() const;
    std::vector<std::uint8_t> serialize() const;
    std::vector<std::uint8_t> serialize_full() const;
    std::vector<std::uint8_t> serialize_compressed() const;

    static LESSSetElement from_list(const std::vector<int>& xs);
    static LESSSetElement deserialize(const std::vector<std::uint8_t>& blob);

    bool operator==(const LESSSetElement& other) const;

private:
    generator_mat_t G_;
};

class LESSGroupElement {
public:
    LESSGroupElement();
    explicit LESSGroupElement(const monomial_t& monomial);

    const monomial_t& data() const { return monomial_; }
    monomial_t& data() { return monomial_; }

    LESSGroupElement inverse() const;
    std::vector<int> coefficients_list() const;
    std::vector<int> permutation_list() const;
    std::vector<std::uint8_t> serialize() const;

    static LESSGroupElement from_lists(const std::vector<int>& coefficients,
                                       const std::vector<int>& permutation);
    static LESSGroupElement deserialize(const std::vector<std::uint8_t>& blob);

    bool operator==(const LESSGroupElement& other) const;

private:
    monomial_t monomial_;
};

class LESSGroup final : public GroupTemplate<LESSGroupElement> {
public:
    LESSGroupElement sample() const override;
    LESSGroupElement op(const LESSGroupElement& lhs,
                        const LESSGroupElement& rhs) const override;
    LESSGroupElement inv(const LESSGroupElement& g) const override;
    LESSGroupElement identity() const override;
    LESSGroupElement element_from_16_bytes(
        const std::array<std::uint8_t, 16>& seed) const override;
    std::vector<std::uint8_t> serialize_group_element(
        const LESSGroupElement& g) const override;
    LESSGroupElement deserialize_group_element(
        const std::vector<std::uint8_t>& blob) const override;

    std::vector<std::uint8_t> serialize(const LESSGroupElement& g) const;
    LESSGroupElement deserialize(const std::vector<std::uint8_t>& blob) const;
    bool is_member(const LESSGroupElement&) const { return true; }
    bool eq(const LESSGroupElement& lhs, const LESSGroupElement& rhs) const;
};

class LESSAction final : public GroupActionTemplate<LESSGroup, LESSSetElement> {
public:
    explicit LESSAction(std::shared_ptr<LESSGroup> group);
    LESSAction(std::shared_ptr<LESSGroup> group, LESSSetElement basepoint);

    const LESSGroup& group() const override;
    std::shared_ptr<LESSGroup> group_ptr() const { return group_; }
    LESSSetElement act(const LESSGroupElement& g, const LESSSetElement& x) const override;
    LESSSetElement basepoint() const override;
    std::vector<std::uint8_t> serialize(const LESSSetElement& x) const override;
    std::vector<std::uint8_t> serialize_public_key_element(
        const LESSSetElement& x) const override;
    LESSSetElement deserialize(const std::vector<std::uint8_t>& blob) const override;

private:
    std::shared_ptr<LESSGroup> group_;
    LESSSetElement basepoint_;
};

LESSSetElement sample_less_base_element();

std::size_t less_group_serialized_size();
std::size_t less_set_serialized_size();

} // namespace group_actions
