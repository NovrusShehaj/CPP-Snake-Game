// Snake game entry point. Consumes the GameEngine library (see CMakeLists.txt
// and docs/ENGINE.md). Optional --frames N runs N rendered frames and exits,
// which is how CI and headless checks exercise the game.
#include "snake/EngineGame.h"

#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char **argv) {
  std::uint64_t seed = 0x5DEECE66Dull;
  int frameLimit = 0;

  for (int i = 1; i < argc; ++i) {
    const std::string argument = argv[i];
    if (argument == "--frames" && i + 1 < argc) {
      frameLimit = std::atoi(argv[++i]);
    } else if (argument.rfind("--seed=", 0) == 0) {
      seed = std::strtoull(argument.c_str() + 7, nullptr, 10);
    } else {
      std::cerr << "Usage: snake [--frames N] [--seed=N]\n";
      return 1;
    }
  }

  try {
    snake::EngineGame game(seed);
    game.SetFrameLimitForTesting(frameLimit);
    game.Run();
    return 0;
  } catch (const std::exception &error) {
    std::cerr << "Snake: " << error.what() << '\n';
    return 1;
  }
}