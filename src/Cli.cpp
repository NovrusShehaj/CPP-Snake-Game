#include "snake/Cli.h"

#include <charconv>
#include <string_view>
#include <system_error>

namespace snake {

namespace {

bool ParseUnsigned(std::string_view text, std::uint64_t &out) {
  if (text.empty()) {
    return false;
  }
  std::uint64_t value = 0;
  const char *const begin = text.data();
  const char *const end = begin + text.size();
  const std::from_chars_result result = std::from_chars(begin, end, value, 10);
  if (result.ec != std::errc() || result.ptr != end) {
    return false;
  }
  out = value;
  return true;
}

bool ParseNonNegativeInt(std::string_view text, int &out) {
  if (text.empty() || text.front() == '-') {
    return false;
  }
  int value = 0;
  const char *const begin = text.data();
  const char *const end = begin + text.size();
  const std::from_chars_result result = std::from_chars(begin, end, value, 10);
  if (result.ec != std::errc() || result.ptr != end || value < 0) {
    return false;
  }
  out = value;
  return true;
}

} // namespace

ParseStatus ParseCommandLine(int argc, const char *const *argv, Options &options,
                             std::string &errorOut) {
  options = Options{};
  errorOut.clear();

  for (int i = 1; i < argc; ++i) {
    const std::string_view argument = argv[i] ? std::string_view(argv[i]) : std::string_view();

    if (argument == "-h" || argument == "--help") {
      return ParseStatus::Help;
    }

    if (argument == "--wrap") {
      options.wrapWalls = true;
      continue;
    }

#if defined(SNAKE_TEST_HOOKS)
    if (argument == "--test-win") {
      options.testWin = true;
      continue;
    }
#endif

    if (argument == "--frames") {
      if (i + 1 >= argc || !argv[i + 1] ||
          !ParseNonNegativeInt(argv[++i], options.frameLimit)) {
        errorOut = "Option --frames requires a non-negative integer.";
        return ParseStatus::Error;
      }
      continue;
    }

    if (argument.rfind("--seed=", 0) == 0) {
      if (!ParseUnsigned(argument.substr(7), options.seed)) {
        errorOut = "Option --seed requires an unsigned 64-bit integer (--seed=N).";
        return ParseStatus::Error;
      }
      continue;
    }

    errorOut = "Unknown argument: " + std::string(argument);
    return ParseStatus::Error;
  }

  return ParseStatus::Ok;
}

const char *UsageText() {
  return "Usage: snake [--frames N] [--seed=N] [--wrap]"
#if defined(SNAKE_TEST_HOOKS)
         " [--test-win]"
#endif
         "\n"
         "  --frames N   render N frames then exit (0 = run until quit)\n"
         "  --seed=N     food RNG seed (unsigned 64-bit integer)\n"
         "  --wrap       wrap around board edges instead of ending at walls\n"
#if defined(SNAKE_TEST_HOOKS)
         "  --test-win   start on the win overlay (UI test hook)\n"
#endif
         "  -h, --help   show this help\n";
}

} // namespace snake
