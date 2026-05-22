#pragma once

#include "AdaptorSignatureC/Actions.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <pprf.h>
#include <pybind11/pybind11.h>

namespace adaptor_signature_c {

namespace py = pybind11;

// Use pprf types directly
using Seed = pprf::Seed;
using Output = pprf::Output;
using PuncturedKey = pprf::PuncturedKey;
using PuncturablePRF = pprf::PuncturablePRF;
using Bytes = std::vector<std::uint8_t>;

template <class ActionT>
class Parameters;

namespace detail {

inline void append_u64(Bytes& out, std::uint64_t value) {
    for (int shift = 56; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xff));
    }
}

inline std::uint64_t read_u64(const Bytes& in, std::size_t& offset, const char* label) {
    if (in.size() - offset < 8) {
        throw std::invalid_argument(std::string("truncated ") + label);
    }
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i) {
        value = (value << 8) | in[offset++];
    }
    return value;
}

inline void append_bytes(Bytes& out, const Bytes& value) {
    append_u64(out, static_cast<std::uint64_t>(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}

inline Bytes read_bytes(const Bytes& in, std::size_t& offset, const char* label) {
    const std::uint64_t size = read_u64(in, offset, label);
    if (size > in.size() - offset) {
        throw std::invalid_argument(std::string("truncated ") + label);
    }
    Bytes out(in.begin() + static_cast<std::ptrdiff_t>(offset),
              in.begin() + static_cast<std::ptrdiff_t>(offset + size));
    offset += static_cast<std::size_t>(size);
    return out;
}

inline void expect_magic(const Bytes& in,
                         std::size_t& offset,
                         const char* magic,
                         std::size_t magic_size,
                         const char* label) {
    if (in.size() - offset < magic_size) {
        throw std::invalid_argument(std::string("truncated ") + label);
    }
    for (std::size_t i = 0; i < magic_size; ++i) {
        if (in[offset + i] != static_cast<std::uint8_t>(magic[i])) {
            throw std::invalid_argument(std::string("invalid ") + label + " magic");
        }
    }
    offset += magic_size;
}

inline void append_magic(Bytes& out, const char* magic, std::size_t magic_size) {
    out.insert(out.end(), magic, magic + magic_size);
}

} // namespace detail

template <class ActionT>
class Parameters {
public:
    using Action = ActionT;
    using Group = typename ActionT::Group;

    Parameters(std::uint64_t n_, Action action_, std::uint64_t R_, std::uint64_t s_ = 1)
        : n(n_),
          action(std::move(action_)),
          R(R_),
          s(s_),
          protocol_id({'M','P','C','i','t','H','-','A','S','-','F','S','-','v','1'}) {
        if (n == 0) {
            throw std::invalid_argument("n must be a positive int");
        }
        if (R == 0) {
            throw std::invalid_argument("R must be a positive int");
        }
        if (s == 0) {
            throw std::invalid_argument("s must be a positive int");
        }
    }

    const Group& group() const { return action.group(); }

    std::uint64_t n;
    Action action;
    std::uint64_t R;
    std::uint64_t s;
    Bytes protocol_id;
};

template <class ActionT>
class SecretKey {
public:
    using Params = Parameters<ActionT>;
    using GroupElement = typename ActionT::GroupElement;

    SecretKey() = default;
    explicit SecretKey(GroupElement element_) : elements{std::move(element_)} {}
    explicit SecretKey(std::vector<GroupElement> elements_) : elements(std::move(elements_)) {}

    const GroupElement& first_element() const {
        if (elements.empty()) {
            throw std::invalid_argument("secret key has no elements");
        }
        return elements.front();
    }

    GroupElement& first_element() {
        if (elements.empty()) {
            throw std::invalid_argument("secret key has no elements");
        }
        return elements.front();
    }

    Bytes serialize(const Params& params) const {
        if (elements.size() != params.s) {
            throw std::invalid_argument("secret key element count does not match params.s");
        }

        Bytes out;
        detail::append_magic(out, "ASKY", 4);
        out.push_back(1);
        detail::append_u64(out, static_cast<std::uint64_t>(elements.size()));
        for (const GroupElement& element : elements) {
            detail::append_bytes(out, params.group().serialize_group_element(element));
        }
        return out;
    }

    static SecretKey deserialize(const Params& params, const Bytes& blob) {
        std::size_t offset = 0;
        detail::expect_magic(blob, offset, "ASKY", 4, "secret key");
        if (blob.size() - offset < 1) {
            throw std::invalid_argument("truncated secret key version");
        }
        const std::uint8_t version = blob[offset++];
        if (version != 1) {
            throw std::invalid_argument("unsupported secret key version");
        }
        const std::uint64_t count = detail::read_u64(blob, offset, "secret key count");
        if (count != params.s) {
            throw std::invalid_argument("secret key count does not match params.s");
        }

        std::vector<GroupElement> elements;
        elements.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i = 0; i < count; ++i) {
            elements.push_back(params.group().deserialize_group_element(
                detail::read_bytes(blob, offset, "secret key element")));
        }
        if (offset != blob.size()) {
            throw std::invalid_argument("secret key has trailing bytes");
        }
        return SecretKey(std::move(elements));
    }

    std::vector<GroupElement> elements;
};

template <class ActionT>
class PublicKey {
public:
    using Params = Parameters<ActionT>;
    using SetElement = typename ActionT::SetElement;

    PublicKey() = default;
    explicit PublicKey(SetElement element_) : elements{std::move(element_)} {}
    explicit PublicKey(std::vector<SetElement> elements_) : elements(std::move(elements_)) {}

    const SetElement& first_element() const {
        if (elements.empty()) {
            throw std::invalid_argument("public key has no elements");
        }
        return elements.front();
    }

    SetElement& first_element() {
        if (elements.empty()) {
            throw std::invalid_argument("public key has no elements");
        }
        return elements.front();
    }

    Bytes serialize(const Params& params) const {
        if (elements.size() != params.s) {
            throw std::invalid_argument("public key element count does not match params.s");
        }

        Bytes out;
        detail::append_magic(out, "APKY", 4);
        out.push_back(1);
        detail::append_u64(out, static_cast<std::uint64_t>(elements.size()));
        for (const SetElement& element : elements) {
            detail::append_bytes(out, params.action.serialize_public_key_element(element));
        }
        return out;
    }

    static PublicKey deserialize(const Params& params, const Bytes& blob) {
        std::size_t offset = 0;
        detail::expect_magic(blob, offset, "APKY", 4, "public key");
        if (blob.size() - offset < 1) {
            throw std::invalid_argument("truncated public key version");
        }
        const std::uint8_t version = blob[offset++];
        if (version != 1) {
            throw std::invalid_argument("unsupported public key version");
        }
        const std::uint64_t count = detail::read_u64(blob, offset, "public key count");
        if (count != params.s) {
            throw std::invalid_argument("public key count does not match params.s");
        }

        std::vector<SetElement> elements;
        elements.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i = 0; i < count; ++i) {
            elements.push_back(params.action.deserialize(
                detail::read_bytes(blob, offset, "public key element")));
        }
        if (offset != blob.size()) {
            throw std::invalid_argument("public key has trailing bytes");
        }
        return PublicKey(std::move(elements));
    }

    std::vector<SetElement> elements;
};

template <class ActionT>
class RowSignature {
public:
    using Params = Parameters<ActionT>;
    using GroupElement = typename ActionT::GroupElement;

    RowSignature() = default;
    RowSignature(GroupElement g_0_,
                 GroupElement g_delta_,
                 PuncturedKey punctured_key_,
                 std::uint64_t i_star_,
                 std::uint64_t pk_star_ = 0)
        : g_0(std::move(g_0_)),
          g_delta(std::move(g_delta_)),
          punctured_key(std::move(punctured_key_)),
          i_star(i_star_),
          pk_star(pk_star_) {}

    GroupElement g_0;
    GroupElement g_delta;
    PuncturedKey punctured_key;
    std::uint64_t i_star = 0;
    std::uint64_t pk_star = 0;

    Bytes serialize(const Params& params) const {
        Bytes out;
        detail::append_bytes(out, params.group().serialize_group_element(g_0));
        detail::append_bytes(out, params.group().serialize_group_element(g_delta));
        detail::append_bytes(out, punctured_key.serialize());
        detail::append_u64(out, i_star);
        detail::append_u64(out, pk_star);
        return out;
    }

    static RowSignature deserialize(const Params& params, const Bytes& blob) {
        std::size_t offset = 0;
        RowSignature out;
        out.g_0 = params.group().deserialize_group_element(
            detail::read_bytes(blob, offset, "row signature g_0"));
        out.g_delta = params.group().deserialize_group_element(
            detail::read_bytes(blob, offset, "row signature g_delta"));
        out.punctured_key = PuncturedKey::deserialize(
            detail::read_bytes(blob, offset, "row signature punctured key"));
        out.i_star = detail::read_u64(blob, offset, "row signature i_star");
        out.pk_star = detail::read_u64(blob, offset, "row signature pk_star");
        if (offset != blob.size()) {
            throw std::invalid_argument("row signature has trailing bytes");
        }
        return out;
    }
};

template <class ActionT>
class Signature {
public:
    using Params = Parameters<ActionT>;

    Signature() = default;
    Signature(std::vector<RowSignature<ActionT>> row_signatures_, Bytes commitment_hash_)
        : row_signatures(std::move(row_signatures_)),
          commitment_hash(std::move(commitment_hash_)) {}

    std::vector<RowSignature<ActionT>> row_signatures;
    Bytes commitment_hash;

    Bytes serialize(const Params& params) const {
        Bytes out;
        detail::append_magic(out, "ASIG", 4);
        out.push_back(1);
        detail::append_u64(out, static_cast<std::uint64_t>(row_signatures.size()));
        for (const RowSignature<ActionT>& row : row_signatures) {
            detail::append_bytes(out, row.serialize(params));
        }
        detail::append_bytes(out, commitment_hash);
        return out;
    }

    static Signature deserialize(const Params& params, const Bytes& blob) {
        std::size_t offset = 0;
        detail::expect_magic(blob, offset, "ASIG", 4, "signature");
        if (blob.size() - offset < 1) {
            throw std::invalid_argument("truncated signature version");
        }
        const std::uint8_t version = blob[offset++];
        if (version != 1) {
            throw std::invalid_argument("unsupported signature version");
        }
        const std::uint64_t row_count = detail::read_u64(blob, offset, "signature row count");
        std::vector<RowSignature<ActionT>> rows;
        rows.reserve(static_cast<std::size_t>(row_count));
        for (std::uint64_t i = 0; i < row_count; ++i) {
            rows.push_back(RowSignature<ActionT>::deserialize(
                params,
                detail::read_bytes(blob, offset, "signature row")));
        }
        Bytes commitment_hash = detail::read_bytes(blob, offset, "signature commitment hash");
        if (offset != blob.size()) {
            throw std::invalid_argument("signature has trailing bytes");
        }
        return Signature(std::move(rows), std::move(commitment_hash));
    }
};

template <class ActionT>
class Presignature {
public:
    using Params = Parameters<ActionT>;

    Presignature() = default;
    Presignature(std::vector<RowSignature<ActionT>> presignature_,
                 std::uint64_t j_star_,
                 Bytes commitment_hash_)
        : presignature(std::move(presignature_)),
          j_star(j_star_),
          commitment_hash(std::move(commitment_hash_)) {}

    std::vector<RowSignature<ActionT>> presignature;
    std::uint64_t j_star = 0;
    Bytes commitment_hash;

    Bytes serialize(const Params& params) const {
        Bytes out;
        detail::append_magic(out, "APSG", 4);
        out.push_back(1);
        detail::append_u64(out, static_cast<std::uint64_t>(presignature.size()));
        for (const RowSignature<ActionT>& row : presignature) {
            detail::append_bytes(out, row.serialize(params));
        }
        detail::append_u64(out, j_star);
        detail::append_bytes(out, commitment_hash);
        return out;
    }

    static Presignature deserialize(const Params& params, const Bytes& blob) {
        std::size_t offset = 0;
        detail::expect_magic(blob, offset, "APSG", 4, "presignature");
        if (blob.size() - offset < 1) {
            throw std::invalid_argument("truncated presignature version");
        }
        const std::uint8_t version = blob[offset++];
        if (version != 1) {
            throw std::invalid_argument("unsupported presignature version");
        }
        const std::uint64_t row_count = detail::read_u64(blob, offset, "presignature row count");
        std::vector<RowSignature<ActionT>> rows;
        rows.reserve(static_cast<std::size_t>(row_count));
        for (std::uint64_t i = 0; i < row_count; ++i) {
            rows.push_back(RowSignature<ActionT>::deserialize(
                params,
                detail::read_bytes(blob, offset, "presignature row")));
        }
        const std::uint64_t j_star = detail::read_u64(blob, offset, "presignature j_star");
        Bytes commitment_hash = detail::read_bytes(blob, offset, "presignature commitment hash");
        if (offset != blob.size()) {
            throw std::invalid_argument("presignature has trailing bytes");
        }
        return Presignature(std::move(rows), j_star, std::move(commitment_hash));
    }
};

struct OperationProfile {
    double total_seconds = 0.0;
    double key_derivation_seconds = 0.0;
    double honest_round_seconds = 0.0;
    double cheating_round_seconds = 0.0;
    double pprf_eval_seconds = 0.0;
    double element_from_seed_seconds = 0.0;
    double act_seconds = 0.0;
    double act_inv_seconds = 0.0;
    double group_op_seconds = 0.0;
    double hash_seconds = 0.0;
    double honest_pprf_eval_seconds = 0.0;
    double honest_element_from_seed_seconds = 0.0;
    double honest_act_seconds = 0.0;
    double honest_act_inv_seconds = 0.0;
    double honest_group_op_seconds = 0.0;
    double honest_hash_seconds = 0.0;
    double cheating_pprf_eval_seconds = 0.0;
    double cheating_element_from_seed_seconds = 0.0;
    double cheating_act_seconds = 0.0;
    double cheating_act_inv_seconds = 0.0;
    double cheating_group_op_seconds = 0.0;
    double cheating_hash_seconds = 0.0;
    double serialize_seconds = 0.0;
    double prefix_hash_seconds = 0.0;
    double candidate_hash_seconds = 0.0;
    double challenge_hash_seconds = 0.0;
    double shuffle_seconds = 0.0;
    double puncture_seconds = 0.0;
    std::uint64_t honest_round_count = 0;
    std::uint64_t cheating_round_count = 0;
    std::uint64_t full_resample_count = 0;
    std::uint64_t cut_trials = 0;
    std::uint64_t hash_calls = 0;
    std::uint64_t accepted_i_star = 0;
    std::uint64_t j_star = 0;
};

// Bytes bytes_from_pybytes(const py::bytes& value);
// py::bytes bytes_to_pybytes(const Bytes& bytes);

// Seed seed_from_pybytes(const py::bytes& value);
// py::bytes seed_to_pybytes(const Seed& seed);

} // namespace adaptor_signature_c
