#pragma once

#include "AdaptorSignatureC/Signer.hpp"

namespace adaptor_signature_c {

template <class ActionT>
class Verifier {
public:
    using Params = Parameters<ActionT>;
    using SetElement = typename ActionT::SetElement;
    using GroupElement = typename ActionT::GroupElement;

    explicit Verifier(Params parameters);

    bool verify(const Signature<ActionT>& sig,
                const std::string& message,
                const PublicKey<ActionT>& pk) const;

    const Params& parameters() const { return parameters_; }

protected:
    CommitmentRow<ActionT> verify_single_round(const PublicKey<ActionT>& pk,
                                               const RowSignature<ActionT>& sig) const;

    CommitmentRow<ActionT> extract_commitments(SetElement x_0,
                                               const RowSignature<ActionT>& sig,
                                               const SetElement& terminal) const;

    Params parameters_;
};

} // namespace adaptor_signature_c
