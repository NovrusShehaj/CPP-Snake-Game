// Food placement: a cell never occupied by the snake, chosen with a seeded
// RNG. The classic SFML version could respawn food inside the snake body.
#ifndef SNAKE_FOOD_H
#define SNAKE_FOOD_H

#include "snake/Grid.h"
#include "snake/Rng.h"
#include "snake/Snake.h"

namespace snake {

class Food {
public:
  // Place food on a random free cell. Returns false only when the board is
  // completely full (the snake fills every cell: a win).
  bool Respawn(const Snake &snake, Rng &rng) {
    mHasFood = PickFreeCell(snake, rng);
    return mHasFood;
  }

  bool HasFood() const { return mHasFood; }
  const Cell &Position() const { return mPosition; }

private:
  bool PickFreeCell(const Snake &snake, Rng &rng) {
    const auto &body = snake.Body();
    if (static_cast<int>(body.size()) >= kBoardCellsX * kBoardCellsY) {
      return false;
    }

    // Rejection sampling: with a short snake the free cells dominate the
    // board, so a few random draws essentially always land on a free cell.
    for (int attempt = 0; attempt < 256; ++attempt) {
      Cell candidate{static_cast<int>(rng.Next(static_cast<std::uint32_t>(kBoardCellsX))),
                     static_cast<int>(rng.Next(static_cast<std::uint32_t>(kBoardCellsY)))};
      if (!snake.Occupies(candidate)) {
        mPosition = candidate;
        return true;
      }
    }

    // Deterministic fallback: the first free cell in scan order.
    for (int y = 0; y < kBoardCellsY; ++y) {
      for (int x = 0; x < kBoardCellsX; ++x) {
        Cell candidate{x, y};
        if (!snake.Occupies(candidate)) {
          mPosition = candidate;
          return true;
        }
      }
    }
    return false;
  }

  Cell mPosition{};
  bool mHasFood = false;
};

} // namespace snake

#endif // SNAKE_FOOD_H