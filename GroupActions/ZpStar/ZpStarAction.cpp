#include "ZpStarAction.hpp"

#include <openssl/sha.h>

#include <algorithm>
#include <numeric>
#include <random>
#include <stdexcept>

namespace group_actions {

namespace {

std::uint64_t mod_mul(std::uint64_t a, std::uint64_t b, std::uint64_t mod) {
    return static_cast<std::uint64_t>((static_cast<unsigned __int128>(a) * b) % mod);
}

std::uint64_t mod_pow(std::uint64_t base, std::uint64_t exp, std::uint64_t mod) {
    std::uint64_t result = 1 % mod;
    while (exp > 0) {
        if (exp & 1) {
            result = mod_mul(result, base, mod);
        }
        base = mod_mul(base, base, mod);
        exp >>= 1;
    }
    return result;
}

std::int64_t egcd(std::int64_t a, std::int64_t b, std::int64_t& x, std::int64_t& y) {
    if (b == 0) {
        x = 1;
        y = 0;
        return a;
    }
    std::int64_t x1 = 0;
    std::int64_t y1 = 0;
    std::int64_t d = egcd(b, a % b, x1, y1);
    x = y1;
    y = x1 - y1 * (a / b);
    return d;
}

std::uint64_t mod_inv(std::uint64_t a, std::uint64_t mod) {
    std::int64_t x = 0;
    std::int64_t y = 0;
    std::int64_t d = egcd(static_cast<std::int64_t>(a), static_cast<std::int64_t>(mod), x, y);
    if (d != 1) {
        throw std::invalid_argument("element is not invertible");
    }
    std::int64_t out = x % static_cast<std::int64_t>(mod);
    if (out < 0) {
        out += static_cast<std::int64_t>(mod);
    }
    return static_cast<std::uint64_t>(out);
}

std::vector<std::uint8_t> fixed_width_be(std::uint64_t value, std::uint64_t modulus) {
    std::size_t width = 1;
    std::uint64_t tmp = modulus;
    while (tmp > 0xff) {
        width += 1;
        tmp >>= 8;
    }
    std::vector<std::uint8_t> out(width);
    for (std::size_t i = 0; i < width; ++i) {
        out[width - i - 1] = static_cast<std::uint8_t>(value & 0xff);
        value >>= 8;
    }
    return out;
}

std::uint64_t fixed_width_be_to_u64(const std::vector<std::uint8_t>& blob,
                                    std::uint64_t modulus) {
    std::size_t width = 1;
    std::uint64_t tmp = modulus;
    while (tmp > 0xff) {
        width += 1;
        tmp >>= 8;
    }
    if (blob.size() != width) {
        throw std::invalid_argument("invalid fixed-width integer serialization length");
    }
    std::uint64_t value = 0;
    for (std::uint8_t byte : blob) {
        value = (value << 8) | byte;
    }
    return value;
}

} // namespace

ZpStarGroup::ZpStarGroup(std::uint64_t p) : p_(p) {
    if (p <= 2) {
        throw std::invalid_argument("p must be an odd prime");
    }
}

std::uint64_t ZpStarGroup::sample() const {
    static thread_local std::mt19937_64 rng(std::random_device{}());
    std::uniform_int_distribution<std::uint64_t> dist(1, modulus() - 1);
    while (true) {
        std::uint64_t g = dist(rng);
        if (std::gcd(g, modulus()) == 1) {
            return g;
        }
    }
}

std::uint64_t ZpStarGroup::op(const std::uint64_t& lhs, const std::uint64_t& rhs) const {
    return mod_mul(lhs, rhs, modulus());
}

std::uint64_t ZpStarGroup::inv(const std::uint64_t& g) const {
    return mod_inv(g, modulus());
}

std::uint64_t ZpStarGroup::identity() const {
    return 1;
}

std::uint64_t ZpStarGroup::element_from_16_bytes(const std::array<std::uint8_t, 16>& seed) const {
    std::uint32_t counter = 0;
    while (true) {
        std::array<std::uint8_t, 20> payload{};
        std::copy(seed.begin(), seed.end(), payload.begin());
        payload[16] = static_cast<std::uint8_t>((counter >> 24) & 0xff);
        payload[17] = static_cast<std::uint8_t>((counter >> 16) & 0xff);
        payload[18] = static_cast<std::uint8_t>((counter >> 8) & 0xff);
        payload[19] = static_cast<std::uint8_t>(counter & 0xff);
        std::array<std::uint8_t, SHA256_DIGEST_LENGTH> digest{};
        SHA256(payload.data(), payload.size(), digest.data());

        unsigned __int128 x = 0;
        for (std::uint8_t b : digest) {
            x = ((x << 8) | b) % modulus();
        }
        std::uint64_t candidate = static_cast<std::uint64_t>(x);
        if (candidate != 0 && std::gcd(candidate, modulus()) == 1) {
            return candidate;
        }
        counter += 1;
    }
}

std::vector<std::uint8_t> ZpStarGroup::serialize_group_element(const std::uint64_t& g) const {
    return fixed_width_be(g % modulus(), modulus());
}

std::uint64_t ZpStarGroup::deserialize_group_element(
    const std::vector<std::uint8_t>& blob) const {
    return fixed_width_be_to_u64(blob, modulus()) % modulus();
}

ZpStarAction::ZpStarAction(ZpStarGroup group) : group_(std::move(group)) {}

const ZpStarGroup& ZpStarAction::group() const {
    return group_;
}

std::uint64_t ZpStarAction::act(const std::uint64_t& g, const std::uint64_t& x) const {
    if (x % group_.p() == 0) {
        throw std::invalid_argument("x must lie in Z_p^*");
    }
    return mod_pow(x, g, group_.p());
}

std::uint64_t ZpStarAction::basepoint() const {
    const std::uint64_t p = group_.p();
    const std::uint64_t n = p - 1;
    std::vector<std::uint64_t> primes;
    std::uint64_t remaining = n;
    for (std::uint64_t q = 2; q * q <= remaining; ++q) {
        if (remaining % q == 0) {
            primes.push_back(q);
            while (remaining % q == 0) {
                remaining /= q;
            }
        }
    }
    if (remaining > 1) {
        primes.push_back(remaining);
    }

    for (std::uint64_t g = 2; g < p; ++g) {
        bool ok = true;
        for (std::uint64_t q : primes) {
            if (mod_pow(g, n / q, p) == 1) {
                ok = false;
                break;
            }
        }
        if (ok) {
            return g;
        }
    }
    throw std::runtime_error("failed to find primitive root");
}

std::vector<std::uint8_t> ZpStarAction::serialize(const std::uint64_t& x) const {
    return fixed_width_be(x % group_.p(), group_.p());
}

std::uint64_t ZpStarAction::deserialize(const std::vector<std::uint8_t>& blob) const {
    return fixed_width_be_to_u64(blob, group_.p()) % group_.p();
}

} // namespace group_actions
