// Seeded RNG for food placement. Deterministic: the same seed replays the
// same food sequence, which makes runs reproducible and testable. The classic
// SFML version used unseeded std::rand(), so every run got the same food.
#ifndef SNAKE_RNG_H
#define SNAKE_RNG_H

#include <cstdint>

namespace snake {

class Rng {
public:
  explicit Rng(std::uint64_t seed) : mState(seed ? seed : 0x9E3779B97F4A7C15ull) {}

  // Uniform integer in [0, bound). bound must be > 0.
  // Lemire's bounded multiply-shift with rejection: unbiased, no modulo bias.
  std::uint32_t Next(std::uint32_t bound) {
    // (0 - bound) as unsigned two's complement, avoiding C4146 on MSVC.
    const std::uint32_t threshold =
        static_cast<std::uint32_t>(static_cast<std::int32_t>(0u - bound)) % bound;
    while (true) {
      const std::uint64_t product = static_cast<std::uint64_t>(NextRaw()) * bound;
      const std::uint32_t low = static_cast<std::uint32_t>(product);
      if (low >= threshold) {
        return static_cast<std::uint32_t>(product >> 32);
      }
    }
  }

  // SplitMix64: fast, well-distributed, good enough for food placement.
  std::uint32_t NextRaw() {
    std::uint64_t z = (mState += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return static_cast<std::uint32_t>((z ^ (z >> 31)) >> 32);
  }

private:
  std::uint64_t mState;
};

} // namespace snake

#endif // SNAKE_RNG_H