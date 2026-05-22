#pragma once

#include "CSIDHAction.hpp"
#include "GroupActionTemplate.hpp"

#include "group_wrapper.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace group_actions {

class CSIFiShGroup final : public GroupTemplate<::ScalarGroupElement> {
public:
    CSIFiShGroup();

    ::ScalarGroupElement sample() const override;
    ::ScalarGroupElement op(const ::ScalarGroupElement& lhs,
                            const ::ScalarGroupElement& rhs) const override;
    ::ScalarGroupElement inv(const ::ScalarGroupElement& g) const override;
    ::ScalarGroupElement identity() const override;
    ::ScalarGroupElement element_from_16_bytes(
        const std::array<std::uint8_t, 16>& seed) const override;
    std::vector<std::uint8_t> serialize_group_element(
        const ::ScalarGroupElement& g) const override;
    ::ScalarGroupElement deserialize_group_element(
        const std::vector<std::uint8_t>& blob) const override;

    std::vector<std::uint8_t> serialize(const ::ScalarGroupElement& g) const;
    ::ScalarGroupElement deserialize(const std::vector<std::uint8_t>& blob) const;
    bool eq(const ::ScalarGroupElement& lhs, const ::ScalarGroupElement& rhs) const;
    bool is_member(const ::ScalarGroupElement&) const { return true; }
};

class CSIFiShAction final : public GroupActionTemplate<CSIFiShGroup, ::Curve> {
public:
    explicit CSIFiShAction(CSIFiShGroup group = CSIFiShGroup());

    const CSIFiShGroup& group() const override;
    ::Curve act(const ::ScalarGroupElement& g, const ::Curve& x) const override;
    ::Curve basepoint() const override;
    std::vector<std::uint8_t> serialize(const ::Curve& x) const override;
    ::Curve deserialize(const std::vector<std::uint8_t>& blob) const override;

private:
    CSIFiShGroup group_;
};

std::string csifish_group_element_decimal(const ::ScalarGroupElement& g);
::ScalarGroupElement csifish_group_element_from_decimal(const std::string& decimal);
std::size_t csifish_group_serialized_size();

} // namespace group_actions
