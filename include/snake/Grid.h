// Snake.h equivalent for the engine port: board constants and grid cell type.
// The engine port lives under include/snake and src/ so the classic SFML
// sources (include/*.h, src/*.cpp) stay untouched for reference.
#ifndef SNAKE_GRID_H
#define SNAKE_GRID_H

namespace snake {

// Board is 40x30 cells of 20 units: the same playfield as the SFML version,
// expressed in world units the engine renderer scales to the window.
constexpr int kBoardCellsX = 40;
constexpr int kBoardCellsY = 30;
constexpr float kCellSize = 20.0f;
constexpr float kBoardWidth = kBoardCellsX * kCellSize;  // 800
constexpr float kBoardHeight = kBoardCellsY * kCellSize; // 600

struct Cell {
  int x = 0;
  int y = 0;

  bool operator==(const Cell &other) const { return x == other.x && y == other.y; }
  bool operator!=(const Cell &other) const { return !(*this == other); }

  bool InsideBoard() const {
    return x >= 0 && x < kBoardCellsX && y >= 0 && y < kBoardCellsY;
  }
};

} // namespace snake

#endif // SNAKE_GRID_H