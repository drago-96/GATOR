#include "AdaptorSignatureC/Actions.hpp"

#include "Signer.cpp"
#include "Verifier.cpp"
#include "Buyer.cpp"
#include "Seller.cpp"

namespace adaptor_signature_c {

template class Signer<group_actions::MEDSAction>;
template class Signer<group_actions::LESSAction>;
template class Signer<group_actions::ALTEQAction>;
template class Signer<group_actions::ZpStarAction>;
template class Signer<group_actions::CSIDHAction>;
template class Signer<group_actions::CSIFiShAction>;

template class Verifier<group_actions::MEDSAction>;
template class Verifier<group_actions::LESSAction>;
template class Verifier<group_actions::ALTEQAction>;
template class Verifier<group_actions::ZpStarAction>;
template class Verifier<group_actions::CSIDHAction>;
template class Verifier<group_actions::CSIFiShAction>;

template class Buyer<group_actions::MEDSAction>;
template class Buyer<group_actions::LESSAction>;
template class Buyer<group_actions::ALTEQAction>;
template class Buyer<group_actions::ZpStarAction>;
template class Buyer<group_actions::CSIDHAction>;
template class Buyer<group_actions::CSIFiShAction>;

template class Seller<group_actions::MEDSAction>;
template class Seller<group_actions::LESSAction>;
template class Seller<group_actions::ALTEQAction>;
template class Seller<group_actions::ZpStarAction>;
template class Seller<group_actions::CSIDHAction>;
template class Seller<group_actions::CSIFiShAction>;

} // namespace adaptor_signature_c
