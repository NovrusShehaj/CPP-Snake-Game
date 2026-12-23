// Engine-facing snake game: the Engine::Application subclass that owns the
// window, renderer, input actions, state stack, and the deterministic
// fixed-step simulation. See docs/ENGINE.md for the architecture.
#ifndef SNAKE_GAME_H
#define SNAKE_GAME_H

#include "Engine/Core/Application.hpp"
#include "Engine/Input/ActionMap.hpp"
#include "Engine/Platform/Window.hpp"
#include "Engine/Render/RenderDevice.hpp"
#include "Engine/Render2D/Camera2D.hpp"
#include "Engine/Render2D/DebugDraw.hpp"
#include "Engine/Render2D/SpriteBatch.hpp"
#include "Engine/Render2D/TextRenderer.hpp"

#include "snake/Food.h"
#include "snake/Grid.h"
#include "snake/Rng.h"
#include "snake/Snake.h"

#include <cstdint>
#include <memory>

namespace snake {

// One simulation tick. The snake moves on a fixed cadence independent of the
// render rate: at 60 Hz fixed steps with a 6-tick interval the snake moves
// 10 cells per second, matching the SFML version's 10 FPS feel.
constexpr int kTicksPerCellMove = 6;

enum class GamePhase { Title, Playing, Paused, GameOver, Won };

// Engine game. Pure simulation state (snake, food, rng, score, phase) lives
// here and is updated only from FixedUpdate, so the whole game is
// deterministic for a given input sequence and RNG seed.
class EngineGame final : public Engine::Application {
public:
  explicit EngineGame(std::uint64_t seed);

  // 0 means "run until the player quits"; N > 0 renders N frames and closes,
  // which is how smoke tests and CI drive the game with a bounded frame count.
  void SetFrameLimitForTesting(int frames) {
    m_FrameLimit = frames;
    m_FrameLimitActive = frames > 0;
  }

  // Engine::Application hooks.
  void Initialize() override;
  void ProcessInput(float) override;
  void FixedUpdate(float) override;
  void Update(float) override;
  void Render() override;
  void Shutdown() override;
  void OnWindowEvent(const Engine::WindowEvent &event) override;

private:
  // --- simulation -------------------------------------------------------
  void ResetRun();
  void StepSimulation();
  void HandleDirectionInput(const Engine::ActionFrame &input);
  bool HeadLeavesBoard() const;
  void EatFoodIfPresent();
  void EndRun();
  void SaveHighScore() const;

  // --- rendering --------------------------------------------------------
  void RenderBoard(Engine::Render2D::SpriteBatch &batch,
                   Engine::Render2D::DebugDraw &draw);
  void RenderSnake(Engine::Render2D::SpriteBatch &batch,
                   Engine::Render2D::DebugDraw &draw);
  void RenderFood(Engine::Render2D::SpriteBatch &batch,
                  Engine::Render2D::DebugDraw &draw);
  void RenderHud(Engine::Render2D::SpriteBatch &batch,
                 Engine::Render2D::TextRenderer &text,
                 Engine::Render2D::DebugDraw &draw);
  void RenderOverlay(Engine::Render2D::SpriteBatch &batch,
                     Engine::Render2D::TextRenderer &text,
                     Engine::Render2D::DebugDraw &draw);

  static Engine::Rect CellRect(const Cell &cell, float inset = 0.0f);

  // --- engine state -----------------------------------------------------
  std::unique_ptr<Engine::Render::RenderDevice> m_Device;
  Engine::Render2D::SpriteBatch m_Batch;
  Engine::Render2D::DebugDraw m_Draw;
  Engine::Render2D::TextRenderer m_Text;
  Engine::Render2D::Camera2D m_Camera;

  Engine::ActionMap m_Actions;
  Engine::ActionLatch m_InputLatch;

  // --- game state -------------------------------------------------------
  Snake m_Snake;
  Food m_Food;
  Rng m_Rng;
  std::uint64_t m_Seed;
  int m_Score = 0;
  int m_HighScore = 0;
  int m_TickCounter = 0;
  GamePhase m_Phase = GamePhase::Title;
  bool m_FrameLimitActive = false;
  int m_FrameLimit = 0;
  int m_FramesRendered = 0;
};

} // namespace snake

#endif // SNAKE_GAME_H
