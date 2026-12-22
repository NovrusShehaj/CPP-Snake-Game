// Headless unit tests for the pure simulation model (no engine, no window,
// no GL). These are the tests the SFML version never had: the game logic is
// deterministic and engine-free precisely so it can be tested this way.
// Build with CMake (option SNAKE_BUILD_TESTS) and run; exits non-zero on
// the first failure with the test name.

#include "snake/Food.h"
#include "snake/Rng.h"
#include "snake/Snake.h"

#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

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
  for (int i = 0; i < 10000; ++i) {
    const std::uint32_t value = rng.Next(40);
    Check(value < 40, "Rng.Next in [0, bound)");
    if (gFailures != 0) {
      return; // one failure is enough to stop the loop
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
  Check(!snake.QueueDirection(Direction::Left), "Queue: 180-degree reversal rejected");
  Check(snake.QueueDirection(Direction::Up), "Queue: perpendicular turn accepted");
  Check(!snake.QueueDirection(Direction::Down), "Queue: reversal of buffered turn rejected");
}

void TestSnakeQueueAppliesInOrder() {
  Snake snake;
  snake.Reset(); // Right
  Check(snake.QueueDirection(Direction::Up), "Queue: first turn accepted");
  Check(snake.QueueDirection(Direction::Left), "Queue: second turn accepted");
  Check(!snake.QueueDirection(Direction::Right), "Queue: third reversal against buffer rejected");
  Check(!snake.QueueDirection(Direction::Down), "Queue: queue cap (3) enforced");

  snake.ApplyQueuedDirection();
  Check(snake.QueueDirection(Direction::Down), "Queue: room frees after applying");

  snake.Move(); // Up
  Check(snake.Head() == Cell{kBoardCellsX / 2, kBoardCellsY / 2 - 1},
        "ApplyQueuedDirection: buffered Up applied on next Move");
}

void TestSnakeCollisionWithSelf() {
  Snake snake;
  snake.Reset();
  Check(!snake.CollidedWithSelf(), "CollidedWithSelf: fresh snake is clear");

  // Build a loop: right, up, left, down lands back on the second segment.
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
  for (int i = 0; i < 500; ++i) {
    Check(FoodNotOnBody(snake, rng), "Food.Respawn: never on the snake body");
    if (gFailures != 0) {
      return;
    }
  }
}

void TestFoodAvoidsGrowingSnake() {
  // A long snake covering most of a row must still find free cells.
  Snake snake;
  snake.Reset();
  for (int i = 0; i < 200; ++i) {
    snake.Grow();
  }
  Rng rng(99);
  Food food;
  Check(food.Respawn(snake, rng), "Food.Respawn: succeeds with a 203-segment snake");
  Check(!snake.Occupies(food.Position()), "Food.Respawn: position is free");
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
  TestSnakeGrow();
  TestSnakeQueueRejectsReversal();
  TestSnakeQueueAppliesInOrder();
  TestSnakeCollisionWithSelf();
  TestSnakeOccupies();
  TestFoodNeverOnSnake();
  TestFoodAvoidsGrowingSnake();
  TestBoardConstants();

  if (gFailures == 0) {
    std::printf("snake-tests: all %d checks passed\n", gChecks);
    return 0;
  }
  std::printf("snake-tests: %d of %d checks FAILED\n", gFailures, gChecks);
  return 1;
}