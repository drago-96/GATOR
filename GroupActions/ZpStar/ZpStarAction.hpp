#pragma once

#include "GroupActionTemplate.hpp"

#include <cstdint>

namespace group_actions {

inline constexpr std::uint64_t kDefaultZpStarPrime = 65521;

class ZpStarGroup final : public GroupTemplate<std::uint64_t> {
public:
    explicit ZpStarGroup(std::uint64_t p = kDefaultZpStarPrime);

    std::uint64_t sample() const override;
    std::uint64_t op(const std::uint64_t& lhs, const std::uint64_t& rhs) const override;
    std::uint64_t inv(const std::uint64_t& g) const override;
    std::uint64_t identity() const override;
    std::uint64_t element_from_16_bytes(const std::array<std::uint8_t, 16>& seed) const override;
    std::vector<std::uint8_t> serialize_group_element(const std::uint64_t& g) const override;
    std::uint64_t deserialize_group_element(const std::vector<std::uint8_t>& blob) const override;

    std::uint64_t p() const { return p_; }
    std::uint64_t modulus() const { return p_ - 1; }

private:
    std::uint64_t p_;
};

class ZpStarAction final : public GroupActionTemplate<ZpStarGroup, std::uint64_t> {
public:
    explicit ZpStarAction(ZpStarGroup group);

    const ZpStarGroup& group() const override;
    std::uint64_t act(const std::uint64_t& g, const std::uint64_t& x) const override;
    std::uint64_t basepoint() const override;
    std::vector<std::uint8_t> serialize(const std::uint64_t& x) const override;
    std::uint64_t deserialize(const std::vector<std::uint8_t>& blob) const override;

private:
    ZpStarGroup group_;
};

} // namespace group_actions
