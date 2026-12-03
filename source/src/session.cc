#include "tetris/session.h"

#include <optional>

#include "tetris/piece_bag.h"
#include "tetris/tetromino.h"

namespace tetris {

bool Session::Advance(Action action, Clock::time_point now) {
  if (screen_ == Screen::kExit) {
    return false;
  }

  if (action == Action::kBack ||
      (action == Action::kQuit && screen_ == Screen::kMenu)) {
    if (screen_ == Screen::kMenu) {
      screen_ = Screen::kExit;
    } else {
      if (screen_ != Screen::kResult) {
        game_.reset();
      }
      challenge_seed_.reset();
      screen_ = Screen::kMenu;
    }
    return true;
  }

  if ((action == Action::kStart &&
       (screen_ == Screen::kMenu || screen_ == Screen::kResult)) ||
      (action == Action::kRestart && screen_ != Screen::kMenu)) {
    StartRound(now);
    return true;
  }

  if (action == Action::kPause) {
    if (screen_ == Screen::kRunning) {
      screen_ = Screen::kPaused;
      return true;
    }
    if (screen_ == Screen::kPaused) {
      screen_ = Screen::kRunning;
      next_drop_ = now + game_->drop_interval();
      return true;
    }
  }
  if (screen_ != Screen::kRunning) {
    return false;
  }

  bool changed = false;
  switch (action) {
    case Action::kLeft:
      changed = game_->Move(Direction::kLeft);
      break;
    case Action::kRight:
      changed = game_->Move(Direction::kRight);
      break;
    case Action::kRotate:
      changed = game_->RotateClockwise();
      break;
    default:
      break;
  }

  if (action == Action::kHardDrop) {
    game_->HardDrop();
  } else if (action == Action::kDown || now >= next_drop_) {
    game_->Move(Direction::kDown);
  } else {
    return changed;
  }
  if (game_->is_over()) {
    screen_ = Screen::kResult;
  } else {
    next_drop_ = now + game_->drop_interval();
  }
  return true;
}

bool Session::StartChallenge(std::uint32_t seed, Clock::time_point now) {
  if (screen_ != Screen::kMenu) {
    return false;
  }
  challenge_seed_ = seed;
  StartRound(now);
  return true;
}

void Session::StartRound(Clock::time_point now) {
  if (challenge_seed_) {
    game_.emplace(PieceBag(*challenge_seed_), next_game_options_);
  } else {
    game_.emplace(next_game_options_);
  }
  screen_ = Screen::kRunning;
  next_drop_ = now + game_->drop_interval();
}

std::optional<Session::Clock::time_point> Session::next_drop() const {
  if (screen_ == Screen::kRunning) {
    return next_drop_;
  }
  return std::nullopt;
}

}  // namespace tetris
