// Engine-facing snake game: the Engine::Application subclass that owns the
// window, renderer, input actions, audio, and engine wiring. Rules and state
// live in the engine-free GameSession (see snake/GameSession.h).
#ifndef SNAKE_GAME_H
#define SNAKE_GAME_H

#include "Engine/Core/Application.hpp"
#include "Engine/Input/ActionFrame.hpp"
#include "Engine/Input/ActionMap.hpp"
#include "Engine/Platform/Window.hpp"
#include "Engine/Render/RenderDevice.hpp"
#include "Engine/Render2D/Camera2D.hpp"
#include "Engine/Render2D/DebugDraw.hpp"
#include "Engine/Render2D/SpriteBatch.hpp"
#include "Engine/Render2D/TextRenderer.hpp"

#include "snake/GameSession.h"

#include <cstdint>
#include <memory>

namespace snake {

class AudioState;

// Engine game. Pure simulation and rule state live in GameSession, which is
// updated only from FixedUpdate, so the game is deterministic for a given
// input sequence and RNG seed. This class translates engine input, audio, and
// render hooks to the session.
class EngineGame final : public Engine::Application {
public:
  explicit EngineGame(std::uint64_t seed, bool wrapWalls = false);
  ~EngineGame() override;

  // 0 means "run until the player quits"; N > 0 renders N frames and closes,
  // which is how smoke tests and CI drive the game with a bounded frame count.
  void SetFrameLimitForTesting(int frames) {
    m_FrameLimit = frames;
    m_FrameLimitActive = frames > 0;
  }

  // Test/debug hook: jump straight to the win overlay for UI verification.
  // Only compiled into test builds (-DSNAKE_TEST_HOOKS=ON); production
  // builds do not expose it.
#if defined(SNAKE_TEST_HOOKS)
  void ShowWinOverlayForTesting();
#endif

  // Engine::Application hooks.
  void Initialize() override;
  void ProcessInput(float) override;
  void FixedUpdate(float) override;
  void Update(float) override;
  void Render() override;
  void Shutdown() override;
  void OnWindowEvent(const Engine::WindowEvent &event) override;

private:
  enum class SoundId { Start, Eat, GameOver, Win };

  void HandleDirectionInput(const Engine::ActionFrame &input);
  void InitializeAudio();
  void PlaySound(SoundId sound);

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

  // Declared before m_Session, which keeps a reference to the store.
  std::unique_ptr<HighScoreStore> m_HighScoreStore;
  GameSession m_Session;
  std::unique_ptr<AudioState> m_Audio;

  bool m_FrameLimitActive = false;
  int m_FrameLimit = 0;
  int m_FramesRendered = 0;
};

} // namespace snake

#endif // SNAKE_GAME_H
