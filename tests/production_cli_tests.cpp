#include "snake/Cli.h"

#include <iostream>
#include <string>
#include <string_view>

#if defined(SNAKE_TEST_HOOKS)
#error This target must use the production parser.
#endif

int main() {
  snake::Options options;
  std::string error;
  const char *help[] = {"snake", "--help"};
  const char *hook[] = {"snake", "--test-win"};
  const char *valid[] = {"snake", "--frames", "60", "--seed=42", "--wrap"};

  if (snake::ParseCommandLine(2, help, options, error) != snake::ParseStatus::Help ||
      std::string_view(snake::UsageText()).find("--test-win") != std::string_view::npos) {
    std::cerr << "Production help advertises test-only win hook.\n";
    return 1;
  }
  if (snake::ParseCommandLine(2, hook, options, error) != snake::ParseStatus::Error ||
      error != "Unknown argument: --test-win") {
    std::cerr << "Production parser accepted test-only win hook.\n";
    return 1;
  }
  if (snake::ParseCommandLine(5, valid, options, error) != snake::ParseStatus::Ok ||
      options.frameLimit != 60 || options.seed != 42 || !options.wrapWalls || !error.empty()) {
    std::cerr << "Production parser rejected or changed public options.\n";
    return 1;
  }
  return 0;
}
