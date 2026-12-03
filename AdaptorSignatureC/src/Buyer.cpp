#include "AdaptorSignatureC/Buyer.hpp"
#include "Timing.hpp"

#include <openssl/rand.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <stdexcept>

namespace adaptor_signature_c {

namespace {

// Uniform random bit generator on top of OpenSSL's CSPRNG (RAND_bytes), with a small
// buffer so that shuffling n indices does not call RAND_bytes n times. Used for the
// cheating round j* and for the order in which the cut indices i* are tried.
class SecureRandomBits {
public:
    using result_type = std::uint64_t;
    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return std::numeric_limits<result_type>::max(); }

    result_type operator()() {
        if (next_ == buffer_.size()) {
            if (RAND_bytes(reinterpret_cast<unsigned char*>(buffer_.data()),
                           static_cast<int>(sizeof(buffer_))) != 1) {
                throw std::runtime_error("RAND_bytes failed");
            }
            next_ = 0;
        }
        return buffer_[next_++];
    }

private:
    std::array<result_type, 32> buffer_{};
    std::size_t next_ = buffer_.size();
};

}  // namespace

using detail::Clock;
using detail::elapsed_seconds;

template <class ActionT>
Buyer<ActionT>::Buyer(Params parameters) : Base(std::move(parameters)) {}

template <class ActionT>
typename Buyer<ActionT>::CheatingRound Buyer<ActionT>::presign_cheating_round(
    const SetElement& instance,
    const PublicKey<ActionT>& pk,
    OperationProfile* profile) const {
    CheatingRound out;
    out.prf = PuncturablePRF::generate();
    out.g_0 = this->parameters_.group().sample();
    out.g_delta = this->parameters_.group().sample();
    out.forward.resize(static_cast<std::size_t>(this->parameters_.n + 1));
    out.backward.resize(static_cast<std::size_t>(this->parameters_.n + 1));

    std::vector<GroupElement> shares(static_cast<std::size_t>(this->parameters_.n));
    for (std::uint64_t i = 0; i < this->parameters_.n; ++i) {
        auto pprf_start = Clock::now();
        Output share_seed = out.prf.eval(this->parameters_.n, i);
        if (profile != nullptr) {
            double seconds = elapsed_seconds(pprf_start);
            profile->pprf_eval_seconds += seconds;
            profile->cheating_pprf_eval_seconds += seconds;
        }

        auto elem_start = Clock::now();
        shares[static_cast<std::size_t>(i)] = this->parameters_.group().element_from_16_bytes(
            share_seed);
        if (profile != nullptr) {
            double seconds = elapsed_seconds(elem_start);
            profile->element_from_seed_seconds += seconds;
            profile->cheating_element_from_seed_seconds += seconds;
        }
    }

    auto act_start = Clock::now();
    out.forward[0] = this->parameters_.action.act(out.g_0, instance);
    if (profile != nullptr) {
        double seconds = elapsed_seconds(act_start);
        profile->act_seconds += seconds;
        profile->cheating_act_seconds += seconds;
    }
    for (std::uint64_t i = 0; i < this->parameters_.n; ++i) {
        act_start = Clock::now();
        out.forward[static_cast<std::size_t>(i + 1)] =
            this->parameters_.action.act(
                shares[static_cast<std::size_t>(i)],
                out.forward[static_cast<std::size_t>(i)]);
        if (profile != nullptr) {
            double seconds = elapsed_seconds(act_start);
            profile->act_seconds += seconds;
            profile->cheating_act_seconds += seconds;
        }
    }

    auto act_inv_start = Clock::now();
    out.backward[static_cast<std::size_t>(this->parameters_.n)] =
        this->parameters_.action.act_inv(out.g_delta, pk.first_element());
    if (profile != nullptr) {
        double seconds = elapsed_seconds(act_inv_start);
        profile->act_inv_seconds += seconds;
        profile->cheating_act_inv_seconds += seconds;
    }
    for (std::int64_t i = static_cast<std::int64_t>(this->parameters_.n) - 1; i >= 0; --i) {
        act_inv_start = Clock::now();
        out.backward[static_cast<std::size_t>(i)] =
            this->parameters_.action.act_inv(
                shares[static_cast<std::size_t>(i)],
                out.backward[static_cast<std::size_t>(i + 1)]);
        if (profile != nullptr) {
            double seconds = elapsed_seconds(act_inv_start);
            profile->act_inv_seconds += seconds;
            profile->cheating_act_inv_seconds += seconds;
        }
    }

    return out;
}

template <class ActionT>
Presignature<ActionT> Buyer<ActionT>::presign(
    const SecretKey<ActionT>& secret_key,
    const std::string& message,
    const SetElement& instance) const {
    OperationProfile profile;
    auto total_start = Clock::now();

    auto key_start = Clock::now();
    if (secret_key.elements.size() != this->parameters_.s) {
        throw std::invalid_argument("secret key element count does not match params.s");
    }
    auto act_start = Clock::now();
    SetElement basepoint = this->parameters_.action.basepoint();
    std::vector<SetElement> pk_elements;
    pk_elements.reserve(secret_key.elements.size());
    for (const GroupElement& sk_element : secret_key.elements) {
        pk_elements.push_back(this->parameters_.action.act(sk_element, basepoint));
    }
    PublicKey<ActionT> public_key(std::move(pk_elements));
    profile.act_seconds += elapsed_seconds(act_start);
    profile.key_derivation_seconds += elapsed_seconds(key_start);

    std::vector<CommitmentRow<ActionT>> commitment(static_cast<std::size_t>(this->parameters_.R));
    std::vector<Bytes> commitment_row_hashes(static_cast<std::size_t>(this->parameters_.R));
    std::vector<RowSignature<ActionT>> sigma(static_cast<std::size_t>(this->parameters_.R));
    std::vector<std::optional<PuncturablePRF>> prfs(static_cast<std::size_t>(this->parameters_.R));

    SecureRandomBits rng;
    std::uniform_int_distribution<std::uint64_t> round_dist(0, this->parameters_.R - 1);
    const std::uint64_t j_star = round_dist(rng);
    profile.j_star = j_star;

    for (std::uint64_t k = 0; k < this->parameters_.R; ++k) {
        if (k == j_star) {
            continue;
        }
        auto honest_start = Clock::now();
        auto round = this->sign_honest_round(&profile);
        profile.honest_round_seconds += elapsed_seconds(honest_start);
        profile.honest_round_count += 1;
        prfs[static_cast<std::size_t>(k)] = round.prf;
        commitment[static_cast<std::size_t>(k)] = std::move(round.commitment);
        auto hash_start = Clock::now();
        commitment_row_hashes[static_cast<std::size_t>(k)] =
            hash_row(this->parameters_, commitment[static_cast<std::size_t>(k)]);
        {
            double seconds = elapsed_seconds(hash_start);
            profile.hash_seconds += seconds;
            profile.honest_hash_seconds += seconds;
        }
        profile.hash_calls += 1;
        sigma[static_cast<std::size_t>(k)] = std::move(round.signature);
    }

    std::uint64_t accepted_i_star = 0;
    CheatingRound cheating;
    Bytes commitment_hash;
    std::vector<Challenge> challenge_vector;

    // Serialize the public key once: the challenge is re-derived for every cut
    // trial below, and re-serializing a large public key each time dominated
    // pre-signing for large s (same hash input, so signatures are unchanged).
    const Bytes public_key_serialized = public_key.serialize(this->parameters_);

    while (true) {
        profile.full_resample_count += 1;
        auto cheating_start = Clock::now();
        cheating = presign_cheating_round(instance, public_key, &profile);
        profile.cheating_round_seconds += elapsed_seconds(cheating_start);
        profile.cheating_round_count += 1;

        auto serialize_start = Clock::now();
        std::vector<Bytes> forward_serialized = serialize_row(this->parameters_, cheating.forward);
        std::vector<Bytes> backward_serialized = serialize_row(this->parameters_, cheating.backward);
        profile.serialize_seconds += elapsed_seconds(serialize_start);

        auto merkle_start = Clock::now();

        CommitmentRowTree forward_tree =
            build_commitment_row_tree(forward_serialized);

        CommitmentRowTree backward_tree =
            build_commitment_row_tree(backward_serialized);

        {
            double seconds = elapsed_seconds(merkle_start);
            profile.prefix_hash_seconds += seconds;
            profile.cheating_hash_seconds += seconds;
            profile.hash_seconds += seconds;
        }

        std::vector<std::uint64_t> candidate_indices;
        candidate_indices.reserve(static_cast<std::size_t>(this->parameters_.n));
        for (std::uint64_t i = 0; i < this->parameters_.n; ++i) {
            candidate_indices.push_back(i);
        }
        auto shuffle_start = Clock::now();
        std::shuffle(candidate_indices.begin(), candidate_indices.end(), rng);
        profile.shuffle_seconds += elapsed_seconds(shuffle_start);

        bool accepted = false;
        for (std::uint64_t candidate : candidate_indices) {
            profile.cut_trials += 1;
            auto candidate_hash_start = Clock::now();
            commitment_row_hashes[static_cast<std::size_t>(j_star)] =
                hash_serialized_cut_row(
                    forward_tree,
                    backward_tree,
                    candidate);
            {
                double seconds = elapsed_seconds(candidate_hash_start);
                profile.candidate_hash_seconds += seconds;
                profile.cheating_hash_seconds += seconds;
                profile.hash_seconds += seconds;
            }

            auto challenge_hash_start = Clock::now();
            commitment_hash = hash_commitment(commitment_row_hashes);
            challenge_vector = derive_challenges(
                this->parameters_,
                commitment_hash,
                public_key_serialized,
                message);
            {
                double seconds = elapsed_seconds(challenge_hash_start);
                profile.challenge_hash_seconds += seconds;
                profile.cheating_hash_seconds += seconds;
                profile.hash_seconds += seconds;
            }
            profile.hash_calls += 1;
            if (candidate == challenge_vector[static_cast<std::size_t>(j_star)].i_star) {
                accepted_i_star = candidate;
                accepted = true;
                break;
            }
        }
        if (accepted) {
            break;
        }
    }

    prfs[static_cast<std::size_t>(j_star)] = cheating.prf;
    profile.accepted_i_star = accepted_i_star;
    for (std::uint64_t k = 0; k < this->parameters_.R; ++k) {
        const Challenge& challenge = challenge_vector[static_cast<std::size_t>(k)];
        auto puncture_start = Clock::now();
        PuncturedKey punctured_key =
            prfs[static_cast<std::size_t>(k)]->puncture(this->parameters_.n, challenge.i_star);
        profile.puncture_seconds += elapsed_seconds(puncture_start);

        if (k == j_star) {
            GroupElement pk_adjustment = this->parameters_.group().op(
                secret_key.elements.at(static_cast<std::size_t>(challenge.pk_star)),
                this->parameters_.group().inv(secret_key.elements.front()));
            GroupElement g_delta = this->parameters_.group().op(
                pk_adjustment,
                cheating.g_delta);
            sigma[static_cast<std::size_t>(k)] =
                RowSignature<ActionT>(
                    cheating.g_0,
                    std::move(g_delta),
                    std::move(punctured_key),
                    accepted_i_star,
                    challenge.pk_star);
        } else {
            sigma[static_cast<std::size_t>(k)].punctured_key = std::move(punctured_key);
            sigma[static_cast<std::size_t>(k)].i_star = challenge.i_star;
            sigma[static_cast<std::size_t>(k)].pk_star = challenge.pk_star;
            sigma[static_cast<std::size_t>(k)].g_delta =
                this->parameters_.group().op(
                    secret_key.elements.at(static_cast<std::size_t>(challenge.pk_star)),
                    sigma[static_cast<std::size_t>(k)].g_delta);
        }
    }

    profile.total_seconds = elapsed_seconds(total_start);
    this->last_presign_profile_ = profile;
    return Presignature<ActionT>(std::move(sigma), j_star, std::move(commitment_hash));
}

template <class ActionT>
typename Buyer<ActionT>::GroupElement Buyer<ActionT>::extract(
    const Signature<ActionT>& sig,
    const Presignature<ActionT>& presignature,
    const SetElement&,
    const PublicKey<ActionT>&,
    const std::string&) const {
    const RowSignature<ActionT>& presig =
        presignature.presignature.at(static_cast<std::size_t>(presignature.j_star));
    const RowSignature<ActionT>& adapted =
        sig.row_signatures.at(static_cast<std::size_t>(presignature.j_star));
    return this->parameters_.group().op(this->parameters_.group().inv(presig.g_0), adapted.g_0);
}

} // namespace adaptor_signature_c
