#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace group_actions {

template <class GroupElementT>
class GroupTemplate {
public:
    using Element = GroupElementT;

    virtual ~GroupTemplate() = default;
    virtual Element sample() const = 0;
    virtual Element op(const Element& lhs, const Element& rhs) const = 0;
    virtual Element inv(const Element& g) const = 0;
    virtual Element identity() const = 0;
    virtual Element element_from_16_bytes(const std::array<std::uint8_t, 16>& seed) const = 0;
    virtual std::vector<std::uint8_t> serialize_group_element(const Element& g) const = 0;
    virtual Element deserialize_group_element(const std::vector<std::uint8_t>& blob) const = 0;
};

template <class GroupT, class SetElementT>
class GroupActionTemplate {
public:
    using Group = GroupT;
    using GroupElement = typename Group::Element;
    using SetElement = SetElementT;

    virtual ~GroupActionTemplate() = default;
    virtual const Group& group() const = 0;
    virtual SetElement act(const GroupElement& g, const SetElement& x) const = 0;
    virtual SetElement basepoint() const = 0;
    virtual std::vector<std::uint8_t> serialize(const SetElement& x) const = 0;
    virtual SetElement deserialize(const std::vector<std::uint8_t>& blob) const = 0;

    virtual std::vector<std::uint8_t> serialize_public_key_element(
        const SetElement& x) const {
        return serialize(x);
    }

    SetElement act_inv(const GroupElement& g, const SetElement& x) const {
        return act(group().inv(g), x);
    }
};

} // namespace group_actions
