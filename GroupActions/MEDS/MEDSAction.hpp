#pragma once

#include "GroupActionTemplate.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

extern "C" {
#include "matrixmod.h"
}

namespace group_actions {

class MEDSSetElement {
public:
    MEDSSetElement();
    explicit MEDSSetElement(std::vector<pmod_mat_t> G);

    const std::vector<pmod_mat_t>& data() const { return G_; }
    std::vector<pmod_mat_t>& data() { return G_; }

    std::vector<int> to_list() const;
    std::vector<std::uint8_t> serialize() const;

    static MEDSSetElement from_list(const std::vector<int>& xs);
    static MEDSSetElement deserialize(const std::vector<std::uint8_t>& blob);

    bool operator==(const MEDSSetElement& other) const;

private:
    std::vector<pmod_mat_t> G_;
};

class MEDSGroupElement {
public:
    MEDSGroupElement();
    MEDSGroupElement(std::vector<pmod_mat_t> A, std::vector<pmod_mat_t> B);

    const std::vector<pmod_mat_t>& A() const { return A_; }
    const std::vector<pmod_mat_t>& B() const { return B_; }
    std::vector<pmod_mat_t>& A() { return A_; }
    std::vector<pmod_mat_t>& B() { return B_; }

    MEDSGroupElement inverse() const;
    std::vector<int> A_list() const;
    std::vector<int> B_list() const;
    std::vector<std::uint8_t> serialize() const;

    static MEDSGroupElement from_lists(const std::vector<int>& A_in,
                                       const std::vector<int>& B_in);
    static MEDSGroupElement deserialize(const std::vector<std::uint8_t>& blob);

    bool operator==(const MEDSGroupElement& other) const;

private:
    std::vector<pmod_mat_t> A_;
    std::vector<pmod_mat_t> B_;
};

class MEDSGroup final : public GroupTemplate<MEDSGroupElement> {
public:
    MEDSGroupElement sample() const override;
    MEDSGroupElement op(const MEDSGroupElement& lhs, const MEDSGroupElement& rhs) const override;
    MEDSGroupElement inv(const MEDSGroupElement& g) const override;
    MEDSGroupElement identity() const override;
    MEDSGroupElement element_from_16_bytes(const std::array<std::uint8_t, 16>& seed) const override;
    std::vector<std::uint8_t> serialize_group_element(const MEDSGroupElement& g) const override;
    MEDSGroupElement deserialize_group_element(const std::vector<std::uint8_t>& blob) const override;

    std::vector<std::uint8_t> serialize(const MEDSGroupElement& g) const;
    MEDSGroupElement deserialize(const std::vector<std::uint8_t>& blob) const;
    bool is_member(const MEDSGroupElement&) const { return true; }
    bool eq(const MEDSGroupElement& lhs, const MEDSGroupElement& rhs) const;
};

class MEDSAction final : public GroupActionTemplate<MEDSGroup, MEDSSetElement> {
public:
    explicit MEDSAction(std::shared_ptr<MEDSGroup> group);
    MEDSAction(std::shared_ptr<MEDSGroup> group, MEDSSetElement basepoint);

    const MEDSGroup& group() const override;
    std::shared_ptr<MEDSGroup> group_ptr() const { return group_; }
    MEDSSetElement act(const MEDSGroupElement& g, const MEDSSetElement& x) const override;
    MEDSSetElement basepoint() const override;
    std::vector<std::uint8_t> serialize(const MEDSSetElement& x) const override;
    MEDSSetElement deserialize(const std::vector<std::uint8_t>& blob) const override;

private:
    std::shared_ptr<MEDSGroup> group_;
    MEDSSetElement basepoint_;
};

MEDSSetElement sample_meds_base_element();

std::size_t meds_group_serialized_size();
std::size_t meds_set_serialized_size();

} // namespace group_actions
