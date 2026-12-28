// Headless game rules for Snake: phase state machine, scoring, speed ramp,
// wrap mode, and high-score persistence hooks. Knows nothing about GameEngine
// or rendering, so it can be unit tested (and used for replays) headlessly.
#ifndef SNAKE_GAME_SESSION_H
#define SNAKE_GAME_SESSION_H

#include "snake/Food.h"
#include "snake/Grid.h"
#include "snake/Rng.h"
#include "snake/Snake.h"

#include <cstdint>
#include <functional>

namespace snake {

enum class GamePhase { Title, Playing, Paused, GameOver, Won };

// Difficulty ramp: one cell every kBaseTicksPerCellMove fixed 60 Hz ticks at
// score 0 (10 cells/s), speeding up by one tick every kScorePerSpeedStep
// points down to kMinTicksPerCellMove ticks (20 cells/s).
constexpr int kBaseTicksPerCellMove = 6;
constexpr int kMinTicksPerCellMove = 3;
constexpr int kScorePerSpeedStep = 5;

int MoveIntervalTicksForScore(int score);

// Persistence boundary for the high score. The engine-backed implementation
// writes through Gameplay::SaveFile; tests use an in-memory fake.
class HighScoreStore {
public:
  virtual ~HighScoreStore() = default;
  // Returns the stored best score, or 0 when there is no valid stored score
  // (missing, corrupt, or negative). Implementations must not return garbage.
  virtual std::int64_t Load() = 0;
  // Persists |highScore| (non-negative). Implementations should be best-effort.
  virtual void Save(int highScore) = 0;
};

struct TickEvents {
  bool ate = false;
  bool gameOver = false;
  bool won = false;
};

class GameSession {
public:
  // Optional food-placement hook (defaults to Food::Respawn). Tests inject a
  // custom spawner to exercise full-board/win without filling 1200 cells.
  using FoodSpawnFn = std::function<bool(Food &, const Snake &, Rng &)>;

  GameSession(std::uint64_t seed, HighScoreStore &highScores, bool wrapWalls = false,
              FoodSpawnFn spawnFood = {});

  // Title -> Playing, or restart from GameOver/Won: resets snake, score, tick
  // counter and RNG, and places the first food.
  void StartNewRun();

  // Toggles wrap mode between runs (title/game-over screens only); a run in
  // progress keeps the mode it started with.
  void ToggleWrapWalls();

  void Pause();
  void Resume();
  void OnFocusLost();

  // Advance one fixed 60 Hz tick. Only Playing advances the simulation.
  TickEvents Tick();

  // Buffers a turn for the next cell move; ignored unless Playing.
  bool QueueDirection(Direction direction);

  // Persists the current high score via the store.
  void SaveHighScore() const;

  // Test/debug hook: jump straight to the win overlay for UI verification.
  // Only compiled into test builds (-DSNAKE_TEST_HOOKS=ON); production
  // builds do not expose it.
#if defined(SNAKE_TEST_HOOKS)
  void ShowWinForTesting();
#endif

  GamePhase Phase() const { return m_Phase; }
  int Score() const { return m_Score; }
  int HighScore() const { return m_HighScore; }
  int TickCounter() const { return m_TickCounter; }
  const Snake &SnakeState() const { return m_Snake; }
  const Food &FoodState() const { return m_Food; }
  std::uint64_t Seed() const { return m_Seed; }
  bool WrapWalls() const { return m_WrapWalls; }
  int MoveIntervalTicks() const { return MoveIntervalTicksForScore(m_Score); }

private:
  bool ResetRun();
  bool PlaceFood();
  void StepSimulation(TickEvents &events);
  void EatFoodIfPresent(TickEvents &events);
  void EndRun(TickEvents &events);

  Snake m_Snake;
  Food m_Food;
  Rng m_Rng;
  std::uint64_t m_Seed;
  int m_Score = 0;
  int m_HighScore = 0;
  int m_TickCounter = 0;
  GamePhase m_Phase = GamePhase::Title;
  bool m_WrapWalls = false;
  HighScoreStore &m_HighScoreStore;
  FoodSpawnFn m_SpawnFood;
};

} // namespace snake

#endif // SNAKE_GAME_SESSION_H
