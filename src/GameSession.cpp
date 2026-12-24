#include "snake/GameSession.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace snake {

namespace {

int ClampHighScore(std::int64_t value) {
  return static_cast<int>(
      std::clamp<std::int64_t>(value, 0, std::numeric_limits<int>::max()));
}

} // namespace

int MoveIntervalTicksForScore(int score) {
  const int clamped = std::max(0, score);
  return std::max(kMinTicksPerCellMove,
                  kBaseTicksPerCellMove - clamped / kScorePerSpeedStep);
}

GameSession::GameSession(std::uint64_t seed, HighScoreStore &highScores, bool wrapWalls,
                         FoodSpawnFn spawnFood)
    : m_Rng(seed),
      m_Seed(seed),
      m_WrapWalls(wrapWalls),
      m_HighScoreStore(highScores),
      m_SpawnFood(std::move(spawnFood)) {
  m_HighScore = ClampHighScore(m_HighScoreStore.Load());
  ResetRun();
}

void GameSession::StartNewRun() {
  const bool foodPlaced = ResetRun();
  m_Phase = foodPlaced ? GamePhase::Playing : GamePhase::Won;
}

void GameSession::ToggleWrapWalls() {
  // Only between runs: a run in progress keeps the mode it started with, so
  // the simulation never changes wall behaviour mid-run.
  if (m_Phase == GamePhase::Playing || m_Phase == GamePhase::Paused) {
    return;
  }
  m_WrapWalls = !m_WrapWalls;
}

void GameSession::Pause() {
  if (m_Phase == GamePhase::Playing) {
    m_Phase = GamePhase::Paused;
  }
}

void GameSession::Resume() {
  if (m_Phase == GamePhase::Paused) {
    m_Phase = GamePhase::Playing;
  }
}

void GameSession::OnFocusLost() { Pause(); }

TickEvents GameSession::Tick() {
  TickEvents events;
  if (m_Phase != GamePhase::Playing) {
    return events;
  }
  if (++m_TickCounter < MoveIntervalTicksForScore(m_Score)) {
    return events;
  }
  m_TickCounter = 0;
  StepSimulation(events);
  return events;
}

bool GameSession::QueueDirection(Direction direction) {
  if (m_Phase != GamePhase::Playing) {
    return false;
  }
  return m_Snake.QueueDirection(direction);
}

void GameSession::SaveHighScore() const { m_HighScoreStore.Save(m_HighScore); }

#if defined(SNAKE_TEST_HOOKS)
void GameSession::ShowWinForTesting() { m_Phase = GamePhase::Won; }
#endif

bool GameSession::ResetRun() {
  m_Snake.Reset();
  m_Score = 0;
  m_TickCounter = 0;
  m_Rng = Rng(m_Seed);
  return PlaceFood();
}

bool GameSession::PlaceFood() {
  if (m_SpawnFood) {
    return m_SpawnFood(m_Food, m_Snake, m_Rng);
  }
  return m_Food.Respawn(m_Snake, m_Rng);
}

void GameSession::StepSimulation(TickEvents &events) {
  m_Snake.ApplyQueuedDirection();
  m_Snake.Move(m_WrapWalls);

  if ((!m_WrapWalls && !m_Snake.Head().InsideBoard()) || m_Snake.CollidedWithSelf()) {
    EndRun(events);
    return;
  }
  EatFoodIfPresent(events);
}

void GameSession::EatFoodIfPresent(TickEvents &events) {
  if (!m_Food.HasFood() || !(m_Food.Position() == m_Snake.Head())) {
    return;
  }
  m_Snake.Grow();
  ++m_Score;
  events.ate = true;
  if (m_Score > m_HighScore) {
    m_HighScore = m_Score;
    // Save immediately so an abrupt exit cannot lose a new record.
    SaveHighScore();
  }
  if (!PlaceFood()) {
    // Snake fills the board: a win. End the run with the score on screen.
    m_Phase = GamePhase::Won;
    events.won = true;
  }
}

void GameSession::EndRun(TickEvents &events) {
  m_Phase = GamePhase::GameOver;
  events.gameOver = true;
}

} // namespace snake
