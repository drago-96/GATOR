#pragma once

#include "AdaptorSignatureC/Signer.hpp"

namespace adaptor_signature_c {

template <class ActionT>
class Buyer : public Signer<ActionT> {
public:
    using Base = Signer<ActionT>;
    using Params = Parameters<ActionT>;
    using GroupElement = typename ActionT::GroupElement;
    using SetElement = typename ActionT::SetElement;

    explicit Buyer(Params parameters);

    Presignature<ActionT> presign(const SecretKey<ActionT>& secret_key,
                                  const std::string& message,
                                  const SetElement& instance) const;

    GroupElement extract(const Signature<ActionT>& sig,
                         const Presignature<ActionT>& presignature,
                         const SetElement& instance,
                         const PublicKey<ActionT>& pk,
                         const std::string& message) const;
    const OperationProfile& last_presign_profile() const { return last_presign_profile_; }

private:
    struct CheatingRound {
        PuncturablePRF prf;
        GroupElement g_0;
        GroupElement g_delta;
        CommitmentRow<ActionT> forward;
        CommitmentRow<ActionT> backward;
    };

    CheatingRound presign_cheating_round(const SetElement& instance,
                                         const PublicKey<ActionT>& pk,
                                         OperationProfile* profile = nullptr) const;

    mutable OperationProfile last_presign_profile_;
};

} // namespace adaptor_signature_c
