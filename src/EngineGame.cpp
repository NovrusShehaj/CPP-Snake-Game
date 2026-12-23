// Engine-facing snake implementation. See EngineGame.h for the contract.

#include "snake/EngineGame.h"

#include "Engine/Gameplay/SaveGame.hpp"
#include "Engine/Render/RenderTypes.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>

namespace snake {

namespace {

using namespace Engine;

// Action ids. AddAction assigns dense indices in declaration order; keep the
// enum and the bindings in one place so ids and names can never drift.
enum Action : ActionId {
  ActUp = 0,
  ActDown,
  ActLeft,
  ActRight,
  ActPause,
  ActConfirm,
  ActQuit,
};

constexpr Render::Color kBoardBackground{0.10f, 0.12f, 0.16f, 1.0f};
constexpr Render::Color kBoardGrid{0.16f, 0.19f, 0.24f, 1.0f};
constexpr Render::Color kSnakeHead{0.35f, 0.85f, 0.40f, 1.0f};
constexpr Render::Color kSnakeBody{0.20f, 0.65f, 0.30f, 1.0f};
constexpr Render::Color kFoodColor{0.95f, 0.30f, 0.30f, 1.0f};
constexpr Render::Color kTextColor{0.92f, 0.94f, 0.96f, 1.0f};
constexpr Render::Color kDimTextColor{0.60f, 0.64f, 0.70f, 1.0f};

constexpr const char *kSaveApplication = "CPPSnakeGame";
constexpr const char *kSaveFileName = "snake-highscore";

std::filesystem::path HighScorePath() {
  return Gameplay::DefaultSaveDirectory(kSaveApplication) / kSaveFileName;
}

} // namespace

namespace {

Engine::Config MakeDefaultConfig() {
  Engine::Config config;
  config.title = "Snake (GameEngine)";
  config.width = 960;
  config.height = 720;
  config.vsync = true;
  return config;
}

} // namespace

EngineGame::EngineGame(std::uint64_t seed)
    : Application(MakeDefaultConfig()), m_Rng(seed), m_Seed(seed) {
  // Actions: four directions, plus pause/confirm/quit. Direction actions are
  // buttons because snake is discrete: one press = one queued turn.
  m_Actions.AddAction("up", ActionType::Button);
  m_Actions.AddAction("down", ActionType::Button);
  m_Actions.AddAction("left", ActionType::Button);
  m_Actions.AddAction("right", ActionType::Button);
  m_Actions.AddAction("pause", ActionType::Button);
  m_Actions.AddAction("confirm", ActionType::Button);
  m_Actions.AddAction("quit", ActionType::Button);

  m_Actions.SetBindings(ActUp, {InputBinding::FromKey(Key::W), InputBinding::FromKey(Key::Up)});
  m_Actions.SetBindings(ActDown, {InputBinding::FromKey(Key::S), InputBinding::FromKey(Key::Down)});
  m_Actions.SetBindings(ActLeft, {InputBinding::FromKey(Key::A), InputBinding::FromKey(Key::Left)});
  m_Actions.SetBindings(ActRight, {InputBinding::FromKey(Key::D), InputBinding::FromKey(Key::Right)});
  m_Actions.SetBindings(ActPause, {InputBinding::FromKey(Key::Escape), InputBinding::FromKey(Key::P)});
  m_Actions.SetBindings(ActConfirm, {InputBinding::FromKey(Key::Enter), InputBinding::FromKey(Key::Space)});
  m_Actions.SetBindings(ActQuit, {InputBinding::FromKey(Key::Q)});
}

void EngineGame::Initialize() {
  m_Device = std::make_unique<Render::RenderDevice>(GetWindow());
  if (!m_Batch.Create(*m_Device) || !m_Draw.Create() || !m_Text.Create()) {
    throw std::runtime_error("snake renderer initialization failed");
  }

  // Virtual resolution matches the board plus a HUD strip on top.
  m_Camera.SetVirtualResolution(kBoardWidth, kBoardHeight + 40.0f);
  m_Camera.SetPosition({kBoardWidth * 0.5f, (kBoardHeight + 40.0f) * 0.5f});
  // Fractional scaling: integer scaling would lock a 960x720 window to a
  // 1x view of a 680-unit-tall scene and waste two thirds of the window.
  m_Camera.SetIntegerScaling(false);

  // Load the persisted high score (best effort; never fatal).
  {
    Gameplay::SaveData data;
    const Gameplay::SaveReadResult result = Gameplay::SaveFile::Read(HighScorePath(), data);
    if (result.Ok()) {
      const std::int64_t stored = data.GetInt("highScore", 0);
      m_HighScore = static_cast<int>(
          std::clamp<std::int64_t>(stored, 0, std::numeric_limits<int>::max()));
    }
  }

  ResetRun();
}

void EngineGame::ProcessInput(float) {
  m_InputLatch.Push(m_Actions.Update(GetInputSystem()));
}

void EngineGame::OnWindowEvent(const Engine::WindowEvent &event) {
  // Auto-pause when the window loses focus so the snake cannot die while
  // the player is alt-tabbed; resume with the normal pause key.
  if (event.type == Engine::WindowEventType::FocusLost && m_Phase == GamePhase::Playing) {
    m_Phase = GamePhase::Paused;
  }
}

void EngineGame::FixedUpdate(float) {
  const ActionFrame input = m_InputLatch.Consume();

  if (input.WasPressed(ActQuit)) {
    Close();
    return;
  }

  switch (m_Phase) {
  case GamePhase::Title:
    if (input.WasPressed(ActConfirm)) {
      ResetRun();
      m_Phase = GamePhase::Playing;
    }
    break;

  case GamePhase::Playing:
    if (input.WasPressed(ActPause)) {
      m_Phase = GamePhase::Paused;
      break;
    }
    HandleDirectionInput(input);
    if (++m_TickCounter >= kTicksPerCellMove) {
      m_TickCounter = 0;
      StepSimulation();
    }
    break;

  case GamePhase::Paused:
    if (input.WasPressed(ActPause)) { // pause again resumes
      m_Phase = GamePhase::Playing;
    }
    break;

  case GamePhase::GameOver:
  case GamePhase::Won:
    if (input.WasPressed(ActConfirm)) { // confirm restarts
      ResetRun();
      m_Phase = GamePhase::Playing;
    }
    break;
  }
}

void EngineGame::Update(float) {
  if (m_FrameLimitActive && ++m_FramesRendered >= m_FrameLimit) {
    Close();
  }
}

void EngineGame::Render() {
  m_Camera.SetWindowSize(static_cast<int>(GetFramebufferWidth()),
                         static_cast<int>(GetFramebufferHeight()));
  m_Device->Clear({0.05f, 0.06f, 0.08f, 1.0f});
  m_Batch.Begin(m_Camera);

  RenderBoard(m_Batch, m_Draw);
  RenderSnake(m_Batch, m_Draw);
  if (m_Food.HasFood()) {
    RenderFood(m_Batch, m_Draw);
  }
  RenderHud(m_Batch, m_Text, m_Draw);
  if (m_Phase != GamePhase::Playing) {
    RenderOverlay(m_Batch, m_Text, m_Draw);
  }

  m_Batch.End();
}

void EngineGame::Shutdown() {
  // Persist the high score (best effort; also saved immediately on a new best).
  SaveHighScore();

  // GPU objects are destroyed while the window and GL context still exist.
  m_Text.Destroy();
  m_Draw.Destroy();
  m_Batch.Destroy();
  m_Device.reset();
}

void EngineGame::SaveHighScore() const {
  Gameplay::SaveData data;
  data.SetInt("highScore", m_HighScore);
  std::string error;
  Gameplay::SaveFile::Write(HighScorePath(), data, error);
}

// ---------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------

void EngineGame::ResetRun() {
  m_Snake.Reset();
  m_Score = 0;
  m_TickCounter = 0;
  m_Rng = Rng(m_Seed);
  if (!m_Food.Respawn(m_Snake, m_Rng)) {
    // Board full at start: impossible with the 3-segment start, but do not
    // leave the game without food.
    m_Phase = GamePhase::GameOver;
  }
}

void EngineGame::StepSimulation() {
  m_Snake.ApplyQueuedDirection();
  m_Snake.Move();

  if (HeadLeavesBoard() || m_Snake.CollidedWithSelf()) {
    EndRun();
    return;
  }

  EatFoodIfPresent();
}

void EngineGame::HandleDirectionInput(const ActionFrame &input) {
  // Check in a fixed order so simultaneous presses are deterministic.
  if (input.WasPressed(ActUp)) {
    m_Snake.QueueDirection(Direction::Up);
  } else if (input.WasPressed(ActDown)) {
    m_Snake.QueueDirection(Direction::Down);
  } else if (input.WasPressed(ActLeft)) {
    m_Snake.QueueDirection(Direction::Left);
  } else if (input.WasPressed(ActRight)) {
    m_Snake.QueueDirection(Direction::Right);
  }
}

bool EngineGame::HeadLeavesBoard() const {
  return !m_Snake.Head().InsideBoard();
}

void EngineGame::EatFoodIfPresent() {
  if (m_Food.HasFood() && m_Food.Position() == m_Snake.Head()) {
    m_Snake.Grow();
    ++m_Score;
    if (m_Score > m_HighScore) {
      m_HighScore = m_Score;
      // Save immediately so an abrupt exit cannot lose a new record.
      SaveHighScore();
    }
    if (!m_Food.Respawn(m_Snake, m_Rng)) {
      // Snake fills the board: a win. End the run with the score on screen.
      m_Phase = GamePhase::Won;
    }
  }
}

void EngineGame::EndRun() {
  m_Phase = GamePhase::GameOver;
}

// ---------------------------------------------------------------------------
// Rendering
// ---------------------------------------------------------------------------

Engine::Rect EngineGame::CellRect(const Cell &cell, float inset) {
  return Rect{cell.x * kCellSize + inset, cell.y * kCellSize + inset,
              kCellSize - inset * 2.0f, kCellSize - inset * 2.0f};
}

void EngineGame::RenderBoard(Render2D::SpriteBatch &batch, Render2D::DebugDraw &draw) {
  draw.Rectangle(batch, {0.0f, 0.0f, kBoardWidth, kBoardHeight}, kBoardBackground, 1.0f, true, -10);
  // Faint grid lines every 4 cells so movement is readable.
  for (int x = 0; x <= kBoardCellsX; x += 4) {
    const float px = x * kCellSize;
    draw.Line(batch, {px, 0.0f}, {px, kBoardHeight}, kBoardGrid, 1.0f, -9);
  }
  for (int y = 0; y <= kBoardCellsY; y += 4) {
    const float py = y * kCellSize;
    draw.Line(batch, {0.0f, py}, {kBoardWidth, py}, kBoardGrid, 1.0f, -9);
  }
}

void EngineGame::RenderSnake(Render2D::SpriteBatch &batch, Render2D::DebugDraw &draw) {
  const auto &body = m_Snake.Body();
  for (std::size_t i = 0; i < body.size(); ++i) {
    const bool head = (i == 0);
    draw.Rectangle(batch, CellRect(body[i], 2.0f), head ? kSnakeHead : kSnakeBody, 1.0f, true,
                   head ? 2 : 1);
  }
}

void EngineGame::RenderFood(Render2D::SpriteBatch &batch, Render2D::DebugDraw &draw) {
  draw.Rectangle(batch, CellRect(m_Food.Position(), 4.0f), kFoodColor, 1.0f, true, 2);
}

void EngineGame::RenderHud(Render2D::SpriteBatch &batch, Render2D::TextRenderer &text,
                           Render2D::DebugDraw &draw) {
  const std::string scoreText = "SCORE " + std::to_string(m_Score);
  const std::string highText = "BEST " + std::to_string(m_HighScore);
  constexpr float kHudScale = 2.0f;
  constexpr float kCharWidth = 8.0f * kHudScale;
  const float highX = kBoardWidth - 8.0f - static_cast<float>(highText.size()) * kCharWidth;
  draw.Text(batch, text, scoreText, {8.0f, kBoardHeight + 12.0f}, kTextColor, kHudScale, 3);
  draw.Text(batch, text, highText, {highX, kBoardHeight + 12.0f}, kDimTextColor, kHudScale, 3);
}

void EngineGame::RenderOverlay(Render2D::SpriteBatch &batch, Render2D::TextRenderer &text,
                               Render2D::DebugDraw &draw) {
  std::string title;
  std::string hint;
  switch (m_Phase) {
  case GamePhase::Title:
    title = "SNAKE";
    hint = "PRESS ENTER OR SPACE TO START";
    break;
  case GamePhase::Paused:
    title = "PAUSED";
    hint = "PRESS ESC OR P TO RESUME";
    break;
  case GamePhase::GameOver:
    title = "GAME OVER";
    hint = "PRESS ENTER OR SPACE TO RESTART";
    break;
  case GamePhase::Won:
    title = "YOU WIN!";
    hint = "PRESS ENTER OR SPACE TO PLAY AGAIN";
    break;
  case GamePhase::Playing:
    return;
  }

  // Dim the board behind the overlay text.
  draw.Rectangle(batch, {0.0f, 0.0f, kBoardWidth, kBoardHeight},
                 {0.0f, 0.0f, 0.0f, 0.55f}, 1.0f, true, 4);

  const float titleScale = 4.0f;
  const float titleWidth = static_cast<float>(title.size()) * 8.0f * titleScale;
  draw.Text(batch, text, title, {(kBoardWidth - titleWidth) * 0.5f, kBoardHeight * 0.38f},
            kTextColor, titleScale, 5);

  const float hintScale = 2.0f;
  const float hintWidth = static_cast<float>(hint.size()) * 8.0f * hintScale;
  draw.Text(batch, text, hint, {(kBoardWidth - hintWidth) * 0.5f, kBoardHeight * 0.55f},
            kDimTextColor, hintScale, 5);

  if (m_Phase == GamePhase::GameOver || m_Phase == GamePhase::Won) {
    const std::string scoreLine = "SCORE " + std::to_string(m_Score);
    const float scoreWidth = static_cast<float>(scoreLine.size()) * 8.0f * hintScale;
    draw.Text(batch, text, scoreLine, {(kBoardWidth - scoreWidth) * 0.5f, kBoardHeight * 0.65f},
              kTextColor, hintScale, 5);
  }
}

} // namespace snake
