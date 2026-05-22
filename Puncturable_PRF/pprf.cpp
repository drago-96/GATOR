#include "pprf.h"

#include <algorithm>
#include <cstring>
#include <iterator>
#include <limits>
#include <openssl/rand.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "GGMTree.h"   // from the repo (also pulls AES_BLOCK_SIZE in their code)

static_assert(AES_BLOCK_SIZE == 16, "This implementation assumes AES_BLOCK_SIZE == 16");

namespace pprf {

// -------------------- Serialization format --------------------
//
// Little-endian encoding.
//
// Header:
//   magic[4]        = "PPRF"
//   version (u8)    = 1
//   out_len (u8)    = 16
//   tree_level (u8) = ceil(log2(n)) from GGMTree
//   reserved (u8)   = 0
//   n (u64)
//   punctured (u64)
//   cover_count (u32)
//
// Each cover entry:
//   node_index (u64)
//   node_level (u8)
//   reserved[7]
//   node_key[16]
//
// ---------------------------------------------------------------

// ---------- LE helpers ----------
static inline void put_u8(Bytes& b, std::uint8_t v) { b.push_back(v); }

static inline void put_u32(Bytes& b, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8*i)) & 0xFF));
}
static inline void put_u64(Bytes& b, std::uint64_t v) {
  for (int i = 0; i < 8; ++i) b.push_back(static_cast<std::uint8_t>((v >> (8*i)) & 0xFF));
}

static inline std::uint8_t get_u8(const std::uint8_t*& p, const std::uint8_t* end) {
  if (p + 1 > end) throw InvalidKeyBlob("invalid punctured key: truncated");
  return *p++;
}
static inline std::uint32_t get_u32(const std::uint8_t*& p, const std::uint8_t* end) {
  if (p + 4 > end) throw InvalidKeyBlob("invalid punctured key: truncated");
  std::uint32_t v = 0;
  for (int i = 0; i < 4; ++i) v |= (std::uint32_t)p[i] << (8*i);
  p += 4;
  return v;
}
static inline std::uint64_t get_u64(const std::uint8_t*& p, const std::uint8_t* end) {
  if (p + 8 > end) throw InvalidKeyBlob("invalid punctured key: truncated");
  std::uint64_t v = 0;
  for (int i = 0; i < 8; ++i) v |= (std::uint64_t)p[i] << (8*i);
  p += 8;
  return v;
}

// Cover check: does node (index,level) cover leaf x in a full 2^tree_level tree?
static inline bool covers(std::uint64_t x, const NodeKey& nk, std::uint8_t tree_level) {
  const int shift = (int)tree_level - (int)nk.level;
  const std::uint64_t start = nk.index << shift;
  const std::uint64_t end   = (nk.index + 1ULL) << shift;
  return (x >= start) && (x < end);
}

static Bytes encode_pk(const DecodedPK& pk) {
  if (pk.n == 0) throw InvalidKeyBlob("invalid punctured key: n==0");
  if (pk.punctured_index >= pk.n) {
    throw InvalidKeyBlob("invalid punctured key: punctured index out of range");
  }

  Bytes out;
  out.insert(out.end(), {'P','P','R','F'});
  put_u8(out, 1);
  put_u8(out, (std::uint8_t)OUT_LEN);
  put_u8(out, pk.tree_level);
  put_u8(out, 0);
  put_u64(out, pk.n);
  put_u64(out, pk.punctured_index);
  put_u32(out, (std::uint32_t)pk.path_keys.size());

  for (const auto& node : pk.path_keys) {
    put_u64(out, node.index);
    put_u8(out, node.level);
    for (int i = 0; i < 7; ++i) put_u8(out, 0);
    out.insert(out.end(), node.key.begin(), node.key.end());
  }

  return out;
}

static DecodedPK decode_pk(const Bytes& bytes) {
  const std::uint8_t* p = bytes.data();
  const std::uint8_t* end = bytes.data() + bytes.size();

  if (end - p < 4) throw InvalidKeyBlob("invalid punctured key: too short");
  if (!(p[0]=='P' && p[1]=='P' && p[2]=='R' && p[3]=='F'))
    throw InvalidKeyBlob("invalid punctured key: bad magic");
  p += 4;

  const std::uint8_t version = get_u8(p, end);
  if (version != 1) throw InvalidKeyBlob("invalid punctured key: unsupported version");

  const std::uint8_t out_len = get_u8(p, end);
  if (out_len != OUT_LEN) throw InvalidKeyBlob("invalid punctured key: wrong output length");

  const std::uint8_t tree_level = get_u8(p, end);
  (void)get_u8(p, end); // reserved

  const std::uint64_t n = get_u64(p, end);
  const std::uint64_t punctured_index = get_u64(p, end);
  const std::uint32_t cover_count = get_u32(p, end);

  if (n == 0) throw InvalidKeyBlob("invalid punctured key: n==0");
  if (punctured_index >= n) throw InvalidKeyBlob("invalid punctured key: punctured index out of range");

  DecodedPK pk;
  pk.n = n;
  pk.punctured_index = punctured_index;
  pk.tree_level = tree_level;
  pk.path_keys.reserve(cover_count);

  for (std::uint32_t i = 0; i < cover_count; ++i) {
    NodeKey nk;
    nk.index = get_u64(p, end);
    nk.level = get_u8(p, end);
    if (p + 7 > end) throw InvalidKeyBlob("invalid punctured key: truncated");
    p += 7; // reserved

    if (p + OUT_LEN > end) throw InvalidKeyBlob("invalid punctured key: truncated");
    std::memcpy(nk.key.data(), p, OUT_LEN);
    p += OUT_LEN;

    pk.path_keys.push_back(nk);
  }

  if (p != end) throw InvalidKeyBlob("invalid punctured key: trailing bytes");

  return pk;
}

// -------------------- Public API --------------------

PuncturedKey::PuncturedKey(DecodedPK decoded) : decoded_(std::move(decoded)) {
  if (decoded_.n == 0) throw InvalidKeyBlob("invalid punctured key: n==0");
  if (decoded_.punctured_index >= decoded_.n) {
    throw InvalidKeyBlob("invalid punctured key: punctured index out of range");
  }
}

Bytes PuncturedKey::serialize() const {
  return encode_pk(decoded_);
}

PuncturedKey PuncturedKey::deserialize(const Bytes& blob) {
  return PuncturedKey(decode_pk(blob));
}

std::optional<Output> PuncturedKey::partial_evaluate(std::uint64_t pos) const {
  if (decoded_.n == 0) throw InvalidKeyBlob("invalid punctured key: n==0");
  if (pos >= decoded_.n) {
    throw OutOfRange(
      "pos out of range: got " + std::to_string(pos) +
      ", expected 0.." + std::to_string(decoded_.n - 1)
    );
  }

  if (pos == decoded_.punctured_index) {
    return std::nullopt;
  }

  const NodeKey* chosen = nullptr;
  for (const auto& nk : decoded_.path_keys) {
    if (covers(pos, nk, decoded_.tree_level)) {
      chosen = &nk;
      break;
    }
  }
  if (!chosen) {
    throw InvalidKeyBlob("invalid punctured key: no covering node found for pos");
  }

  std::uint8_t tmp[AES_BLOCK_SIZE];
  std::memcpy(tmp, chosen->key.data(), AES_BLOCK_SIZE);

  const int down_steps = (int)decoded_.tree_level - (int)chosen->level;
  GGMTree::derive_key_from_tree(tmp, (long)pos, down_steps, 0);

  Output out{};
  std::memcpy(out.data(), tmp, AES_BLOCK_SIZE);
  return out;
}

Seed generate_seed() {
  Seed s{};
  if (RAND_bytes(s.data(), (int)s.size()) != 1) {
    throw std::runtime_error("RAND_bytes failed");
  }
  return s;
}

Bytes serialize_seed(const Seed& seed) {
  return Bytes(seed.begin(), seed.end());
}

Seed deserialize_seed(const Bytes& blob) {
  if (blob.size() != OUT_LEN) {
    throw std::invalid_argument("seed must be exactly 16 bytes");
  }
  Seed seed{};
  std::memcpy(seed.data(), blob.data(), OUT_LEN);
  return seed;
}

PuncturedKey puncture_key_minimal_cover(
    const Seed& seed,
    std::uint64_t n,
    std::uint64_t punctured_index) {
  if (n == 0) throw std::invalid_argument("n must be > 0");
  if (punctured_index >= n) throw OutOfRange("punctured_index out of range: expected 0..n-1");

  GGMTree tree((long)n);
  const int level = tree.get_level();

  std::vector<long> all;
  all.reserve((size_t)n);
  for (std::uint64_t i = 0; i < n; ++i) all.push_back((long)i);

  std::vector<long> del{(long)punctured_index};
  std::vector<long> remain;
  remain.reserve((size_t)(n - 1));

  std::set_difference(all.begin(), all.end(), del.begin(), del.end(), std::back_inserter(remain));

  std::vector<GGMNode> leaf_nodes;
  leaf_nodes.reserve(remain.size());
  for (long p : remain) leaf_nodes.emplace_back(GGMNode(p, level));

  std::vector<GGMNode> cover_nodes = tree.min_coverage(leaf_nodes);

  DecodedPK decoded;
  decoded.n = n;
  decoded.punctured_index = punctured_index;
  decoded.tree_level = (std::uint8_t)level;
  decoded.path_keys.reserve(cover_nodes.size());

  for (auto& node : cover_nodes) {
    // Derive master -> node key
    std::uint8_t tmp[AES_BLOCK_SIZE];
    std::memcpy(tmp, seed.data(), AES_BLOCK_SIZE);
    GGMTree::derive_key_from_tree(tmp, node.index, node.level, 0);

    NodeKey node_key;
    node_key.index = (std::uint64_t)node.index;
    node_key.level = (std::uint8_t)node.level;
    std::memcpy(node_key.key.data(), tmp, AES_BLOCK_SIZE);
    decoded.path_keys.push_back(node_key);
  }

  return PuncturedKey(std::move(decoded));
}

PuncturedKey puncture_key_standard(
    const Seed& seed,
    std::uint64_t n,
    std::uint64_t punctured_index) {
  if (n == 0) throw std::invalid_argument("n must be > 0");
  if (punctured_index >= n) throw OutOfRange("punctured_index out of range: expected 0..n-1");

  GGMTree tree((long)n);
  const int level = tree.get_level();

  DecodedPK decoded;
  decoded.n = n;
  decoded.punctured_index = punctured_index;
  decoded.tree_level = (std::uint8_t)level;
  decoded.path_keys.reserve((std::size_t)level);

  for (int node_level = 1; node_level <= level; ++node_level) {
    const std::uint64_t ancestor =
        punctured_index >> (std::uint64_t)(level - node_level);
    const std::uint64_t sibling = ancestor ^ 1ULL;

    std::uint8_t tmp[AES_BLOCK_SIZE];
    std::memcpy(tmp, seed.data(), AES_BLOCK_SIZE);
    GGMTree::derive_key_from_tree(tmp, (long)sibling, node_level, 0);

    NodeKey node_key;
    node_key.index = sibling;
    node_key.level = (std::uint8_t)node_level;
    std::memcpy(node_key.key.data(), tmp, AES_BLOCK_SIZE);
    decoded.path_keys.push_back(node_key);
  }

  return PuncturedKey(std::move(decoded));
}

PuncturedKey puncture_key(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index) {
  return puncture_key_standard(seed, n, punctured_index);
}

Bytes puncture(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index) {
  return puncture_key(seed, n, punctured_index).serialize();
}

Bytes puncture_standard(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index) {
  return puncture_key_standard(seed, n, punctured_index).serialize();
}

Bytes puncture_minimal_cover(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index) {
  return puncture_key_minimal_cover(seed, n, punctured_index).serialize();
}

std::optional<Output> eval(const Bytes& pk_blob, std::uint64_t pos) {
  return PuncturedKey::deserialize(pk_blob).partial_evaluate(pos);
}

std::optional<Output> eval(const PuncturedKey& pk, std::uint64_t pos) {
  return pk.partial_evaluate(pos);
}
Output eval_full(const Seed& seed, std::uint64_t n, std::uint64_t pos) {
    if (n == 0) throw std::invalid_argument("n must be > 0");
    if (pos >= n) {
      throw OutOfRange(
        "pos out of range: got " + std::to_string(pos) +
        ", expected 0.." + std::to_string(n - 1)
      );
    }
  
    GGMTree tree((long)n);
    const int level = tree.get_level();
  
    std::uint8_t tmp[AES_BLOCK_SIZE];
    std::memcpy(tmp, seed.data(), AES_BLOCK_SIZE);
  
    // Derive root -> leaf(pos) in the full 2^level tree.
    GGMTree::derive_key_from_tree(tmp, (long)pos, level, 0);
  
    Output out{};
    std::memcpy(out.data(), tmp, AES_BLOCK_SIZE);
    return out;
  }



PuncturablePRF::PuncturablePRF() : seed(pprf::generate_seed()) {}

PuncturablePRF PuncturablePRF::generate() {
    return PuncturablePRF(pprf::generate_seed());
}

PuncturablePRF PuncturablePRF::deserialize(const Bytes& blob) {
    return PuncturablePRF(pprf::deserialize_seed(blob));
}

Bytes PuncturablePRF::serialize() const {
    return pprf::serialize_seed(seed);
}

Output PuncturablePRF::eval(std::uint64_t n, std::uint64_t pos) const {
    return pprf::eval_full(seed, n, pos);
}

PuncturedKey PuncturablePRF::puncture(std::uint64_t n, std::uint64_t punctured_index) const {
    return pprf::puncture_key_standard(seed, n, punctured_index);
}

PuncturedKey PuncturablePRF::puncture_standard(
    std::uint64_t n,
    std::uint64_t punctured_index) const {
    return pprf::puncture_key_standard(seed, n, punctured_index);
}

PuncturedKey PuncturablePRF::puncture_minimal_cover(
    std::uint64_t n,
    std::uint64_t punctured_index) const {
    return pprf::puncture_key_minimal_cover(seed, n, punctured_index);
}
  
  


} // namespace pprf
