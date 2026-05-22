#include "AdaptorSignatureC/Hash.hpp"

#include <openssl/evp.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace adaptor_signature_c {
namespace {

constexpr std::size_t kSha256DigestSize = 32;

class Sha256Context {
public:
    Sha256Context();
    ~Sha256Context();

    Sha256Context(const Sha256Context& other);
    Sha256Context& operator=(const Sha256Context& other);

    Sha256Context(Sha256Context&& other) noexcept;
    Sha256Context& operator=(Sha256Context&& other) noexcept;

    void update(const void* data, std::size_t len);
    Bytes digest() const;

private:
    EVP_MD_CTX* ctx_ = nullptr;
};

void store_u32_be(std::uint8_t* out, std::uint32_t value) {
    out[0] = static_cast<std::uint8_t>((value >> 24) & 0xff);
    out[1] = static_cast<std::uint8_t>((value >> 16) & 0xff);
    out[2] = static_cast<std::uint8_t>((value >> 8) & 0xff);
    out[3] = static_cast<std::uint8_t>(value & 0xff);
}

void store_u64_be(std::uint8_t* out, std::uint64_t value) {
    for (int i = 0, shift = 56; shift >= 0; ++i, shift -= 8) {
        out[i] = static_cast<std::uint8_t>((value >> shift) & 0xff);
    }
}

void append_u32_be(Bytes& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>((value >> 24) & 0xff));
    out.push_back(static_cast<std::uint8_t>((value >> 16) & 0xff));
    out.push_back(static_cast<std::uint8_t>((value >> 8) & 0xff));
    out.push_back(static_cast<std::uint8_t>(value & 0xff));
}

template <std::size_t N>
void update_raw(Sha256Context& ctx, const char (&payload)[N]) {
    static_assert(N > 0);
    ctx.update(payload, N - 1);
}

template <std::size_t N>
void update_tagged(
    Sha256Context& ctx,
    const char (&tag)[N],
    const void* payload,
    std::size_t payload_size) {
    static_assert(N > 0);

    if (payload_size > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("tagged hash payload too large");
    }

    constexpr std::size_t tag_len = N - 1;
    std::array<std::uint8_t, tag_len + 4> header{};

    std::memcpy(header.data(), tag, tag_len);
    store_u32_be(
        header.data() + tag_len,
        static_cast<std::uint32_t>(payload_size));

    ctx.update(header.data(), header.size());

    if (payload_size != 0) {
        ctx.update(payload, payload_size);
    }
}

template <std::size_t N>
void update_tagged(
    Sha256Context& ctx,
    const char (&tag)[N],
    const Bytes& payload) {
    update_tagged(ctx, tag, payload.data(), payload.size());
}

template <std::size_t N>
void update_tagged(
    Sha256Context& ctx,
    const char (&tag)[N],
    const HashDigest& payload) {
    update_tagged(ctx, tag, payload.data(), payload.size());
}

template <std::size_t N>
void update_tagged_u32(
    Sha256Context& ctx,
    const char (&tag)[N],
    std::uint32_t value) {
    std::array<std::uint8_t, 4> buf{};
    store_u32_be(buf.data(), value);
    update_tagged(ctx, tag, buf.data(), buf.size());
}

template <std::size_t N>
void update_tagged_u64(
    Sha256Context& ctx,
    const char (&tag)[N],
    std::uint64_t value) {
    std::array<std::uint8_t, 8> buf{};
    store_u64_be(buf.data(), value);
    update_tagged(ctx, tag, buf.data(), buf.size());
}

const EVP_MD* sha256_md() {
    static EVP_MD* sha256 = EVP_MD_fetch(nullptr, "SHA2-256", nullptr);

    if (sha256 == nullptr) {
        throw std::runtime_error("EVP_MD_fetch failed for SHA2-256");
    }

    return sha256;
}

HashDigest bytes_to_digest(const Bytes& bytes) {
    if (bytes.size() != kSha256DigestSize) {
        throw std::runtime_error("SHA-256 digest size was not 32 bytes");
    }

    HashDigest out{};
    std::copy(bytes.begin(), bytes.end(), out.begin());
    return out;
}

HashDigest digest_from_context(const Sha256Context& ctx) {
    return bytes_to_digest(ctx.digest());
}

std::size_t next_power_of_two_at_least_one(std::size_t n) {
    std::size_t out = 1;

    while (out < n) {
        if (out > std::numeric_limits<std::size_t>::max() / 2) {
            throw std::overflow_error("Merkle tree size overflow");
        }

        out *= 2;
    }

    return out;
}

HashDigest hash_leaf(std::size_t index, const Bytes& payload) {
    Sha256Context ctx;

    update_raw(ctx, "commitment_leaf_merkle_v1");
    update_tagged_u64(ctx, "i", static_cast<std::uint64_t>(index));
    update_tagged(ctx, "x", payload);

    return digest_from_context(ctx);
}

HashDigest hash_pad_leaf(std::size_t index) {
    Sha256Context ctx;

    update_raw(ctx, "commitment_pad_leaf_merkle_v1");
    update_tagged_u64(ctx, "i", static_cast<std::uint64_t>(index));

    return digest_from_context(ctx);
}

HashDigest hash_node(
    const HashDigest& left,
    const HashDigest& right) {
    Sha256Context ctx;

    update_raw(ctx, "commitment_node_merkle_v1");
    update_tagged(ctx, "L", left);
    update_tagged(ctx, "R", right);

    return digest_from_context(ctx);
}

Bytes hash_row_tree_root(
    std::size_t row_len,
    const HashDigest& root) {
    Sha256Context ctx;

    update_raw(ctx, "commitment_row_merkle_v1");
    update_tagged_u64(ctx, "row_len", static_cast<std::uint64_t>(row_len));
    update_tagged(ctx, "root", root);

    return ctx.digest();
}

// split convention:
//
//   indices < split come from forward_tree
//   indices >= split come from backward_tree
//
// old i_star maps to:
//
//   split = i_star + 1
HashDigest mixed_cut_root(
    const CommitmentRowTree& forward_tree,
    const CommitmentRowTree& backward_tree,
    std::size_t node,
    std::size_t lo,
    std::size_t hi,
    std::size_t split) {
    if (hi <= split) {
        return forward_tree.nodes[node];
    }

    if (lo >= split) {
        return backward_tree.nodes[node];
    }

    const std::size_t mid = lo + (hi - lo) / 2;

    HashDigest left = mixed_cut_root(
        forward_tree,
        backward_tree,
        2 * node,
        lo,
        mid,
        split);

    HashDigest right = mixed_cut_root(
        forward_tree,
        backward_tree,
        2 * node + 1,
        mid,
        hi,
        split);

    return hash_node(left, right);
}

std::uint64_t challenge_scalar_from_digest(
    const Bytes& base_digest,
    std::uint32_t counter,
    std::uint64_t modulus) {
    if (modulus == 0) {
        throw std::invalid_argument("challenge modulus must be nonzero");
    }

    Bytes payload = base_digest;
    append_u32_be(payload, counter);

    Bytes h = sha256_bytes(payload);

    unsigned __int128 x = 0;

    for (std::uint8_t b : h) {
        x = (x << 8) | b;
        x %= modulus;
    }

    return static_cast<std::uint64_t>(x);
}

std::vector<Challenge> challenge_vector_from_digest(
    const Bytes& base_digest,
    std::uint64_t R,
    std::uint64_t n,
    std::uint64_t s) {
    if (n == 0 || s == 0) {
        throw std::invalid_argument("challenge moduli must be nonzero");
    }

    if (R > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
        throw std::invalid_argument("R too large");
    }

    std::vector<Challenge> out;
    out.reserve(static_cast<std::size_t>(R));

    std::uint32_t counter = 0;

    while (out.size() < static_cast<std::size_t>(R)) {
        Challenge challenge;
        challenge.i_star = challenge_scalar_from_digest(base_digest, counter++, n);
        challenge.pk_star = challenge_scalar_from_digest(base_digest, counter++, s);
        out.push_back(challenge);
    }

    return out;
}

void validate_cut_trees(
    const CommitmentRowTree& forward_tree,
    const CommitmentRowTree& backward_tree,
    std::uint64_t i_star) {
    if (forward_tree.row_len != backward_tree.row_len) {
        throw std::invalid_argument("Merkle cut trees have different row lengths");
    }

    if (forward_tree.leaf_count != backward_tree.leaf_count) {
        throw std::invalid_argument("Merkle cut trees have different leaf counts");
    }

    if (forward_tree.nodes.size() != backward_tree.nodes.size()) {
        throw std::invalid_argument("Merkle cut trees have different node counts");
    }

    if (forward_tree.row_len < 2) {
        throw std::out_of_range("Merkle cut row is too short");
    }

    if (i_star >= static_cast<std::uint64_t>(forward_tree.row_len - 1)) {
        throw std::out_of_range("Merkle cut i_star out of range");
    }
}

} // namespace

Sha256Context::Sha256Context() : ctx_(EVP_MD_CTX_new()) {
    if (ctx_ == nullptr) {
        throw std::runtime_error("EVP_MD_CTX_new failed");
    }

    if (EVP_DigestInit_ex(ctx_, sha256_md(), nullptr) != 1) {
        EVP_MD_CTX_free(ctx_);
        ctx_ = nullptr;
        throw std::runtime_error("EVP_DigestInit_ex failed for SHA2-256");
    }
}

Sha256Context::~Sha256Context() {
    EVP_MD_CTX_free(ctx_);
}

Sha256Context::Sha256Context(const Sha256Context& other)
    : ctx_(EVP_MD_CTX_new()) {
    if (ctx_ == nullptr) {
        throw std::runtime_error("EVP_MD_CTX_new failed");
    }

    if (EVP_MD_CTX_copy_ex(ctx_, other.ctx_) != 1) {
        EVP_MD_CTX_free(ctx_);
        ctx_ = nullptr;
        throw std::runtime_error("EVP_MD_CTX_copy_ex failed");
    }
}

Sha256Context& Sha256Context::operator=(const Sha256Context& other) {
    if (this == &other) {
        return *this;
    }

    EVP_MD_CTX* next = EVP_MD_CTX_new();

    if (next == nullptr) {
        throw std::runtime_error("EVP_MD_CTX_new failed");
    }

    if (EVP_MD_CTX_copy_ex(next, other.ctx_) != 1) {
        EVP_MD_CTX_free(next);
        throw std::runtime_error("EVP_MD_CTX_copy_ex failed");
    }

    EVP_MD_CTX_free(ctx_);
    ctx_ = next;

    return *this;
}

Sha256Context::Sha256Context(Sha256Context&& other) noexcept
    : ctx_(other.ctx_) {
    other.ctx_ = nullptr;
}

Sha256Context& Sha256Context::operator=(Sha256Context&& other) noexcept {
    if (this != &other) {
        EVP_MD_CTX_free(ctx_);
        ctx_ = other.ctx_;
        other.ctx_ = nullptr;
    }

    return *this;
}

void Sha256Context::update(const void* data, std::size_t len) {
    if (len == 0) {
        return;
    }

    if (EVP_DigestUpdate(ctx_, data, len) != 1) {
        throw std::runtime_error("EVP_DigestUpdate failed");
    }
}

Bytes Sha256Context::digest() const {
    Sha256Context copy(*this);

    const int md_size = EVP_MD_get_size(sha256_md());

    if (md_size <= 0) {
        throw std::runtime_error("EVP_MD_get_size failed");
    }

    Bytes out(static_cast<std::size_t>(md_size));
    unsigned int len = 0;

    if (EVP_DigestFinal_ex(copy.ctx_, out.data(), &len) != 1) {
        throw std::runtime_error("EVP_DigestFinal_ex failed");
    }

    out.resize(len);

    return out;
}

Bytes sha256_bytes(const Bytes& payload) {
    Sha256Context ctx;
    ctx.update(payload.data(), payload.size());
    return ctx.digest();
}

const HashDigest& CommitmentRowTree::root() const {
    if (nodes.size() <= 1) {
        throw std::logic_error("Merkle tree is empty");
    }

    return nodes[1];
}

CommitmentRowTree build_commitment_row_tree(
    const std::vector<Bytes>& row_serialized) {
    CommitmentRowTree tree;

    tree.row_len = row_serialized.size();
    tree.leaf_count = next_power_of_two_at_least_one(row_serialized.size());
    tree.nodes.resize(2 * tree.leaf_count);

    for (std::size_t i = 0; i < tree.leaf_count; ++i) {
        if (i < row_serialized.size()) {
            tree.nodes[tree.leaf_count + i] =
                hash_leaf(i, row_serialized[i]);
        } else {
            tree.nodes[tree.leaf_count + i] =
                hash_pad_leaf(i);
        }
    }

    for (std::size_t i = tree.leaf_count - 1; i > 0; --i) {
        tree.nodes[i] = hash_node(
            tree.nodes[2 * i],
            tree.nodes[2 * i + 1]);
    }

    return tree;
}

Bytes hash_serialized_row(
    const std::vector<Bytes>& row_serialized) {
    CommitmentRowTree tree = build_commitment_row_tree(row_serialized);

    return hash_row_tree_root(
        tree.row_len,
        tree.root());
}

Bytes hash_serialized_cut_row(
    const CommitmentRowTree& forward_tree,
    const CommitmentRowTree& backward_tree,
    std::uint64_t i_star) {
    validate_cut_trees(forward_tree, backward_tree, i_star);

    const std::size_t split = static_cast<std::size_t>(i_star + 1);

    HashDigest root = mixed_cut_root(
        forward_tree,
        backward_tree,
        1,
        0,
        forward_tree.leaf_count,
        split);

    return hash_row_tree_root(
        forward_tree.row_len,
        root);
}

Bytes hash_commitment(
    const std::vector<Bytes>& row_hashes) {
    if (row_hashes.size() > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument("too many row hashes");
    }

    Sha256Context ctx;

    update_raw(ctx, "commitment");
    update_tagged_u32(
        ctx,
        "rows",
        static_cast<std::uint32_t>(row_hashes.size()));

    for (const auto& row_hash : row_hashes) {
        update_tagged(ctx, "row_hash", row_hash);
    }

    return ctx.digest();
}

std::vector<Challenge> derive_challenges_from_serialized_inputs(
    const Bytes& protocol_id,
    std::uint64_t R,
    std::uint64_t n,
    std::uint64_t s,
    const Bytes& commitment_hash,
    const Bytes& pk_serialized,
    const std::string& message) {
    if (R > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())) {
        throw std::invalid_argument("R too large");
    }

    if (commitment_hash.size() != kSha256DigestSize) {
        throw std::invalid_argument("commitment hash must be 32 bytes");
    }

    Sha256Context base;

    update_tagged(base, "proto", protocol_id);
    update_tagged_u64(base, "R", R);
    update_tagged_u64(base, "n", n);
    update_tagged_u64(base, "s", s);
    update_tagged(base, "msg", message.data(), message.size());
    update_tagged(base, "commitment_hash", commitment_hash);
    update_tagged(base, "pk", pk_serialized);

    return challenge_vector_from_digest(base.digest(), R, n, s);
}

} // namespace adaptor_signature_c
