#ifndef SOURCE_INCLUDE_TETRIS_GAME_H_
#define SOURCE_INCLUDE_TETRIS_GAME_H_

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>

#include "tetris/board.h"
#include "tetris/tetromino.h"

namespace tetris {

enum class Difficulty { kBaby, kEasy, kNormal, kHard, kHell };

struct GameOptions {
  Difficulty difficulty = Difficulty::kNormal;
  bool show_landing = true;
};

std::chrono::milliseconds DropInterval(Difficulty difficulty, int level);

class Game {
 public:
  using PieceSource = std::function<PieceType()>;

  explicit Game(GameOptions options = {});
  // The supplied source returns a valid piece type each time it is called.
  explicit Game(PieceSource draw_piece, GameOptions options = {});

  // A blocked downward move locks the piece and advances the game.
  // Returns whether the move or lock changed the game.
  bool Move(Direction direction);
  bool RotateClockwise();
  bool HardDrop();
  std::optional<Piece> landing_piece() const;

  GameOptions options() const { return options_; }
  const Board& board() const { return board_; }
  const std::optional<Piece>& active_piece() const { return active_piece_; }
  PieceType next_piece() const { return next_piece_; }
  std::int64_t score() const { return score_; }
  int cleared_rows() const { return cleared_rows_; }
  Board::RowMask last_cleared_rows() const { return last_cleared_rows_; }
  bool is_over() const { return !active_piece_; }
  int level() const;
  std::chrono::milliseconds drop_interval() const;

 private:
  void LockAndSpawn();

  GameOptions options_;
  PieceSource draw_piece_;
  Board board_;
  std::optional<Piece> active_piece_;
  PieceType next_piece_;
  std::int64_t score_ = 0;
  int cleared_rows_ = 0;
  Board::RowMask last_cleared_rows_;
};

}  // namespace tetris

#endif  // SOURCE_INCLUDE_TETRIS_GAME_H_
