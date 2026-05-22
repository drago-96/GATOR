#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>
#include <pybind11/pybind11.h>

namespace py = pybind11;

namespace pprf {

static constexpr size_t OUT_LEN = 16;

using Seed   = std::array<std::uint8_t, OUT_LEN>;
using Output = std::array<std::uint8_t, OUT_LEN>;
using Bytes = std::vector<std::uint8_t>;

struct NodeKey {
  std::uint64_t index = 0;
  std::uint8_t level = 0;
  Output key{};
};

struct DecodedPK {
  std::uint64_t n = 0;
  std::uint64_t punctured_index = 0;
  std::uint8_t tree_level = 0;
  std::vector<NodeKey> path_keys;
};

class PuncturedKey {
public:
  PuncturedKey() = default;
  explicit PuncturedKey(DecodedPK decoded);

  std::uint64_t n() const { return decoded_.n; }
  std::uint64_t punctured_index() const { return decoded_.punctured_index; }
  std::uint8_t tree_level() const { return decoded_.tree_level; }
  const std::vector<NodeKey>& path_keys() const { return decoded_.path_keys; }
  const DecodedPK& decoded() const { return decoded_; }

  Bytes serialize() const;
  static PuncturedKey deserialize(const Bytes& blob);

  std::optional<Output> partial_evaluate(std::uint64_t pos) const;
  std::optional<Output> eval(std::uint64_t pos) const { return partial_evaluate(pos); }

private:
  DecodedPK decoded_;
};


class PuncturablePRF {
public:
    PuncturablePRF();
    explicit PuncturablePRF(Seed seed_) : seed(seed_) {}

    static PuncturablePRF generate();
    static PuncturablePRF deserialize(const Bytes& blob);

    Bytes serialize() const;
    Output eval(std::uint64_t n, std::uint64_t pos) const;
    PuncturedKey puncture(std::uint64_t n, std::uint64_t punctured_index) const;
    PuncturedKey puncture_standard(std::uint64_t n, std::uint64_t punctured_index) const;
    PuncturedKey puncture_minimal_cover(std::uint64_t n, std::uint64_t punctured_index) const;

    Seed seed;
};

struct InvalidKeyBlob : public std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct OutOfRange : public std::runtime_error {
  using std::runtime_error::runtime_error;
};

Seed generate_seed();

Bytes serialize_seed(const Seed& seed);
Seed deserialize_seed(const Bytes& blob);

PuncturedKey puncture_key(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index);
PuncturedKey puncture_key_standard(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index);
PuncturedKey puncture_key_minimal_cover(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index);

Bytes puncture(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index);
Bytes puncture_standard(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index);
Bytes puncture_minimal_cover(const Seed& seed, std::uint64_t n, std::uint64_t punctured_index);

std::optional<Output> eval(const Bytes& pk, std::uint64_t pos);
std::optional<Output> eval(const PuncturedKey& pk, std::uint64_t pos);

// Evaluate the *full* PRF from the seed (no puncturing).
// Throws OutOfRange if pos not in [0, n-1].
pprf::Output eval_full(const pprf::Seed& seed, std::uint64_t n, std::uint64_t pos);


Seed seed_from_pybytes(const py::bytes& value);
py::bytes seed_to_pybytes(const Seed& seed);

Bytes bytes_from_pybytes(const py::bytes& value);
py::bytes bytes_to_pybytes(const pprf::Bytes& bytes);


} // namespace pprf
