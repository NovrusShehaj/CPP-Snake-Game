// Engine-facing snake implementation. See EngineGame.h for the contract.

#include "snake/EngineGame.h"

#include "Engine/Assets/AssetHandle.hpp"
#include "Engine/Assets/AssetManager.hpp"
#include "Engine/Assets/AssetTypes.hpp"
#include "Engine/Audio/AudioSystem.hpp"
#include "Engine/Gameplay/SaveGame.hpp"
#include "Engine/Input/InputCodes.hpp"
#include "Engine/Render/RenderTypes.hpp"

#include <cstdint>
#include <filesystem>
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
  ActToggleWrap,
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

// Engine-backed high-score persistence via the engine's atomic SaveFile.
class SaveFileHighScoreStore final : public HighScoreStore {
public:
  std::int64_t Load() override {
    Gameplay::SaveData data;
    const Gameplay::SaveReadResult result = Gameplay::SaveFile::Read(HighScorePath(), data);
    // Contract: 0 when there is no valid stored score. GetInt's fallback and
    // the non-Ok path both yield 0; ClampHighScore in GameSession still
    // defends against negative stored values.
    return result.Ok() ? data.GetInt("highScore", 0) : 0;
  }

  void Save(int highScore) override {
    Gameplay::SaveData data;
    data.SetInt("highScore", highScore);
    std::string error;
    Gameplay::SaveFile::Write(HighScorePath(), data, error);
  }
};

Engine::Config MakeDefaultConfig() {
  Engine::Config config;
  config.title = "Snake (GameEngine)";
  config.width = 960;
  config.height = 720;
  config.vsync = true;
  return config;
}

} // namespace

// Audio is best-effort: missing assets or a host with no audio device must
// never prevent the game from running.
class AudioState {
public:
  std::unique_ptr<Assets::AssetManager> assets;
  std::unique_ptr<Audio::AudioSystem> audio;
  Assets::AssetHandle<Assets::AudioAsset> start;
  Assets::AssetHandle<Assets::AudioAsset> eat;
  Assets::AssetHandle<Assets::AudioAsset> gameOver;
  Assets::AssetHandle<Assets::AudioAsset> win;
};

EngineGame::EngineGame(std::uint64_t seed, bool wrapWalls)
    : Application(MakeDefaultConfig()),
      m_HighScoreStore(std::make_unique<SaveFileHighScoreStore>()),
      m_Session(seed, *m_HighScoreStore, wrapWalls) {
  // Actions: four directions, plus pause/confirm/quit. Direction actions are
  // buttons because snake is discrete: one press = one queued turn. Keyboard,
  // gamepad D-pad, and left stick are bound to the same actions.
  m_Actions.AddAction("up", ActionType::Button);
  m_Actions.AddAction("down", ActionType::Button);
  m_Actions.AddAction("left", ActionType::Button);
  m_Actions.AddAction("right", ActionType::Button);
  m_Actions.AddAction("pause", ActionType::Button);
  m_Actions.AddAction("confirm", ActionType::Button);
  m_Actions.AddAction("quit", ActionType::Button);
  m_Actions.AddAction("toggleWrap", ActionType::Button);

  m_Actions.SetBindings(ActUp,
                        {InputBinding::FromKey(Key::W), InputBinding::FromKey(Key::Up),
                         InputBinding::FromGamepadButton(GamepadButton::DpadUp),
                         InputBinding::FromGamepadAxis(GamepadAxis::LeftY, -1.0f)});
  m_Actions.SetBindings(ActDown,
                        {InputBinding::FromKey(Key::S), InputBinding::FromKey(Key::Down),
                         InputBinding::FromGamepadButton(GamepadButton::DpadDown),
                         InputBinding::FromGamepadAxis(GamepadAxis::LeftY, 1.0f)});
  m_Actions.SetBindings(ActLeft,
                        {InputBinding::FromKey(Key::A), InputBinding::FromKey(Key::Left),
                         InputBinding::FromGamepadButton(GamepadButton::DpadLeft),
                         InputBinding::FromGamepadAxis(GamepadAxis::LeftX, -1.0f)});
  m_Actions.SetBindings(ActRight,
                        {InputBinding::FromKey(Key::D), InputBinding::FromKey(Key::Right),
                         InputBinding::FromGamepadButton(GamepadButton::DpadRight),
                         InputBinding::FromGamepadAxis(GamepadAxis::LeftX, 1.0f)});
  m_Actions.SetBindings(ActPause,
                        {InputBinding::FromKey(Key::Escape), InputBinding::FromKey(Key::P),
                         InputBinding::FromGamepadButton(GamepadButton::Start)});
  m_Actions.SetBindings(ActConfirm,
                        {InputBinding::FromKey(Key::Enter), InputBinding::FromKey(Key::Space),
                         InputBinding::FromGamepadButton(GamepadButton::A)});
  m_Actions.SetBindings(ActQuit, {InputBinding::FromKey(Key::Q)});
  m_Actions.SetBindings(ActToggleWrap,
                        {InputBinding::FromKey(Key::Tab),
                         InputBinding::FromGamepadButton(GamepadButton::X)});
}

EngineGame::~EngineGame() = default;

#if defined(SNAKE_TEST_HOOKS)
void EngineGame::ShowWinOverlayForTesting() { m_Session.ShowWinForTesting(); }
#endif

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

  InitializeAudio();
}

void EngineGame::InitializeAudio() {
  try {
    auto state = std::make_unique<AudioState>();
    // Empty root lets AssetManager::ResolveRoot search ENGINE_ASSET_ROOT,
    // ./assets, and <executable dir>/assets, so release archives are relocatable.
    state->assets = std::make_unique<Assets::AssetManager>();
    try {
      state->audio = std::make_unique<Audio::AudioSystem>(false);
    } catch (const std::exception &) {
      // Headless hosts (CI, remote sessions) may have no audio device; the
      // engine's null mixer keeps the same Play() path working silently.
      state->audio = std::make_unique<Audio::AudioSystem>(true);
    }
    state->start = state->assets->Load<Assets::AudioAsset>("audio/start.wav");
    state->eat = state->assets->Load<Assets::AudioAsset>("audio/eat.wav");
    state->gameOver = state->assets->Load<Assets::AudioAsset>("audio/game_over.wav");
    state->win = state->assets->Load<Assets::AudioAsset>("audio/win.wav");
    m_Audio = std::move(state);
  } catch (const std::exception &) {
    m_Audio.reset();
  }
}

void EngineGame::PlaySound(SoundId sound) {
  if (!m_Audio || !m_Audio->assets || !m_Audio->audio) {
    return;
  }
  Assets::AssetHandle<Assets::AudioAsset> handle;
  switch (sound) {
  case SoundId::Start:
    handle = m_Audio->start;
    break;
  case SoundId::Eat:
    handle = m_Audio->eat;
    break;
  case SoundId::GameOver:
    handle = m_Audio->gameOver;
    break;
  case SoundId::Win:
    handle = m_Audio->win;
    break;
  }
  if (!handle.IsValid()) {
    return;
  }
  const auto *asset = m_Audio->assets->Get(handle);
  if (asset && !asset->IsPlaceholder()) {
    m_Audio->audio->Play(*asset, Audio::Bus::SFX);
  }
}

void EngineGame::ProcessInput(float) {
  m_InputLatch.Push(m_Actions.Update(GetInputSystem()));
}

void EngineGame::OnWindowEvent(const Engine::WindowEvent &event) {
  // Auto-pause when the window loses focus so the snake cannot die while
  // the player is alt-tabbed; resume with the normal pause key.
  if (event.type == Engine::WindowEventType::FocusLost) {
    m_Session.OnFocusLost();
    if (m_Audio && m_Audio->audio) {
      m_Audio->audio->SetFocused(false);
    }
  } else if (event.type == Engine::WindowEventType::FocusGained) {
    if (m_Audio && m_Audio->audio) {
      m_Audio->audio->SetFocused(true);
    }
  }
}

void EngineGame::FixedUpdate(float) {
  const ActionFrame input = m_InputLatch.Consume();

  if (input.WasPressed(ActQuit)) {
    Close();
    return;
  }

  switch (m_Session.Phase()) {
  case GamePhase::Title:
    if (input.WasPressed(ActToggleWrap)) {
      m_Session.ToggleWrapWalls();
    }
    if (input.WasPressed(ActConfirm)) {
      m_Session.StartNewRun();
      PlaySound(SoundId::Start);
    }
    break;

  case GamePhase::Playing:
    if (input.WasPressed(ActPause)) {
      m_Session.Pause();
      break;
    }
    HandleDirectionInput(input);
    {
      const TickEvents events = m_Session.Tick();
      if (events.won) {
        PlaySound(SoundId::Win);
      } else if (events.gameOver) {
        PlaySound(SoundId::GameOver);
      } else if (events.ate) {
        PlaySound(SoundId::Eat);
      }
    }
    break;

  case GamePhase::Paused:
    if (input.WasPressed(ActPause)) { // pause again resumes
      m_Session.Resume();
    }
    break;

  case GamePhase::GameOver:
  case GamePhase::Won:
    if (input.WasPressed(ActToggleWrap)) {
      m_Session.ToggleWrapWalls();
    }
    if (input.WasPressed(ActConfirm)) { // confirm restarts
      m_Session.StartNewRun();
      PlaySound(SoundId::Start);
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
  if (m_Session.FoodState().HasFood()) {
    RenderFood(m_Batch, m_Draw);
  }
  RenderHud(m_Batch, m_Text, m_Draw);
  if (m_Session.Phase() != GamePhase::Playing) {
    RenderOverlay(m_Batch, m_Text, m_Draw);
  }

  m_Batch.End();
}

void EngineGame::Shutdown() {
  // Persist the high score (best effort; also saved immediately on a new best).
  m_Session.SaveHighScore();

  if (m_Audio) {
    if (m_Audio->audio) {
      m_Audio->audio->Shutdown();
    }
    m_Audio.reset();
  }

  // GPU objects are destroyed while the window and GL context still exist.
  m_Text.Destroy();
  m_Draw.Destroy();
  m_Batch.Destroy();
  m_Device.reset();
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

void EngineGame::HandleDirectionInput(const ActionFrame &input) {
  // Check in a fixed order so simultaneous presses are deterministic.
  if (input.WasPressed(ActUp)) {
    m_Session.QueueDirection(Direction::Up);
  } else if (input.WasPressed(ActDown)) {
    m_Session.QueueDirection(Direction::Down);
  } else if (input.WasPressed(ActLeft)) {
    m_Session.QueueDirection(Direction::Left);
  } else if (input.WasPressed(ActRight)) {
    m_Session.QueueDirection(Direction::Right);
  }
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
  const auto &body = m_Session.SnakeState().Body();
  for (std::size_t i = 0; i < body.size(); ++i) {
    const bool head = (i == 0);
    draw.Rectangle(batch, CellRect(body[i], 2.0f), head ? kSnakeHead : kSnakeBody, 1.0f, true,
                   head ? 2 : 1);
  }
}

void EngineGame::RenderFood(Render2D::SpriteBatch &batch, Render2D::DebugDraw &draw) {
  draw.Rectangle(batch, CellRect(m_Session.FoodState().Position(), 4.0f), kFoodColor, 1.0f, true,
                 2);
}

void EngineGame::RenderHud(Render2D::SpriteBatch &batch, Render2D::TextRenderer &text,
                           Render2D::DebugDraw &draw) {
  const std::string scoreText = "SCORE " + std::to_string(m_Session.Score());
  const std::string highText = "BEST " + std::to_string(m_Session.HighScore());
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
  switch (m_Session.Phase()) {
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

  // Wrap-mode toggle on the title and end screens (Tab / gamepad X).
  const std::string wrapLine =
      m_Session.WrapWalls() ? "WALLS: WRAP  (TAB TOGGLE)" : "WALLS: DEADLY  (TAB TOGGLE)";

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

  const float wrapWidth = static_cast<float>(wrapLine.size()) * 8.0f * hintScale;
  draw.Text(batch, text, wrapLine, {(kBoardWidth - wrapWidth) * 0.5f, kBoardHeight * 0.62f},
            kDimTextColor, hintScale, 5);

  if (m_Session.Phase() == GamePhase::GameOver || m_Session.Phase() == GamePhase::Won) {
    const std::string scoreLine = "SCORE " + std::to_string(m_Session.Score());
    const float scoreWidth = static_cast<float>(scoreLine.size()) * 8.0f * hintScale;
    draw.Text(batch, text, scoreLine, {(kBoardWidth - scoreWidth) * 0.5f, kBoardHeight * 0.72f},
              kTextColor, hintScale, 5);
  }
}

} // namespace snake
