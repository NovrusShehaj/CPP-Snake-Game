// Grid-based snake model. Pure simulation: no engine, no graphics, no input.
// Cells are integers; rendering and collision live in the game layer.
#ifndef SNAKE_SNAKE_H
#define SNAKE_SNAKE_H

#include "snake/Grid.h"

#include <deque>

namespace snake {

enum class Direction { Up, Down, Left, Right };

Cell CellOf(Direction direction);
Direction Opposite(Direction direction);

class Snake {
public:
  static constexpr int kStartLength = 3;
  static constexpr int kMaxQueue = 3;

  void Reset();

  // Buffer a direction change. Reversals (180 degrees) and duplicate
  // directions are dropped, and at most kMaxQueue turns are queued so a fast
  // player cannot outrun the simulation. Returns false when rejected.
  bool QueueDirection(Direction direction);

  // Consume one queued turn (called once per simulation tick).
  void ApplyQueuedDirection();

  // Advance the head one cell in the current direction. With |wrap| the head
  // wraps across board edges to the opposite side instead of leaving the board.
  void Move(bool wrap = false);

  // Append a segment at the current tail cell (called after eating).
  void Grow();

  const Cell &Head() const { return mBody.front(); }
  const std::deque<Cell> &Body() const { return mBody; }
  bool Occupies(const Cell &cell) const;
  bool CollidedWithSelf() const;

private:
  std::deque<Cell> mBody;             // front is the head
  Direction mDirection = Direction::Right;
  std::deque<Direction> mPending;     // buffered turns
};

} // namespace snake

#endif // SNAKE_SNAKE_H