#include "tetris/game.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <random>
#include <utility>

namespace tetris {
namespace {

constexpr std::array<std::int64_t, 5> kLineScores{0, 100, 300, 500, 800};
constexpr int kRowsPerLevel = 10;
constexpr std::chrono::milliseconds kInitialDropInterval{800};
constexpr std::chrono::milliseconds kDropIntervalStep{60};
constexpr std::chrono::milliseconds kMinimumDropInterval{100};

}  // namespace

Game::Game()
    : Game([engine = std::mt19937{std::random_device{}()}]() mutable {
        std::uniform_int_distribution<int> draw{
            static_cast<int>(PieceType::kI), static_cast<int>(PieceType::kL)};
        return static_cast<PieceType>(draw(engine));
      }) {}

Game::Game(PieceSource draw_piece)
    : draw_piece_(std::move(draw_piece)),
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
  return std::max(kMinimumDropInterval,
                  kInitialDropInterval - kDropIntervalStep * (level() - 1));
}

void Game::LockAndSpawn() {
  board_.Lock(*active_piece_);
  const int cleared = board_.ClearFullRows();
  score_ += kLineScores[cleared] * level();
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
