#ifndef SOURCE_INCLUDE_TETRIS_BOARD_H_
#define SOURCE_INCLUDE_TETRIS_BOARD_H_

#include <array>
#include <bitset>
#include <optional>

#include "tetris/tetromino.h"

namespace tetris {

// Holds locked cells only. The falling piece is owned by the game layer.
class Board {
 public:
  static constexpr int kWidth = 10;
  static constexpr int kHeight = 20;
  using Cell = std::optional<PieceType>;
  using Row = std::array<Cell, kWidth>;
  using Grid = std::array<Row, kHeight>;
  using RowMask = std::bitset<kHeight>;

  Board() = default;
  explicit Board(Grid cells);

  // Callers provide coordinates inside the board.
  Cell At(int x, int y) const;
  const Grid& cells() const { return cells_; }
  bool CanPlace(const Piece& piece) const;
  // Returns the distance to the first obstruction below a placeable piece.
  int DropDistance(const Piece& piece) const;
  // On failure neither the piece nor the board is changed.
  bool TryMove(Piece& piece, Direction direction) const;
  bool TryRotateClockwise(Piece& piece) const;
  bool Lock(const Piece& piece);
  // Remove all full rows together, preserving the order of surviving rows.
  int ClearFullRows();
  // Reports original row indices before the board is compacted.
  int ClearFullRows(RowMask& removed);

 private:
  Grid cells_{};
};

}  // namespace tetris

#endif  // SOURCE_INCLUDE_TETRIS_BOARD_H_
