#pragma once
// Template definitions of the protocol, for explicit instantiation in the
// per-action module that uses them: GATOR_INSTANTIATE_PROTOCOL(group_actions::LESSAction).

#include "Signer.cpp"
#include "Verifier.cpp"
#include "Buyer.cpp"
#include "Seller.cpp"

#define GATOR_INSTANTIATE_PROTOCOL(ACTION)   \
    namespace adaptor_signature_c {          \
    template class Signer<ACTION>;           \
    template class Verifier<ACTION>;         \
    template class Buyer<ACTION>;            \
    template class Seller<ACTION>;           \
    }
