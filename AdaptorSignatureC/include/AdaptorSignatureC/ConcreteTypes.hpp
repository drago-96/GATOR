#pragma once

#include "AdaptorSignatureC/Buyer.hpp"
#include "AdaptorSignatureC/Seller.hpp"

namespace adaptor_signature_c {

using ALTEQParameters = Parameters<group_actions::ALTEQAction>;
using ALTEQSecretKey = SecretKey<group_actions::ALTEQAction>;
using ALTEQPublicKey = PublicKey<group_actions::ALTEQAction>;
using ALTEQRowSignature = RowSignature<group_actions::ALTEQAction>;
using ALTEQSignature = Signature<group_actions::ALTEQAction>;
using ALTEQPresignature = Presignature<group_actions::ALTEQAction>;
using ALTEQSigner = Signer<group_actions::ALTEQAction>;
using ALTEQVerifier = Verifier<group_actions::ALTEQAction>;
using ALTEQBuyer = Buyer<group_actions::ALTEQAction>;
using ALTEQSeller = Seller<group_actions::ALTEQAction>;

using MEDSParameters = Parameters<group_actions::MEDSAction>;
using MEDSSecretKey = SecretKey<group_actions::MEDSAction>;
using MEDSPublicKey = PublicKey<group_actions::MEDSAction>;
using MEDSRowSignature = RowSignature<group_actions::MEDSAction>;
using MEDSSignature = Signature<group_actions::MEDSAction>;
using MEDSPresignature = Presignature<group_actions::MEDSAction>;
using MEDSSigner = Signer<group_actions::MEDSAction>;
using MEDSVerifier = Verifier<group_actions::MEDSAction>;
using MEDSBuyer = Buyer<group_actions::MEDSAction>;
using MEDSSeller = Seller<group_actions::MEDSAction>;

using LESSParameters = Parameters<group_actions::LESSAction>;
using LESSSecretKey = SecretKey<group_actions::LESSAction>;
using LESSPublicKey = PublicKey<group_actions::LESSAction>;
using LESSRowSignature = RowSignature<group_actions::LESSAction>;
using LESSSignature = Signature<group_actions::LESSAction>;
using LESSPresignature = Presignature<group_actions::LESSAction>;
using LESSSigner = Signer<group_actions::LESSAction>;
using LESSVerifier = Verifier<group_actions::LESSAction>;
using LESSBuyer = Buyer<group_actions::LESSAction>;
using LESSSeller = Seller<group_actions::LESSAction>;

using ZpStarParameters = Parameters<group_actions::ZpStarAction>;
using ZpStarSecretKey = SecretKey<group_actions::ZpStarAction>;
using ZpStarPublicKey = PublicKey<group_actions::ZpStarAction>;
using ZpStarRowSignature = RowSignature<group_actions::ZpStarAction>;
using ZpStarSignature = Signature<group_actions::ZpStarAction>;
using ZpStarPresignature = Presignature<group_actions::ZpStarAction>;
using ZpStarSigner = Signer<group_actions::ZpStarAction>;
using ZpStarVerifier = Verifier<group_actions::ZpStarAction>;
using ZpStarBuyer = Buyer<group_actions::ZpStarAction>;
using ZpStarSeller = Seller<group_actions::ZpStarAction>;

using CSIDHParameters = Parameters<group_actions::CSIDHAction>;
using CSIDHSecretKey = SecretKey<group_actions::CSIDHAction>;
using CSIDHPublicKey = PublicKey<group_actions::CSIDHAction>;
using CSIDHRowSignature = RowSignature<group_actions::CSIDHAction>;
using CSIDHSignature = Signature<group_actions::CSIDHAction>;
using CSIDHPresignature = Presignature<group_actions::CSIDHAction>;
using CSIDHSigner = Signer<group_actions::CSIDHAction>;
using CSIDHVerifier = Verifier<group_actions::CSIDHAction>;
using CSIDHBuyer = Buyer<group_actions::CSIDHAction>;
using CSIDHSeller = Seller<group_actions::CSIDHAction>;

using CSIFiShParameters = Parameters<group_actions::CSIFiShAction>;
using CSIFiShSecretKey = SecretKey<group_actions::CSIFiShAction>;
using CSIFiShPublicKey = PublicKey<group_actions::CSIFiShAction>;
using CSIFiShRowSignature = RowSignature<group_actions::CSIFiShAction>;
using CSIFiShSignature = Signature<group_actions::CSIFiShAction>;
using CSIFiShPresignature = Presignature<group_actions::CSIFiShAction>;
using CSIFiShSigner = Signer<group_actions::CSIFiShAction>;
using CSIFiShVerifier = Verifier<group_actions::CSIFiShAction>;
using CSIFiShBuyer = Buyer<group_actions::CSIFiShAction>;
using CSIFiShSeller = Seller<group_actions::CSIFiShAction>;

} // namespace adaptor_signature_c
