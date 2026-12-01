#include "tetris/board.h"

#include <algorithm>
#include <utility>

namespace tetris {

Board::Board(Grid cells) : cells_(std::move(cells)) {}

Board::Cell Board::At(int x, int y) const { return cells_[y][x]; }

bool Board::CanPlace(const Piece& piece) const {
  for (const auto& cell : LocalCells(piece.type, piece.rotation)) {
    const int x = piece.x + cell.x;
    const int y = piece.y + cell.y;
    if (x < 0 || x >= kWidth || y < 0 || y >= kHeight || cells_[y][x]) {
      return false;
    }
  }
  return true;
}

int Board::DropDistance(const Piece& piece) const {
  int distance = kHeight;
  for (const auto& cell : LocalCells(piece.type, piece.rotation)) {
    const int x = piece.x + cell.x;
    const int y = piece.y + cell.y;
    int clear = 0;
    while (clear < distance && y + clear + 1 < kHeight &&
           !cells_[y + clear + 1][x]) {
      ++clear;
    }
    distance = clear;
  }
  return distance;
}

bool Board::TryMove(Piece& piece, Direction direction) const {
  Piece candidate = piece;
  switch (direction) {
    case Direction::kLeft:
      --candidate.x;
      break;
    case Direction::kRight:
      ++candidate.x;
      break;
    case Direction::kDown:
      ++candidate.y;
      break;
  }
  if (!CanPlace(candidate)) {
    return false;
  }
  piece = candidate;
  return true;
}

bool Board::TryRotateClockwise(Piece& piece) const {
  Piece candidate = piece;
  candidate.rotation = (candidate.rotation + 1) % 4;
  if (!CanPlace(candidate)) {
    return false;
  }
  piece = candidate;
  return true;
}

bool Board::Lock(const Piece& piece) {
  if (!CanPlace(piece)) {
    return false;
  }
  for (const auto& cell : LocalCells(piece.type, piece.rotation)) {
    cells_[piece.y + cell.y][piece.x + cell.x] = piece.type;
  }
  return true;
}

int Board::ClearFullRows() {
  RowMask removed;
  return ClearFullRows(removed);
}

int Board::ClearFullRows(RowMask& removed) {
  removed.reset();
  int write_row = kHeight - 1;
  for (int read_row = kHeight - 1; read_row >= 0; --read_row) {
    const bool full =
        std::all_of(cells_[read_row].begin(), cells_[read_row].end(),
                    [](const Cell& cell) { return cell.has_value(); });
    if (full) {
      removed.set(read_row);
    } else {
      cells_[write_row--] = cells_[read_row];
    }
  }
  const int cleared = write_row + 1;
  while (write_row >= 0) {
    cells_[write_row--] = Row{};
  }
  return cleared;
}

}  // namespace tetris
