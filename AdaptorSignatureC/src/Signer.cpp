#include "AdaptorSignatureC/Signer.hpp"
#include "Timing.hpp"

#include <stdexcept>

namespace adaptor_signature_c {

using detail::Clock;
using detail::elapsed_seconds;

template <class ActionT>
Signer<ActionT>::Signer(Params parameters) : parameters_(std::move(parameters)) {}

template <class ActionT>
std::pair<SecretKey<ActionT>, PublicKey<ActionT>> Signer<ActionT>::keyGen() const {
    std::vector<GroupElement> sk_elements;
    std::vector<SetElement> pk_elements;
    sk_elements.reserve(static_cast<std::size_t>(parameters_.s));
    pk_elements.reserve(static_cast<std::size_t>(parameters_.s));

    SetElement basepoint = parameters_.action.basepoint();
    for (std::uint64_t i = 0; i < parameters_.s; ++i) {
        sk_elements.push_back(parameters_.group().sample());
        pk_elements.push_back(parameters_.action.act(sk_elements.back(), basepoint));
    }
    return {SecretKey<ActionT>(std::move(sk_elements)), PublicKey<ActionT>(std::move(pk_elements))};
}

template <class ActionT>
Signature<ActionT> Signer<ActionT>::sign(
    const SecretKey<ActionT>& secret_key,
    const std::string& message) const {
    OperationProfile profile;
    auto total_start = Clock::now();

    auto key_start = Clock::now();
    if (secret_key.elements.size() != parameters_.s) {
        throw std::invalid_argument("secret key element count does not match params.s");
    }
    auto act_start = Clock::now();
    PublicKey<ActionT> public_key;
    public_key.elements.reserve(secret_key.elements.size());
    SetElement basepoint = parameters_.action.basepoint();
    for (const GroupElement& sk_element : secret_key.elements) {
        public_key.elements.push_back(parameters_.action.act(sk_element, basepoint));
    }
    profile.act_seconds += elapsed_seconds(act_start);
    profile.key_derivation_seconds += elapsed_seconds(key_start);

    std::vector<CommitmentRow<ActionT>> commitment;
    std::vector<RowSignature<ActionT>> row_signatures;
    std::vector<PuncturablePRF> prfs;
    commitment.reserve(static_cast<std::size_t>(parameters_.R));
    row_signatures.reserve(static_cast<std::size_t>(parameters_.R));
    prfs.reserve(static_cast<std::size_t>(parameters_.R));

    for (std::uint64_t i = 0; i < parameters_.R; ++i) {
        auto honest_start = Clock::now();
        HonestRound round = sign_honest_round(&profile);
        profile.honest_round_seconds += elapsed_seconds(honest_start);
        profile.honest_round_count += 1;
        prfs.push_back(round.prf);
        commitment.push_back(std::move(round.commitment));
        row_signatures.push_back(std::move(round.signature));
    }

    auto hash_start = Clock::now();
    std::vector<Bytes> commitment_row_hashes;
    commitment_row_hashes.reserve(commitment.size());
    for (const auto& row : commitment) {
        commitment_row_hashes.push_back(hash_row(parameters_, row));
    }
    Bytes commitment_hash = hash_commitment(commitment_row_hashes);
    std::vector<Challenge> challenge_vector =
        derive_challenges(
            parameters_,
            commitment_hash,
            public_key,
            message);
    {
        double seconds = elapsed_seconds(hash_start);
        profile.hash_seconds += seconds;
        profile.honest_hash_seconds += seconds;
    }
    profile.hash_calls += 1;

    for (std::uint64_t i = 0; i < parameters_.R; ++i) {
        const Challenge& challenge = challenge_vector[static_cast<std::size_t>(i)];
        auto puncture_start = Clock::now();
        row_signatures[static_cast<std::size_t>(i)].punctured_key =
            prfs[static_cast<std::size_t>(i)].puncture(parameters_.n, challenge.i_star);
        profile.puncture_seconds += elapsed_seconds(puncture_start);
        row_signatures[static_cast<std::size_t>(i)].i_star = challenge.i_star;
        row_signatures[static_cast<std::size_t>(i)].pk_star = challenge.pk_star;
        row_signatures[static_cast<std::size_t>(i)].g_delta =
            parameters_.group().op(
                secret_key.elements.at(static_cast<std::size_t>(challenge.pk_star)),
                row_signatures[static_cast<std::size_t>(i)].g_delta);
    }

    profile.total_seconds = elapsed_seconds(total_start);
    last_sign_profile_ = profile;
    return Signature<ActionT>(std::move(row_signatures), std::move(commitment_hash));
}

template <class ActionT>
typename Signer<ActionT>::HonestRound Signer<ActionT>::sign_honest_round(
    OperationProfile* profile) const {
    HonestRound out;
    out.prf = PuncturablePRF::generate();

    std::vector<GroupElement> shares(static_cast<std::size_t>(parameters_.n));
    out.commitment.resize(static_cast<std::size_t>(parameters_.n + 1));

    GroupElement g_0 = parameters_.group().sample();
    auto act_start = Clock::now();
    out.commitment[0] = parameters_.action.act(g_0, parameters_.action.basepoint());
    if (profile != nullptr) {
        double seconds = elapsed_seconds(act_start);
        profile->act_seconds += seconds;
        profile->honest_act_seconds += seconds;
    }

    for (std::uint64_t i = 0; i < parameters_.n; ++i) {
        auto pprf_start = Clock::now();
        Output share_seed = out.prf.eval(parameters_.n, i);
        if (profile != nullptr) {
            double seconds = elapsed_seconds(pprf_start);
            profile->pprf_eval_seconds += seconds;
            profile->honest_pprf_eval_seconds += seconds;
        }

        auto elem_start = Clock::now();
        shares[static_cast<std::size_t>(i)] = parameters_.group().element_from_16_bytes(
            share_seed);
        if (profile != nullptr) {
            double seconds = elapsed_seconds(elem_start);
            profile->element_from_seed_seconds += seconds;
            profile->honest_element_from_seed_seconds += seconds;
        }

        act_start = Clock::now();
        out.commitment[static_cast<std::size_t>(i + 1)] =
            parameters_.action.act(
                shares[static_cast<std::size_t>(i)],
                out.commitment[static_cast<std::size_t>(i)]);
        if (profile != nullptr) {
            double seconds = elapsed_seconds(act_start);
            profile->act_seconds += seconds;
            profile->honest_act_seconds += seconds;
        }
    }

    auto group_start = Clock::now();
    GroupElement response_base = parameters_.group().inv(g_0);
    if (profile != nullptr) {
        double seconds = elapsed_seconds(group_start);
        profile->group_op_seconds += seconds;
        profile->honest_group_op_seconds += seconds;
    }
    for (std::uint64_t i = 0; i < parameters_.n; ++i) {
        group_start = Clock::now();
        response_base = parameters_.group().op(
            response_base,
            parameters_.group().inv(shares[static_cast<std::size_t>(i)]));
        if (profile != nullptr) {
            double seconds = elapsed_seconds(group_start);
            profile->group_op_seconds += seconds;
            profile->honest_group_op_seconds += seconds;
        }
    }

    out.response_base = response_base;
    out.signature = RowSignature<ActionT>(g_0, response_base, {}, 0, 0);
    return out;
}

} // namespace adaptor_signature_c
