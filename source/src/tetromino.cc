#include "tetris/tetromino.h"

#include <array>
#include <cstddef>

namespace tetris {
namespace {

constexpr std::array<std::array<Point, 4>, 7> kShapes{{
    {{{0, 1}, {1, 1}, {2, 1}, {3, 1}}},  // I
    {{{1, 0}, {2, 0}, {1, 1}, {2, 1}}},  // O
    {{{1, 0}, {0, 1}, {1, 1}, {2, 1}}},  // T
    {{{1, 0}, {2, 0}, {0, 1}, {1, 1}}},  // S
    {{{0, 0}, {1, 0}, {1, 1}, {2, 1}}},  // Z
    {{{0, 0}, {0, 1}, {1, 1}, {2, 1}}},  // J
    {{{2, 0}, {0, 1}, {1, 1}, {2, 1}}},  // L
}};

}  // namespace

std::array<Point, 4> LocalCells(PieceType type, int rotation) {
  auto cells = kShapes[static_cast<std::size_t>(type)];
  if (type == PieceType::kO) {
    return cells;
  }
  const int edge = type == PieceType::kI ? 3 : 2;
  for (int turn = 0; turn < rotation % 4; ++turn) {
    for (auto& cell : cells) {
      cell = {edge - cell.y, cell.x};
    }
  }
  return cells;
}

}  // namespace tetris
