// Golden regression test for the native group actions (LESS, MEDS, ALTEQ, CSIDH,
// CSI-FiSh). It pins down their observable behaviour, e.g. across build refactorings.
//
//   golden_actions generate FILE  sample one base point per action, compute a digest
//                                 over a deterministic sequence of group and action
//                                 operations starting from it, and write FILE
//   golden_actions check FILE     recompute the digests from the base points stored in
//                                 FILE and compare (exit status 1 on any mismatch)
//
// Per action, the digest (SHA-256) covers: the base point; group elements derived
// from fixed seeds (element_from_16_bytes) and their products and inverses; a chain of
// forward actions; the reverse chain with act_inv, which must return to the base point;
// and act(g0*g1, x0) next to act(g0, act(g1, x0)). Everything starts from the
// *deserialized* base point, so both modes compute on identical inputs.

#include <array>
#include <cstdint>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <openssl/evp.h>

#include "ALTEQAction.hpp"
#include "CSIDHAction.hpp"
#include "CSIFiShAction.hpp"
#include "LESSAction.hpp"
#include "MEDSAction.hpp"

namespace {

using Bytes = std::vector<std::uint8_t>;

std::string to_hex(const Bytes& bytes) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(2 * bytes.size());
    for (std::uint8_t b : bytes) {
        out.push_back(digits[b >> 4]);
        out.push_back(digits[b & 15]);
    }
    return out;
}

Bytes from_hex(const std::string& hex) {
    Bytes out(hex.size() / 2);
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<std::uint8_t>(std::stoi(hex.substr(2 * i, 2), nullptr, 16));
    }
    return out;
}

class Recorder {
public:
    Recorder() : ctx_(EVP_MD_CTX_new()) { EVP_DigestInit_ex(ctx_, EVP_sha256(), nullptr); }
    ~Recorder() { EVP_MD_CTX_free(ctx_); }
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    void add(const Bytes& data) {
        const std::uint64_t n = data.size();
        EVP_DigestUpdate(ctx_, &n, sizeof n);
        EVP_DigestUpdate(ctx_, data.data(), data.size());
    }
    void flag(bool value) { add(Bytes{static_cast<std::uint8_t>(value)}); }
    std::string hex() {
        unsigned char md[EVP_MAX_MD_SIZE];
        unsigned int len = 0;
        EVP_DigestFinal_ex(ctx_, md, &len);
        return to_hex(Bytes(md, md + len));
    }

private:
    EVP_MD_CTX* ctx_;
};

// Deterministic 16-byte seeds (splitmix64).
std::array<std::uint8_t, 16> seed(std::uint64_t tag, std::uint64_t index) {
    std::uint64_t state = (tag << 32) ^ index ^ 0x9E3779B97F4A7C15ull;
    std::array<std::uint8_t, 16> out{};
    for (int half = 0; half < 2; ++half) {
        state += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        for (int i = 0; i < 8; ++i) out[8 * half + i] = static_cast<std::uint8_t>(z >> (8 * i));
    }
    return out;
}

struct Result {
    std::string digest;
    bool roundtrip;   // act_inv chain returns to the base point
    bool compatible;  // act(g0*g1, x0) == act(g0, act(g1, x0))
};

template <class Action>
Result run(const Action& action, const Bytes& base_blob, unsigned steps, std::uint64_t tag) {
    Recorder rec;
    const auto& group = action.group();
    const auto x0 = action.deserialize(base_blob);
    rec.add(action.serialize(x0));

    std::vector<typename Action::GroupElement> gs;
    for (unsigned i = 0; i < steps; ++i) {
        gs.push_back(group.element_from_16_bytes(seed(tag, i)));
        rec.add(group.serialize_group_element(gs.back()));
    }
    for (unsigned i = 0; i + 1 < steps; ++i) {
        rec.add(group.serialize_group_element(group.op(gs[i], gs[i + 1])));
        rec.add(group.serialize_group_element(group.inv(gs[i])));
    }

    auto x = x0;
    for (unsigned i = 0; i < steps; ++i) {
        x = action.act(gs[i], x);
        rec.add(action.serialize(x));
    }
    auto y = x;
    for (unsigned i = steps; i-- > 0;) {
        y = action.act_inv(gs[i], y);
        rec.add(action.serialize(y));
    }
    const bool roundtrip = action.serialize(y) == action.serialize(x0);
    rec.flag(roundtrip);

    const auto lhs = action.act(group.op(gs[0], gs[1]), x0);
    const auto rhs = action.act(gs[0], action.act(gs[1], x0));
    const bool compatible = action.serialize(lhs) == action.serialize(rhs);
    rec.flag(compatible);
    rec.add(action.serialize(lhs));
    return {rec.hex(), roundtrip, compatible};
}

struct Entry {
    std::function<Bytes()> sample_base;
    std::function<Result(const Bytes&)> compute;
};

template <class Action>
Entry make_entry(std::shared_ptr<Action> action, unsigned steps, std::uint64_t tag) {
    return {
        [action] { return action->serialize(action->basepoint()); },
        [action, steps, tag](const Bytes& blob) { return run(*action, blob, steps, tag); },
    };
}

std::map<std::string, Entry> entries() {
    using namespace group_actions;
    std::map<std::string, Entry> out;
    out["less"] = make_entry(std::make_shared<LESSAction>(std::make_shared<LESSGroup>()), 8, 1);
    out["meds"] = make_entry(std::make_shared<MEDSAction>(std::make_shared<MEDSGroup>()), 8, 2);
    out["alteq"] = make_entry(std::make_shared<ALTEQAction>(std::make_shared<ALTEQGroup>()), 8, 3);
    out["csidh"] = make_entry(std::make_shared<CSIDHAction>(), 3, 4);
    out["csifish"] = make_entry(std::make_shared<CSIFiShAction>(), 3, 5);
    return out;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3 || (std::string(argv[1]) != "generate" && std::string(argv[1]) != "check")) {
        std::cerr << "usage: " << argv[0] << " generate|check FILE\n";
        return 2;
    }
    const bool generate = std::string(argv[1]) == "generate";
    const std::string path = argv[2];
    auto table = entries();
    bool ok = true;

    if (generate) {
        std::ofstream out(path);
        out << "# Golden digests of the native group actions (tests/golden/golden_actions.cpp).\n"
            << "# Format: action digest base_point_hex\n";
        for (auto& [name, entry] : table) {
            const Bytes base = entry.sample_base();
            const Result r = entry.compute(base);
            ok = ok && r.roundtrip;
            std::cout << name << ": " << r.digest << " roundtrip=" << r.roundtrip
                      << " compatible=" << r.compatible << "\n";
            out << name << " " << r.digest << " " << to_hex(base) << "\n";
        }
        return ok ? 0 : 1;
    }

    std::ifstream in(path);
    if (!in) {
        std::cerr << "cannot read " << path << "\n";
        return 2;
    }
    std::string line;
    unsigned checked = 0;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream fields(line);
        std::string name, expected, base_hex;
        fields >> name >> expected >> base_hex;
        auto it = table.find(name);
        if (it == table.end()) {
            std::cerr << name << ": unknown action\n";
            ok = false;
            continue;
        }
        const Result r = it->second.compute(from_hex(base_hex));
        const bool match = r.digest == expected;
        ok = ok && match && r.roundtrip;
        ++checked;
        std::cout << name << ": " << (match ? "OK  " : "DIFF") << " " << r.digest
                  << " roundtrip=" << r.roundtrip << " compatible=" << r.compatible << "\n";
    }
    if (checked != table.size()) {
        std::cerr << "checked " << checked << " of " << table.size() << " actions\n";
        ok = false;
    }
    return ok ? 0 : 1;
}
