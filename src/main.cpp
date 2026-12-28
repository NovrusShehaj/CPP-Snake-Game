// Snake game entry point. Consumes the GameEngine library (see CMakeLists.txt
// and docs/ENGINE.md). Optional --frames N runs N rendered frames and exits,
// which is how CI and headless checks exercise the game.
#include "snake/Cli.h"
#include "snake/EngineGame.h"

#include <exception>
#include <iostream>
#include <string>

int main(int argc, char **argv) {
  snake::Options options;
  std::string parseError;
  const snake::ParseStatus status =
      snake::ParseCommandLine(argc, argv, options, parseError);

  if (status == snake::ParseStatus::Help) {
    std::cout << snake::UsageText();
    return 0;
  }
  if (status == snake::ParseStatus::Error) {
    std::cerr << parseError << '\n' << snake::UsageText();
    return 1;
  }

  try {
    snake::EngineGame game(options.seed, options.wrapWalls);
    game.SetFrameLimitForTesting(options.frameLimit);
#if defined(SNAKE_TEST_HOOKS)
    if (options.testWin) {
      game.ShowWinOverlayForTesting();
    }
#endif
    game.Run();
    return 0;
  } catch (const std::exception &exception) {
    std::cerr << "Snake: " << exception.what() << '\n';
    return 1;
  }
}
