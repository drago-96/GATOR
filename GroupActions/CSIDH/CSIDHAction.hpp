#pragma once

#include "GroupActionTemplate.hpp"

#include "group_wrapper.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace group_actions {

class CSIDHGroup final : public GroupTemplate<::GroupElement> {
public:
    CSIDHGroup();
    CSIDHGroup(int sample_bound, int element_bound);

    ::GroupElement sample() const override;
    ::GroupElement op(const ::GroupElement& lhs, const ::GroupElement& rhs) const override;
    ::GroupElement inv(const ::GroupElement& g) const override;
    ::GroupElement identity() const override;
    ::GroupElement element_from_16_bytes(const std::array<std::uint8_t, 16>& seed) const override;
    std::vector<std::uint8_t> serialize_group_element(const ::GroupElement& g) const override;
    ::GroupElement deserialize_group_element(const std::vector<std::uint8_t>& blob) const override;

    std::vector<int> to_list(const ::GroupElement& g) const;
    ::GroupElement from_list(const std::vector<int>& values) const;
    std::vector<std::uint8_t> serialize(const ::GroupElement& g) const;
    ::GroupElement deserialize(const std::vector<std::uint8_t>& blob) const;
    bool eq(const ::GroupElement& lhs, const ::GroupElement& rhs) const;
    bool is_member(const ::GroupElement&) const { return true; }

    int sample_bound() const { return sample_bound_; }
    int element_bound() const { return element_bound_; }

private:
    int sample_bound_;
    int element_bound_;
};

class CSIDHAction final : public GroupActionTemplate<CSIDHGroup, ::Curve> {
public:
    explicit CSIDHAction(CSIDHGroup group = CSIDHGroup());

    const CSIDHGroup& group() const override;
    ::Curve act(const ::GroupElement& g, const ::Curve& x) const override;
    ::Curve basepoint() const override;
    std::vector<std::uint8_t> serialize(const ::Curve& x) const override;
    ::Curve deserialize(const std::vector<std::uint8_t>& blob) const override;

private:
    CSIDHGroup group_;
};

std::vector<std::uint8_t> serialize_csidh_curve(const ::Curve& curve);
::Curve deserialize_csidh_curve(const std::vector<std::uint8_t>& blob);
bool csidh_curve_eq(const ::Curve& lhs, const ::Curve& rhs);
void ensure_csidh_context();

std::size_t csidh_group_serialized_size();
std::size_t csidh_curve_serialized_size();

} // namespace group_actions
