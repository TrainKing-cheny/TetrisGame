#include <iostream>

#include "tetris/board.h"

namespace {

void PrintBoard(const tetris::Board& board) {
  std::cout << "+----------+\n";
  for (int y = 0; y < tetris::Board::kHeight; ++y) {
    std::cout << '|';
    for (int x = 0; x < tetris::Board::kWidth; ++x) {
      std::cout << (board.At(x, y) ? '#' : '.');
    }
    std::cout << "|\n";
  }
  std::cout << "+----------+\n";
}

}  // namespace

int main() {
  tetris::Board::Grid cells{};
  cells[19].fill(tetris::PieceType::kJ);
  for (int x = 3; x < 7; ++x) {
    cells[19][x].reset();
  }
  cells[18][1] = tetris::PieceType::kO;
  tetris::Board board(cells);

  std::cout << "Core demo: fill the bottom gap with an I piece.\n";
  PrintBoard(board);
  if (!board.Lock({tetris::PieceType::kI, 0, 3, 18})) {
    return 1;
  }
  const int cleared = board.ClearFullRows();
  std::cout << "Cleared rows: " << cleared << '\n';
  PrintBoard(board);
  return cleared == 1 ? 0 : 1;
}
