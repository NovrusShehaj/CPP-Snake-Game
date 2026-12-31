// Command-line parsing for the game entry point. Kept engine-free so it can
// be unit tested headlessly alongside the simulation model.
#ifndef SNAKE_CLI_H
#define SNAKE_CLI_H

#include <cstdint>
#include <string>

namespace snake {

struct Options {
  std::uint64_t seed = 0x5DEECE66Dull;
  int frameLimit = 0; // 0 = run until the player quits
  bool wrapWalls = false;
#if defined(SNAKE_TEST_HOOKS)
  bool testWin = false; // test targets only
#endif
};

enum class ParseStatus { Ok, Help, Error };

// Parses arguments (excluding argv[0]). Resets |options| on entry. Returns
// Help for -h/--help and Error with a human-readable message in |errorOut|.
ParseStatus ParseCommandLine(int argc, const char *const *argv, Options &options,
                             std::string &errorOut);

const char *UsageText();

} // namespace snake

#endif // SNAKE_CLI_H
