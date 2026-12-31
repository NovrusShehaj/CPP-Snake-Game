// Headless unit tests for the simulation model, game-session rules, and CLI
// parser (no engine, no window, no GL). The logic is deterministic and
// engine-free precisely so it can be tested this way. Build with CMake
// (option SNAKE_BUILD_TESTS) and run; prints every failing check and exits
// non-zero if any check fails.

#include "snake/Cli.h"
#include "snake/Food.h"
#include "snake/GameSession.h"
#include "snake/Rng.h"
#include "snake/Snake.h"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

using namespace snake;

namespace {

int gFailures = 0;
int gChecks = 0;

void Check(bool condition, const std::string &name) {
  ++gChecks;
  if (!condition) {
    ++gFailures;
    std::printf("FAIL: %s\n", name.c_str());
  }
}

// --- Rng --------------------------------------------------------------------

void TestRngInRange() {
  Rng rng(12345);
  const int failuresBefore = gFailures;
  for (int i = 0; i < 10000; ++i) {
    const std::uint32_t value = rng.Next(40);
    Check(value < 40, "Rng.Next in [0, bound)");
    if (gFailures != failuresBefore) {
      return; // one failure is enough to stop this loop
    }
  }
}

void TestRngDeterministic() {
  Rng a(777);
  Rng b(777);
  Rng c(778);
  bool same = true;
  bool different = false;
  for (int i = 0; i < 100; ++i) {
    const std::uint32_t va = a.Next(1200);
    const std::uint32_t vb = b.Next(1200);
    const std::uint32_t vc = c.Next(1200);
    same = same && (va == vb);
    different = different || (va != vc);
  }
  Check(same, "Rng: same seed produces the same sequence");
  Check(different, "Rng: different seeds diverge");
}

// --- Snake ------------------------------------------------------------------

void TestSnakeReset() {
  Snake snake;
  snake.Reset();
  Check(snake.Body().size() == static_cast<std::size_t>(Snake::kStartLength),
        "Snake.Reset: starts with kStartLength segments");
  Check(snake.Head() == Cell{kBoardCellsX / 2, kBoardCellsY / 2},
        "Snake.Reset: head starts at board centre");
  Check(snake.Body()[1] == Cell{kBoardCellsX / 2 - 1, kBoardCellsY / 2},
        "Snake.Reset: body trails to the left");
}

void TestSnakeMove() {
  Snake snake;
  snake.Reset();
  const Cell before = snake.Head();
  snake.Move();
  Check(snake.Head() == Cell{before.x + 1, before.y}, "Snake.Move: head advances right");
  Check(snake.Body().size() == static_cast<std::size_t>(Snake::kStartLength),
        "Snake.Move: length unchanged without Grow");
}

void TestSnakeMoveWrap() {
  Snake snake;
  snake.Reset();
  for (int i = 0; i < kBoardCellsX / 2 - 1; ++i) {
    snake.Move(true); // 19 moves: head reaches the right edge (x = 39)
  }
  Check(snake.Head() == Cell{kBoardCellsX - 1, kBoardCellsY / 2},
        "Snake.Move(wrap): reaches right edge");
  snake.Move(true);
  Check(snake.Head() == Cell{0, kBoardCellsY / 2}, "Snake.Move(wrap): wraps to left edge");
}

void TestSnakeGrow() {
  Snake snake;
  snake.Reset();
  snake.Grow();
  const std::size_t length = snake.Body().size();
  Check(length == static_cast<std::size_t>(Snake::kStartLength) + 1, "Snake.Grow: adds one");
  Check(snake.Body().back() == snake.Body()[length - 2],
        "Snake.Grow: new segment duplicates the old tail cell");
}

void TestSnakeQueueRejectsReversal() {
  Snake snake;
  snake.Reset(); // moving Right
  Check(!snake.QueueDirection(Direction::Right), "Queue: duplicate current direction rejected");
  Check(!snake.QueueDirection(Direction::Left), "Queue: 180-degree reversal rejected");
  Check(snake.QueueDirection(Direction::Up), "Queue: perpendicular turn accepted");
  Check(!snake.QueueDirection(Direction::Up), "Queue: duplicate of buffered turn rejected");
  Check(!snake.QueueDirection(Direction::Down), "Queue: reversal of buffered turn rejected");
}

void TestSnakeQueueAppliesInOrder() {
  Snake snake;
  snake.Reset(); // Right
  Check(snake.QueueDirection(Direction::Up), "Queue: first turn accepted");
  Check(snake.QueueDirection(Direction::Left), "Queue: second turn accepted");
  Check(snake.QueueDirection(Direction::Down), "Queue: third turn accepted");
  Check(!snake.QueueDirection(Direction::Right), "Queue: queue cap (3) enforced");

  snake.ApplyQueuedDirection(); // consumes Up; Left and Down remain queued
  Check(snake.QueueDirection(Direction::Right), "Queue: room frees after applying");

  snake.Move(); // Up
  Check(snake.Head() == Cell{kBoardCellsX / 2, kBoardCellsY / 2 - 1},
        "ApplyQueuedDirection: buffered Up applied on next Move");
}

void TestSnakeCollisionWithSelf() {
  Snake snake;
  snake.Reset();
  Check(!snake.CollidedWithSelf(), "CollidedWithSelf: fresh snake is clear");

  // A 3-segment snake cannot hit itself in a 1-cell square loop because the
  // tail always vacates the target cell first. Length 5 keeps a body segment
  // on the cell the head loops back into.
  snake.Grow();
  snake.Grow();

  // Build a loop: right, up, left, down lands back on a still-occupied cell.
  snake.QueueDirection(Direction::Up);
  snake.ApplyQueuedDirection();
  snake.Move();
  snake.QueueDirection(Direction::Left);
  snake.ApplyQueuedDirection();
  snake.Move();
  snake.QueueDirection(Direction::Down);
  snake.ApplyQueuedDirection();
  snake.Move(); // head lands on the old body cell
  Check(snake.CollidedWithSelf(), "CollidedWithSelf: loop into own body detected");
}

void TestSnakeOccupies() {
  Snake snake;
  snake.Reset();
  Check(snake.Occupies(snake.Head()), "Occupies: head cell occupied");
  Check(snake.Occupies(Cell{kBoardCellsX / 2 - 1, kBoardCellsY / 2}),
        "Occupies: body cell occupied");
  Check(!snake.Occupies(Cell{0, 0}), "Occupies: free cell not occupied");
}

// --- Food -------------------------------------------------------------------

bool FoodNotOnBody(const Snake &snake, Rng &rng) {
  Food food;
  if (!food.Respawn(snake, rng)) {
    return false;
  }
  return !snake.Occupies(food.Position());
}

void TestFoodNeverOnSnake() {
  Snake snake;
  snake.Reset();
  Rng rng(20261222);
  const int failuresBefore = gFailures;
  for (int i = 0; i < 500; ++i) {
    Check(FoodNotOnBody(snake, rng), "Food.Respawn: never on the snake body");
    if (gFailures != failuresBefore) {
      return;
    }
  }
}

void TestFoodAvoidsGrowingSnake() {
  // Move between grows so the snake has 203 distinct occupied cells rather
  // than repeated copies of the tail cell; Respawn must still find a free cell.
  Snake snake;
  snake.Reset();
  for (int i = 0; i < 200; ++i) {
    snake.Grow();
    snake.Move();
  }
  Check(snake.Body().size() == static_cast<std::size_t>(Snake::kStartLength) + 200,
        "Food.Respawn setup: snake grew to 203 segments");
  Rng rng(99);
  Food food;
  Check(food.Respawn(snake, rng), "Food.Respawn: succeeds with a 203-segment snake");
  Check(!snake.Occupies(food.Position()), "Food.Respawn: position is free");
}

void TestFoodFullBoardReturnsFalse() {
  Snake snake;
  snake.Reset();
  while (snake.Body().size() <
         static_cast<std::size_t>(kBoardCellsX * kBoardCellsY)) {
    snake.Grow();
  }
  Rng rng(7);
  Food food;
  Check(!food.Respawn(snake, rng), "Food.Respawn: fails when the board is full");
  Check(!food.HasFood(), "Food.Respawn: HasFood stays false on failure");
}

// --- GameSession (rules) ----------------------------------------------------

class FakeHighScoreStore final : public HighScoreStore {
public:
  explicit FakeHighScoreStore(std::int64_t initial = 0) : m_Stored(initial) {}

  std::int64_t Load() override {
    ++loads;
    return m_Stored;
  }

  void Save(int highScore) override {
    saves.push_back(highScore);
    m_Stored = highScore;
  }

  std::vector<int> saves;
  int loads = 0;

private:
  std::int64_t m_Stored;
};

void Advance(GameSession &session, int ticks) {
  for (int i = 0; i < ticks; ++i) {
    session.Tick();
  }
}

void TestSessionInitialState() {
  FakeHighScoreStore store(7);
  GameSession session(3763, store);
  Check(session.Phase() == GamePhase::Title, "Session: starts on Title");
  Check(session.Score() == 0, "Session: starts with score 0");
  Check(session.HighScore() == 7, "Session: high score loaded from store");
  Check(session.Seed() == 3763, "Session: seed stored");
  Check(!session.WrapWalls(), "Session: wrap mode off by default");
  Check(session.SnakeState().Body().size() == static_cast<std::size_t>(Snake::kStartLength),
        "Session: snake starts at kStartLength");
  Check(session.FoodState().HasFood(), "Session: title screen has food");
  Check(session.MoveIntervalTicks() == kBaseTicksPerCellMove,
        "Session: score 0 uses base move interval");
  Check(store.loads == 1, "Session: store loaded once at construction");
}

void TestSessionHighScoreClamp() {
  FakeHighScoreStore negative(-42);
  GameSession low(1, negative);
  Check(low.HighScore() == 0, "Session: negative stored high score clamps to 0");

  FakeHighScoreStore huge(9999999999999LL);
  GameSession high(1, huge);
  Check(high.HighScore() == std::numeric_limits<int>::max(),
        "Session: huge stored high score clamps to int max");
}

void TestSessionPauseResumeAndFocus() {
  FakeHighScoreStore store(0);
  GameSession session(0x5DEECE66Dull, store);
  Check(!session.QueueDirection(Direction::Up), "Session: direction ignored on Title");
  session.OnFocusLost();
  Check(session.Phase() == GamePhase::Title, "Session: focus loss on Title is a no-op");

  session.StartNewRun();
  Check(session.Phase() == GamePhase::Playing, "Session: StartNewRun enters Playing");
  Check(session.QueueDirection(Direction::Left) == false,
        "Session: reversal ignored while Playing");
  Check(session.QueueDirection(Direction::Up), "Session: perpendicular turn accepted");

  Advance(session, kBaseTicksPerCellMove - 1);
  Check(session.SnakeState().Head() == Cell{kBoardCellsX / 2, kBoardCellsY / 2},
        "Session: move waits for full interval");
  session.Pause();
  Check(session.Phase() == GamePhase::Paused, "Session: Pause enters Paused");
  const int pausedTicks = session.TickCounter();
  Advance(session, 12);
  Check(session.SnakeState().Head() == Cell{kBoardCellsX / 2, kBoardCellsY / 2},
        "Session: paused ticks do not move snake");
  Check(session.TickCounter() == pausedTicks, "Session: paused ticks do not advance counter");
  Check(!session.QueueDirection(Direction::Down), "Session: direction ignored while Paused");

  session.Resume();
  Check(session.Phase() == GamePhase::Playing, "Session: Resume returns to Playing");
  session.Tick();
  // The sixth tick completes across the pause and applies the buffered Up turn.
  Check(session.SnakeState().Head() == Cell{kBoardCellsX / 2, kBoardCellsY / 2 - 1},
        "Session: tick progress preserved across pause and buffered turn applies");
  session.OnFocusLost();
  Check(session.Phase() == GamePhase::Paused, "Session: focus loss auto-pauses Playing");
  session.OnFocusLost();
  Check(session.Phase() == GamePhase::Paused, "Session: focus loss keeps Paused");
  session.Resume();
  session.QueueDirection(Direction::Up);
  Check(session.Phase() == GamePhase::Playing, "Session: resumed and playing");
}

void TestSessionScoringAndSaves() {
  FakeHighScoreStore store(0);
  GameSession session(3763, store);
  const Cell head = session.SnakeState().Head();
  const Cell food = session.FoodState().Position();
  Check(food == Cell{24, 15}, "Session setup: seed 3763 places food directly ahead");
  session.StartNewRun();
  Check(session.FoodState().Position() == food, "Session: restart reseeds the RNG");

  const int ticksToFood = (food.x - head.x) * kBaseTicksPerCellMove;
  Advance(session, ticksToFood - 1);
  Check(session.Score() == 0, "Session: no score before reaching food");
  Check(store.saves.empty(), "Session: store untouched before first point");

  const TickEvents events = session.Tick();
  Check(events.ate, "Session: eating emits ate event");
  Check(!events.gameOver && !events.won, "Session: eating emits no end event");
  Check(session.Score() == 1, "Session: eating increments score");
  Check(session.HighScore() == 1, "Session: new best updates high score");
  Check(session.SnakeState().Body().size() ==
            static_cast<std::size_t>(Snake::kStartLength) + 1,
        "Session: eating grows snake");
  Check(store.saves.size() == 1 && store.saves[0] == 1,
        "Session: new high score saved immediately");
  Check(session.FoodState().HasFood(), "Session: new food spawned after eating");

  session.SaveHighScore();
  Check(store.saves.size() == 2 && store.saves[1] == 1,
        "Session: explicit high-score save writes current best");

  session.StartNewRun();
  Check(session.Score() == 0, "Session: restart resets score");
  Check(session.HighScore() == 1, "Session: restart keeps high score");
  Check(session.SnakeState().Body().size() == static_cast<std::size_t>(Snake::kStartLength),
        "Session: restart resets snake length");

  // Beating an existing record is what triggers a save; lower scores do not.
  FakeHighScoreStore record(5);
  GameSession ahead(3763, record);
  ahead.StartNewRun();
  Advance(ahead, ticksToFood);
  Check(ahead.Score() == 1 && ahead.HighScore() == 5, "Session: score below best keeps record");
  Check(record.saves.empty(), "Session: no save unless the best improves");
}

void TestSessionWallDeathAndRestart() {
  FakeHighScoreStore store(0);
  GameSession session(0x5DEECE66Dull, store); // food at (31, 9), off the start row
  session.StartNewRun();
  Advance(session, (kBoardCellsX / 2 - 1) * kBaseTicksPerCellMove); // 19 moves to x = 39
  Check(session.Phase() == GamePhase::Playing, "Session: alive at the right edge");
  Check(session.SnakeState().Head() == Cell{kBoardCellsX - 1, kBoardCellsY / 2},
        "Session: head reaches last column before wall");

  TickEvents events;
  for (int i = 0; i < kBaseTicksPerCellMove; ++i) {
    events = session.Tick();
  }
  Check(events.gameOver, "Session: wall collision emits gameOver event");
  Check(!events.ate && !events.won, "Session: wall death emits no eat/win event");
  Check(session.Phase() == GamePhase::GameOver, "Session: wall collision sets GameOver");

  session.StartNewRun();
  Check(session.Phase() == GamePhase::Playing, "Session: restart from GameOver enters Playing");
  Check(session.Score() == 0, "Session: restart clears score after death");
  Check(session.SnakeState().Head() == Cell{kBoardCellsX / 2, kBoardCellsY / 2},
        "Session: restart re-centres snake");
}

void TestSessionWrapMode() {
  FakeHighScoreStore store(0);
  GameSession session(0x5DEECE66Dull, store, true);
  Check(session.WrapWalls(), "Session: wrap mode flag stored");
  session.StartNewRun();
  Advance(session, (kBoardCellsX / 2) * kBaseTicksPerCellMove); // 20 moves right
  Check(session.Phase() == GamePhase::Playing, "Session: wrap mode survives crossing edge");
  Check(session.SnakeState().Head() == Cell{0, kBoardCellsY / 2},
        "Session: wrap mode wraps head to opposite edge");
}

void TestSessionToggleWrapWalls() {
  FakeHighScoreStore store(0);
  GameSession session(0x5DEECE66Dull, store);
  Check(!session.WrapWalls(), "Session: wrap starts off");

  session.ToggleWrapWalls();
  Check(session.WrapWalls(), "Session: toggle on Title enables wrap");
  session.ToggleWrapWalls();
  Check(!session.WrapWalls(), "Session: toggle again disables wrap");

  // Between runs (game over) the toggle still works. Force the death with a
  // fresh non-wrapping session so the run actually ends at the wall.
  FakeHighScoreStore store2(0);
  GameSession dying(0x5DEECE66Dull, store2);
  dying.StartNewRun();
  Advance(dying, (kBoardCellsX / 2 - 1) * kBaseTicksPerCellMove);
  for (int i = 0; i < kBaseTicksPerCellMove; ++i) {
    dying.Tick(); // wall death at x = 39 -> GameOver
  }
  Check(dying.Phase() == GamePhase::GameOver, "Session: wall death for toggle test");
  dying.ToggleWrapWalls();
  Check(dying.WrapWalls(), "Session: toggle on GameOver enables wrap");
  dying.ToggleWrapWalls();
  Check(!dying.WrapWalls(), "Session: toggle on GameOver keeps wrap off");

  // Mid-run the toggle is refused: the simulation must not change wall
  // behaviour under a live snake. Start this run from the title with wrap
  // ON (the previous block left the title session with wrap off).
  Check(!session.WrapWalls(), "Session: title wrap off before mid-run block");
  session.ToggleWrapWalls();
  Check(session.WrapWalls(), "Session: title wrap turned on before starting run");
  session.StartNewRun();
  Check(session.WrapWalls(), "Session: run starts with wrap on");
  session.Pause();
  session.ToggleWrapWalls();
  Check(session.WrapWalls(), "Session: toggle refused while paused");
  session.Resume();
  session.ToggleWrapWalls();
  Check(session.WrapWalls(), "Session: toggle refused while playing");
}

void TestSessionWinTransition() {
  FakeHighScoreStore store(0);
  int placements = 0;
  GameSession session(
      3763, store, false,
      [&placements](Food &food, const Snake &snake, Rng &rng) {
        ++placements; // 1: construction, 2: StartNewRun, 3: after eating -> full board
        if (placements == 3) {
          return false;
        }
        return food.Respawn(snake, rng);
      });
  session.StartNewRun();
  const int ticksToFood =
      (session.FoodState().Position().x - session.SnakeState().Head().x) * kBaseTicksPerCellMove;
  TickEvents events;
  for (int i = 0; i < ticksToFood; ++i) {
    events = session.Tick();
  }
  Check(events.ate, "Session: win tick still reports eating");
  Check(events.won, "Session: full board emits won event");
  Check(!events.gameOver, "Session: win does not emit gameOver event");
  Check(session.Phase() == GamePhase::Won, "Session: full board sets Won phase");
  Check(session.Score() == 1 && session.HighScore() == 1, "Session: win updates score/high score");
  Check(store.saves.size() == 1 && store.saves[0] == 1,
        "Session: win saves new high score immediately");

  session.StartNewRun();
  Check(session.Phase() == GamePhase::Playing, "Session: restart from Won enters Playing");
  Check(session.Score() == 0, "Session: restart from Won resets score");
  Check(session.HighScore() == 1, "Session: restart from Won keeps high score");
  Check(session.FoodState().HasFood(), "Session: restart from Won places food");
}

void TestSessionWinHookAndSpeedRamp() {
  FakeHighScoreStore store(0);
  GameSession session(1, store);
#if defined(SNAKE_TEST_HOOKS)
  session.ShowWinForTesting();
  Check(session.Phase() == GamePhase::Won, "Session: ShowWinForTesting enters Won");
#endif

  Check(MoveIntervalTicksForScore(0) == 6, "Speed ramp: score 0 -> 6 ticks/cell");
  Check(MoveIntervalTicksForScore(4) == 6, "Speed ramp: score 4 -> 6 ticks/cell");
  Check(MoveIntervalTicksForScore(5) == 5, "Speed ramp: score 5 -> 5 ticks/cell");
  Check(MoveIntervalTicksForScore(10) == 4, "Speed ramp: score 10 -> 4 ticks/cell");
  Check(MoveIntervalTicksForScore(15) == 3, "Speed ramp: score 15 -> 3 ticks/cell");
  Check(MoveIntervalTicksForScore(9999) == kMinTicksPerCellMove,
        "Speed ramp: interval floors at kMinTicksPerCellMove");
  Check(MoveIntervalTicksForScore(-5) == 6, "Speed ramp: negative score clamps to base");
}

// --- CLI --------------------------------------------------------------------

void TestCliDefaults() {
  const char *argv[] = {"snake"};
  Options options;
  std::string error;
  Check(ParseCommandLine(1, argv, options, error) == ParseStatus::Ok,
        "Cli: no arguments is Ok");
  Check(options.seed == 0x5DEECE66Dull, "Cli: default seed preserved");
  Check(options.frameLimit == 0, "Cli: default frame limit is 0");
  Check(!options.wrapWalls, "Cli: wrap mode off by default");
  Check(!options.testWin, "Cli: test-win off by default");
  Check(error.empty(), "Cli: no error text on success");
}

void TestCliParsesOptions() {
  const char *argv[] = {"snake", "--frames", "60", "--seed=42", "--wrap", "--test-win"};
  Options options;
  std::string error;
  Check(ParseCommandLine(6, argv, options, error) == ParseStatus::Ok,
        "Cli: parses all supported options");
  Check(options.frameLimit == 60, "Cli: --frames value parsed");
  Check(options.seed == 42, "Cli: --seed value parsed");
  Check(options.wrapWalls, "Cli: --wrap sets wrap mode");
  Check(options.testWin, "Cli: --test-win sets test-win flag");
  Check(error.empty(), "Cli: no error text after valid options");
}

void TestCliHelp() {
  Options options;
  std::string error;
  const char *argvLong[] = {"snake", "--help"};
  Check(ParseCommandLine(2, argvLong, options, error) == ParseStatus::Help,
        "Cli: --help returns Help");
  const char *argvShort[] = {"snake", "-h"};
  Check(ParseCommandLine(2, argvShort, options, error) == ParseStatus::Help,
        "Cli: -h returns Help");
  Check(std::string(UsageText()).find("--test-win") != std::string::npos,
        "Cli: test build advertises its win hook");
}

void TestCliRejectsBadInput() {
  Options options;
  std::string error;

  const char *unknown[] = {"snake", "--bogus"};
  Check(ParseCommandLine(2, unknown, options, error) == ParseStatus::Error,
        "Cli: unknown argument rejected");
  Check(!error.empty(), "Cli: unknown argument reports error text");

  const char *missingFrames[] = {"snake", "--frames"};
  Check(ParseCommandLine(2, missingFrames, options, error) == ParseStatus::Error,
        "Cli: missing --frames value rejected");

  const char *badFrames[] = {"snake", "--frames", "abc"};
  Check(ParseCommandLine(3, badFrames, options, error) == ParseStatus::Error,
        "Cli: non-numeric --frames rejected");

  const char *negativeFrames[] = {"snake", "--frames", "-5"};
  Check(ParseCommandLine(3, negativeFrames, options, error) == ParseStatus::Error,
        "Cli: negative --frames rejected");

  const char *badSeed[] = {"snake", "--seed=abc"};
  Check(ParseCommandLine(2, badSeed, options, error) == ParseStatus::Error,
        "Cli: non-numeric --seed rejected");

  const char *emptySeed[] = {"snake", "--seed="};
  Check(ParseCommandLine(2, emptySeed, options, error) == ParseStatus::Error,
        "Cli: empty --seed rejected");

  const char *overflowSeed[] = {"snake", "--seed=18446744073709551616"};
  Check(ParseCommandLine(2, overflowSeed, options, error) == ParseStatus::Error,
        "Cli: overflowing --seed rejected");
}

// --- Board integrity ----------------------------------------------------------

void TestBoardConstants() {
  Check(kBoardWidth == kBoardCellsX * kCellSize, "Board: width = cellsX * cellSize");
  Check(kBoardHeight == kBoardCellsY * kCellSize, "Board: height = cellsY * cellSize");
  Check(Cell{0, 0}.InsideBoard(), "Cell: origin is inside the board");
  Check(Cell{kBoardCellsX - 1, kBoardCellsY - 1}.InsideBoard(), "Cell: last cell inside board");
  Check(!Cell{kBoardCellsX, 0}.InsideBoard(), "Cell: one past the edge is outside");
  Check(!Cell{0, -1}.InsideBoard(), "Cell: negative y is outside");
}

} // namespace

int main() {
  TestRngInRange();
  TestRngDeterministic();
  TestSnakeReset();
  TestSnakeMove();
  TestSnakeMoveWrap();
  TestSnakeGrow();
  TestSnakeQueueRejectsReversal();
  TestSnakeQueueAppliesInOrder();
  TestSnakeCollisionWithSelf();
  TestSnakeOccupies();
  TestFoodNeverOnSnake();
  TestFoodAvoidsGrowingSnake();
  TestFoodFullBoardReturnsFalse();
  TestSessionInitialState();
  TestSessionHighScoreClamp();
  TestSessionPauseResumeAndFocus();
  TestSessionScoringAndSaves();
  TestSessionWallDeathAndRestart();
  TestSessionWrapMode();
  TestSessionToggleWrapWalls();
  TestSessionWinTransition();
  TestSessionWinHookAndSpeedRamp();
  TestCliDefaults();
  TestCliParsesOptions();
  TestCliHelp();
  TestCliRejectsBadInput();
  TestBoardConstants();

  if (gFailures == 0) {
    std::printf("snake-tests: all %d checks passed\n", gChecks);
    return 0;
  }
  std::printf("snake-tests: %d of %d checks FAILED\n", gFailures, gChecks);
  return 1;
}
