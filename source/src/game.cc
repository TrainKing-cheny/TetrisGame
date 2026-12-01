#include "tetris/game.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <random>
#include <utility>

#include "tetris/piece_bag.h"

namespace tetris {
namespace {

constexpr std::array<std::int64_t, 5> kLineScores{0, 100, 300, 500, 800};
constexpr std::array<int, 5> kDropIntervalPercent{200, 140, 100, 70, 40};
constexpr int kRowsPerLevel = 10;
constexpr std::chrono::milliseconds kInitialDropInterval{800};
constexpr std::chrono::milliseconds kDropIntervalStep{60};
constexpr std::chrono::milliseconds kMinimumDropInterval{100};

}  // namespace

std::chrono::milliseconds DropInterval(Difficulty difficulty, int level) {
  const auto normal_interval =
      std::max(kMinimumDropInterval,
               kInitialDropInterval - kDropIntervalStep * (level - 1));
  return normal_interval * kDropIntervalPercent[static_cast<int>(difficulty)] /
         100;
}

Game::Game(GameOptions options)
    : Game(PieceBag(std::random_device()()), options) {}

Game::Game(PieceSource draw_piece, GameOptions options)
    : options_(options),
      draw_piece_(std::move(draw_piece)),
      active_piece_(Piece{draw_piece_()}),
      next_piece_(draw_piece_()) {}

bool Game::Move(Direction direction) {
  if (is_over()) {
    return false;
  }
  if (board_.TryMove(*active_piece_, direction)) {
    return true;
  }
  if (direction != Direction::kDown) {
    return false;
  }
  LockAndSpawn();
  return true;
}

bool Game::RotateClockwise() {
  return active_piece_ && board_.TryRotateClockwise(*active_piece_);
}

std::optional<Piece> Game::landing_piece() const {
  auto landing = active_piece_;
  if (landing) {
    landing->y += board_.DropDistance(*landing);
  }
  return landing;
}

bool Game::HardDrop() {
  const auto landing = landing_piece();
  if (!landing) {
    return false;
  }
  active_piece_ = landing;
  LockAndSpawn();
  return true;
}

int Game::level() const { return 1 + cleared_rows_ / kRowsPerLevel; }

std::chrono::milliseconds Game::drop_interval() const {
  return DropInterval(options_.difficulty, level());
}

void Game::LockAndSpawn() {
  board_.Lock(*active_piece_);
  const int cleared = board_.ClearFullRows(last_cleared_rows_);
  const auto points = kLineScores[cleared] * level();
  score_ += options_.show_landing ? points : points * 3 / 2;
  cleared_rows_ += cleared;

  const Piece incoming{next_piece_};
  if (!board_.CanPlace(incoming)) {
    active_piece_.reset();
    return;
  }
  active_piece_ = incoming;
  next_piece_ = draw_piece_();
}

}  // namespace tetris
