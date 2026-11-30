#ifndef SOURCE_INCLUDE_TETRIS_TETROMINO_H_
#define SOURCE_INCLUDE_TETRIS_TETROMINO_H_

#include <array>

namespace tetris {

enum class PieceType { kI, kO, kT, kS, kZ, kJ, kL };
enum class Direction { kLeft, kRight, kDown };

struct Point {
  int x;
  int y;
};

struct Piece {
  PieceType type = PieceType::kT;
  int rotation = 0;
  int x = 3;
  int y = 0;
};

// Return four local cells. O stays fixed; I rotates in a 4x4 box,
// while the other pieces rotate in a 3x3 box. No wall kicks are applied.
// Callers provide a valid PieceType and a nonnegative rotation.
std::array<Point, 4> LocalCells(PieceType type, int rotation);

}  // namespace tetris

#endif  // SOURCE_INCLUDE_TETRIS_TETROMINO_H_
