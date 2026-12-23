// Grid-based snake simulation. See Snake.h for the contract.

#include "snake/Snake.h"

namespace snake {

Cell CellOf(Direction direction) {
  switch (direction) {
  case Direction::Up:
    return {0, -1};
  case Direction::Down:
    return {0, 1};
  case Direction::Left:
    return {-1, 0};
  case Direction::Right:
    return {1, 0};
  }
  return {0, 0};
}

Direction Opposite(Direction direction) {
  switch (direction) {
  case Direction::Up:
    return Direction::Down;
  case Direction::Down:
    return Direction::Up;
  case Direction::Left:
    return Direction::Right;
  case Direction::Right:
    return Direction::Left;
  }
  return direction;
}

void Snake::Reset() {
  mBody.clear();
  mPending.clear();
  mDirection = Direction::Right;
  // Start at the middle of the board, head to the right, body trailing left.
  const int startX = kBoardCellsX / 2;
  const int startY = kBoardCellsY / 2;
  for (int i = 0; i < kStartLength; ++i) {
    mBody.push_back(Cell{startX - i, startY});
  }
}

bool Snake::QueueDirection(Direction direction) {
  if (mPending.size() >= static_cast<std::size_t>(kMaxQueue)) {
    return false;
  }
  // Compare against the last buffered turn, or the current direction when
  // the queue is empty, so a 180-degree reversal can never be queued even
  // across two buffered turns in the same frame.
  const Direction reference =
      mPending.empty() ? mDirection : mPending.back();
  if (direction == reference || direction == Opposite(reference)) {
    return false;
  }
  mPending.push_back(direction);
  return true;
}

void Snake::ApplyQueuedDirection() {
  if (!mPending.empty()) {
    mDirection = mPending.front();
    mPending.pop_front();
  }
}

void Snake::Move(bool wrap) {
  const Cell head = mBody.front();
  const Cell step = CellOf(mDirection);
  Cell next{head.x + step.x, head.y + step.y};
  if (wrap) {
    if (next.x < 0) {
      next.x = kBoardCellsX - 1;
    } else if (next.x >= kBoardCellsX) {
      next.x = 0;
    }
    if (next.y < 0) {
      next.y = kBoardCellsY - 1;
    } else if (next.y >= kBoardCellsY) {
      next.y = 0;
    }
  }
  mBody.push_front(next);
  mBody.pop_back();
}

void Snake::Grow() {
  // Grow happens after Move, so the tail has already vacated its cell; the
  // new segment goes where the tail was.
  mBody.push_back(mBody.back());
}

bool Snake::Occupies(const Cell &cell) const {
  for (const Cell &segment : mBody) {
    if (segment == cell) {
      return true;
    }
  }
  return false;
}

bool Snake::CollidedWithSelf() const {
  const Cell head = mBody.front();
  for (std::size_t i = 1; i < mBody.size(); ++i) {
    if (mBody[i] == head) {
      return true;
    }
  }
  return false;
}

} // namespace snake