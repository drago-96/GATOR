#pragma once

#include "AdaptorSignatureC/SignatureTypes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace adaptor_signature_c {

template <class ActionT>
using CommitmentRow = std::vector<typename ActionT::SetElement>;

using HashDigest = std::array<std::uint8_t, 32>;

struct Challenge {
    std::uint64_t i_star = 0;
    std::uint64_t pk_star = 0;

    bool operator==(const Challenge& other) const {
        return i_star == other.i_star && pk_star == other.pk_star;
    }
};

struct CommitmentRowTree {
    std::size_t row_len = 0;
    std::size_t leaf_count = 1;
    std::vector<HashDigest> nodes; // 1-indexed; root is nodes[1]

    const HashDigest& root() const;
};

Bytes sha256_bytes(const Bytes& payload);

CommitmentRowTree build_commitment_row_tree(
    const std::vector<Bytes>& row_serialized);

Bytes hash_serialized_row(
    const std::vector<Bytes>& row_serialized);

// Merkle cut hash.
//
// Old i_star convention:
//
//   A[0], ..., A[i_star], B[i_star + 1], ..., B[end]
//
// Therefore:
//
//   0 <= i_star < row_len - 1
Bytes hash_serialized_cut_row(
    const CommitmentRowTree& forward_tree,
    const CommitmentRowTree& backward_tree,
    std::uint64_t i_star);

Bytes hash_commitment(
    const std::vector<Bytes>& row_hashes);

std::vector<Challenge> derive_challenges_from_serialized_inputs(
    const Bytes& protocol_id,
    std::uint64_t R,
    std::uint64_t n,
    std::uint64_t s,
    const Bytes& commitment_hash,
    const Bytes& pk_serialized,
    const std::string& message);

template <class ActionT>
std::vector<Bytes> serialize_row(
    const Parameters<ActionT>& params,
    const CommitmentRow<ActionT>& row) {
    static_cast<void>(params);

    std::vector<Bytes> out;
    out.reserve(row.size());

    for (const auto& x : row) {
        out.push_back(params.action.serialize(x));
    }

    return out;
}

template <class ActionT>
Bytes hash_row(
    const Parameters<ActionT>& params,
    const CommitmentRow<ActionT>& row) {
    return hash_serialized_row(
        serialize_row(params, row));
}

// Variant taking an already serialized public key. Serializing a large public
// key (e.g. LESS with many keys) is expensive, so callers that derive many
// challenges for the same key (the pre-signing rejection loop) serialize it
// once and reuse the bytes. The hash input is identical to the overload below.
template <class ActionT>
std::vector<Challenge> derive_challenges(
    const Parameters<ActionT>& params,
    const Bytes& commitment_hash,
    const Bytes& pk_serialized,
    const std::string& message) {
    return derive_challenges_from_serialized_inputs(
        params.protocol_id,
        params.R,
        params.n,
        params.s,
        commitment_hash,
        pk_serialized,
        message);
}

template <class ActionT>
std::vector<Challenge> derive_challenges(
    const Parameters<ActionT>& params,
    const Bytes& commitment_hash,
    const PublicKey<ActionT>& pk,
    const std::string& message) {
    return derive_challenges(params, commitment_hash, pk.serialize(params), message);
}

} // namespace adaptor_signature_c
