#include "AdaptorSignatureC/Verifier.hpp"

#include <stdexcept>
#include <utility>

namespace adaptor_signature_c {

template <class ActionT>
Verifier<ActionT>::Verifier(Params parameters) : parameters_(std::move(parameters)) {}

template <class ActionT>
bool Verifier<ActionT>::verify(const Signature<ActionT>& sig,
                               const std::string& message,
                               const PublicKey<ActionT>& pk) const {
    if (sig.row_signatures.size() != parameters_.R ||
        sig.commitment_hash.empty() ||
        pk.elements.size() != parameters_.s) {
        return false;
    }

    std::vector<Bytes> commitment_row_hashes;
    std::vector<Challenge> challenge_vector;
    commitment_row_hashes.reserve(sig.row_signatures.size());
    challenge_vector.reserve(sig.row_signatures.size());

    try {
        for (const RowSignature<ActionT>& round_sig : sig.row_signatures) {
            commitment_row_hashes.push_back(
                hash_row(parameters_, verify_single_round(pk, round_sig)));
            challenge_vector.push_back(Challenge{round_sig.i_star, round_sig.pk_star});
        }

        Bytes commitment_hash = hash_commitment(commitment_row_hashes);
        if (commitment_hash != sig.commitment_hash) {
            return false;
        }

        std::vector<Challenge> challenge_prime =
            derive_challenges(
                parameters_,
                commitment_hash,
                pk,
                message);
        return challenge_vector == challenge_prime;
    } catch (...) {
        return false;
    }
}

template <class ActionT>
CommitmentRow<ActionT> Verifier<ActionT>::verify_single_round(
    const PublicKey<ActionT>& pk,
    const RowSignature<ActionT>& sig) const {
    return extract_commitments(
        parameters_.action.act(sig.g_0, parameters_.action.basepoint()),
        sig,
        pk.elements.at(static_cast<std::size_t>(sig.pk_star)));
}

template <class ActionT>
CommitmentRow<ActionT> Verifier<ActionT>::extract_commitments(
    SetElement x_0,
    const RowSignature<ActionT>& sig,
    const SetElement& terminal) const {
    const std::uint64_t n = parameters_.n;
    const std::uint64_t i_star = sig.i_star;
    if (i_star >= n) {
        throw std::out_of_range("i_star out of range");
    }

    CommitmentRow<ActionT> X(static_cast<std::size_t>(n + 1));
    X[0] = std::move(x_0);

    for (std::uint64_t i = 0; i < i_star; ++i) {
        auto share_opt = sig.punctured_key.eval(i);
        if (!share_opt.has_value()) {
            throw std::runtime_error("punctured PRF returned bottom outside i_star");
        }
        GroupElement share = parameters_.group().element_from_16_bytes(*share_opt);
        X[static_cast<std::size_t>(i + 1)] =
            parameters_.action.act(share, X[static_cast<std::size_t>(i)]);
    }

    X[static_cast<std::size_t>(n)] = parameters_.action.act_inv(sig.g_delta, terminal);

    for (std::int64_t i = static_cast<std::int64_t>(n) - 1;
         i > static_cast<std::int64_t>(i_star);
         --i) {
        auto share_opt = sig.punctured_key.eval(static_cast<std::uint64_t>(i));
        if (!share_opt.has_value()) {
            throw std::runtime_error("punctured PRF returned bottom outside i_star");
        }
        GroupElement share = parameters_.group().element_from_16_bytes(*share_opt);
        X[static_cast<std::size_t>(i)] =
            parameters_.action.act_inv(share, X[static_cast<std::size_t>(i + 1)]);
    }

    return X;
}

} // namespace adaptor_signature_c
