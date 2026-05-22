#pragma once

#include "AdaptorSignatureC/Verifier.hpp"

namespace adaptor_signature_c {

template <class ActionT>
class Seller : public Verifier<ActionT> {
public:
    using Params = Parameters<ActionT>;
    using SetElement = typename ActionT::SetElement;
    using GroupElement = typename ActionT::GroupElement;

    explicit Seller(Params parameters);

    bool preverify(const PublicKey<ActionT>& pk,
                   const std::string& message,
                   const Presignature<ActionT>& presignature,
                   const SetElement& instance) const;

    Signature<ActionT> adapt(const GroupElement& witness,
                             const Presignature<ActionT>& presignature,
                             const SetElement& instance,
                             const PublicKey<ActionT>& pk,
                             const std::string& message) const;

private:
    CommitmentRow<ActionT> preverify_round(const PublicKey<ActionT>& pk,
                                           const RowSignature<ActionT>& presig,
                                           const SetElement& instance,
                                           bool honest_round) const;
};

} // namespace adaptor_signature_c
