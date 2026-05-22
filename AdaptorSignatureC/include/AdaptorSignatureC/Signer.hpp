#pragma once

#include "AdaptorSignatureC/Hash.hpp"

#include <utility>

namespace adaptor_signature_c {

template <class ActionT>
class Signer {
public:
    using Params = Parameters<ActionT>;
    using GroupElement = typename ActionT::GroupElement;
    using SetElement = typename ActionT::SetElement;

    explicit Signer(Params parameters);

    std::pair<SecretKey<ActionT>, PublicKey<ActionT>> keyGen() const;
    Signature<ActionT> sign(const SecretKey<ActionT>& secret_key,
                            const std::string& message) const;

    const Params& parameters() const { return parameters_; }
    const OperationProfile& last_sign_profile() const { return last_sign_profile_; }

protected:
    struct HonestRound {
        PuncturablePRF prf;
        CommitmentRow<ActionT> commitment;
        RowSignature<ActionT> signature;
        GroupElement response_base;
    };

    HonestRound sign_honest_round(OperationProfile* profile = nullptr) const;

    Params parameters_;
    mutable OperationProfile last_sign_profile_;
};

} // namespace adaptor_signature_c
