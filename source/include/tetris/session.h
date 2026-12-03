#ifndef SOURCE_INCLUDE_TETRIS_SESSION_H_
#define SOURCE_INCLUDE_TETRIS_SESSION_H_

#include <chrono>
#include <cstdint>
#include <optional>

#include "tetris/game.h"

namespace tetris {

enum class Screen { kMenu, kRunning, kPaused, kResult, kExit };
enum class Action {
  kNone,
  kStart,
  kLeft,
  kRight,
  kRotate,
  kDown,
  kHardDrop,
  kPause,
  kRestart,
  kBack,
  kQuit,
};

class Session {
 public:
  using Clock = std::chrono::steady_clock;

  // Applies input and any due drop. Returns whether to redraw the screen.
  bool Advance(Action action, Clock::time_point now);

  // Starts a fixed sequence from the menu. Restarts reuse the same seed.
  bool StartChallenge(std::uint32_t seed, Clock::time_point now);

  // An active game retains the options it started with.
  void SetNextGameOptions(GameOptions options) { next_game_options_ = options; }

  Screen screen() const { return screen_; }
  std::optional<std::uint32_t> challenge_seed() const {
    return challenge_seed_;
  }
  const Game* game() const { return game_ ? &*game_ : nullptr; }
  std::optional<Clock::time_point> next_drop() const;

 private:
  void StartRound(Clock::time_point now);

  GameOptions next_game_options_;
  std::optional<std::uint32_t> challenge_seed_;
  Screen screen_ = Screen::kMenu;
  std::optional<Game> game_;
  Clock::time_point next_drop_{};
};

}  // namespace tetris

#endif  // SOURCE_INCLUDE_TETRIS_SESSION_H_
