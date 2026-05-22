#include "AdaptorSignatureC/Seller.hpp"

#include <utility>

namespace adaptor_signature_c {

template <class ActionT>
Seller<ActionT>::Seller(Params parameters) : Verifier<ActionT>(std::move(parameters)) {}

template <class ActionT>
bool Seller<ActionT>::preverify(const PublicKey<ActionT>& pk,
                                const std::string& message,
                                const Presignature<ActionT>& presignature,
                                const SetElement& instance) const {
    if (presignature.presignature.size() != this->parameters_.R ||
        presignature.commitment_hash.empty() ||
        pk.elements.size() != this->parameters_.s) {
        return false;
    }

    std::vector<Bytes> commitment_row_hashes;
    std::vector<Challenge> challenge_vector;
    commitment_row_hashes.reserve(static_cast<std::size_t>(this->parameters_.R));
    challenge_vector.reserve(static_cast<std::size_t>(this->parameters_.R));

    try {
        for (std::uint64_t k = 0; k < this->parameters_.R; ++k) {
            const RowSignature<ActionT>& presig =
                presignature.presignature[static_cast<std::size_t>(k)];
            commitment_row_hashes.push_back(hash_row(
                this->parameters_,
                preverify_round(
                    pk,
                    presig,
                    instance,
                    k != presignature.j_star)));
            challenge_vector.push_back(Challenge{presig.i_star, presig.pk_star});
        }

        Bytes commitment_hash = hash_commitment(commitment_row_hashes);
        if (commitment_hash != presignature.commitment_hash) {
            return false;
        }

        std::vector<Challenge> challenge_prime =
            derive_challenges(
                this->parameters_,
                commitment_hash,
                pk,
                message);
        return challenge_vector == challenge_prime;
    } catch (...) {
        return false;
    }
}

template <class ActionT>
CommitmentRow<ActionT> Seller<ActionT>::preverify_round(const PublicKey<ActionT>& pk,
                                                        const RowSignature<ActionT>& presig,
                                                        const SetElement& instance,
                                                        bool honest_round) const {
    SetElement x_0 = honest_round
        ? this->parameters_.action.act(presig.g_0, this->parameters_.action.basepoint())
        : this->parameters_.action.act(presig.g_0, instance);
    return this->extract_commitments(
        std::move(x_0),
        presig,
        pk.elements.at(static_cast<std::size_t>(presig.pk_star)));
}

template <class ActionT>
Signature<ActionT> Seller<ActionT>::adapt(
    const GroupElement& witness,
    const Presignature<ActionT>& presignature,
    const SetElement&,
    const PublicKey<ActionT>&,
    const std::string&) const {
    std::vector<RowSignature<ActionT>> adapted_rows = presignature.presignature;
    RowSignature<ActionT>& target =
        adapted_rows.at(static_cast<std::size_t>(presignature.j_star));
    target.g_0 = this->parameters_.group().op(target.g_0, witness);
    return Signature<ActionT>(std::move(adapted_rows), presignature.commitment_hash);
}

} // namespace adaptor_signature_c
