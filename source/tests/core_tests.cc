#include <array>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <utility>

#include "tetris/board.h"

namespace {

using tetris::Board;
using tetris::Direction;
using tetris::Piece;
using tetris::PieceType;

#define REQUIRE(condition)                                        \
  do {                                                            \
    if (!(condition)) {                                           \
      std::cerr << #condition << " at line " << __LINE__ << '\n'; \
      std::exit(EXIT_FAILURE);                                    \
    }                                                             \
  } while (false)

using Coordinates = std::set<std::pair<int, int>>;

Coordinates Cells(PieceType type, int rotation) {
  Coordinates result;
  for (auto p : tetris::LocalCells(type, rotation)) {
    result.emplace(p.x, p.y);
  }
  return result;
}

bool SamePiece(const Piece& a, const Piece& b) {
  return a.type == b.type && a.rotation == b.rotation && a.x == b.x &&
         a.y == b.y;
}

void FillRow(Board::Grid& grid, int row, PieceType type = PieceType::kI) {
  grid[row].fill(type);
}

void Shapes() {
  // Expected coordinates are fixtures, independently written from the rules.
  const std::array<Coordinates, 7> expected{{
      {{0, 1}, {1, 1}, {2, 1}, {3, 1}},
      {{1, 0}, {2, 0}, {1, 1}, {2, 1}},
      {{1, 0}, {0, 1}, {1, 1}, {2, 1}},
      {{1, 0}, {2, 0}, {0, 1}, {1, 1}},
      {{0, 0}, {1, 0}, {1, 1}, {2, 1}},
      {{0, 0}, {0, 1}, {1, 1}, {2, 1}},
      {{2, 0}, {0, 1}, {1, 1}, {2, 1}},
  }};
  for (int type = 0; type < 7; ++type) {
    REQUIRE(Cells(static_cast<PieceType>(type), 0) == expected[type]);
  }
}

void Rotations() {
  const Coordinates vertical_i{{2, 0}, {2, 1}, {2, 2}, {2, 3}};
  const Coordinates right_t{{1, 0}, {1, 1}, {2, 1}, {1, 2}};
  REQUIRE(Cells(PieceType::kI, 1) == vertical_i);
  REQUIRE(Cells(PieceType::kT, 1) == right_t);
  for (int type = 0; type < 7; ++type) {
    const auto t = static_cast<PieceType>(type);
    for (int r = 0; r < 4; ++r) {
      REQUIRE(Cells(t, r).size() == 4);
      REQUIRE(Cells(t, r) == Cells(t, r + 4));
    }
  }
  REQUIRE(Cells(PieceType::kO, 0) == Cells(PieceType::kO, 1));
}

void Boundaries() {
  Board board;
  REQUIRE(board.CanPlace({PieceType::kI, 0, 0, 0}));
  REQUIRE(board.CanPlace({PieceType::kI, 0, 6, 18}));
  REQUIRE(!board.CanPlace({PieceType::kI, 0, 7, 18}));
  REQUIRE(!board.CanPlace({PieceType::kI, 0, -1, 0}));
  REQUIRE(!board.CanPlace({PieceType::kI, 0, 0, 19}));
  REQUIRE(!board.CanPlace({PieceType::kO, 0, 0, -1}));
  // Empty padding may extend outside; only the four occupied cells matter.
  REQUIRE(board.CanPlace({PieceType::kO, 0, -1, 0}));
}

void Collisions() {
  Board::Grid grid{};
  grid[1][4] = PieceType::kZ;
  Board board(grid);
  REQUIRE(!board.CanPlace({PieceType::kT, 0, 3, 0}));
  REQUIRE(board.CanPlace({PieceType::kT, 0, 0, 0}));
  REQUIRE(board.cells() == grid);
}

void Movement() {
  Board board;
  Piece piece{PieceType::kI, 0, 0, 0};
  const auto initial = piece;
  REQUIRE(!board.TryMove(piece, Direction::kLeft));
  REQUIRE(SamePiece(piece, initial));
  for (int x = 0; x < 6; ++x) {
    REQUIRE(board.TryMove(piece, Direction::kRight));
  }
  for (int y = 0; y < 18; ++y) {
    REQUIRE(board.TryMove(piece, Direction::kDown));
  }
  REQUIRE(piece.x == 6 && piece.y == 18);
  const auto bottom = piece;
  REQUIRE(!board.TryMove(piece, Direction::kDown));
  REQUIRE(SamePiece(piece, bottom));
  REQUIRE(board.cells() == Board::Grid{});
}

void RotationRejection() {
  Board board;
  Piece piece{PieceType::kI, 1, -2, 0};
  REQUIRE(board.CanPlace(piece));
  const auto before = piece;
  REQUIRE(!board.TryRotateClockwise(piece));
  REQUIRE(SamePiece(piece, before));
  Piece middle{PieceType::kT, 0, 3, 4};
  REQUIRE(board.TryRotateClockwise(middle));
  REQUIRE(middle.rotation == 1 && middle.x == 3 && middle.y == 4);
  Board::Grid grid{};
  grid[2][4] = PieceType::kJ;
  Board blocked(grid);
  Piece t{PieceType::kT, 0, 3, 0};
  REQUIRE(blocked.CanPlace(t));
  const auto original = t;
  REQUIRE(!blocked.TryRotateClockwise(t));
  REQUIRE(SamePiece(t, original));
  REQUIRE(blocked.cells() == grid);
}

void LockAtomic() {
  Board board;
  const Piece piece{PieceType::kO, 0, 3, 18};
  REQUIRE(board.Lock(piece));
  Board::Grid expected{};
  expected[18][4] = expected[18][5] = PieceType::kO;
  expected[19][4] = expected[19][5] = PieceType::kO;
  REQUIRE(board.cells() == expected);
  REQUIRE(!board.Lock(piece));
  REQUIRE(board.cells() == expected);
  REQUIRE(!board.Lock({PieceType::kI, 0, 7, 16}));
  REQUIRE(board.cells() == expected);
}

void ClearNone() {
  Board::Grid grid{};
  grid[19][0] = PieceType::kJ;
  grid[0][9] = PieceType::kL;
  Board board(grid);
  REQUIRE(board.ClearFullRows() == 0);
  REQUIRE(board.cells() == grid);
}

void ClearSingle() {
  Board::Grid grid{};
  FillRow(grid, 19);
  grid[18][3] = PieceType::kT;
  grid[0][7] = PieceType::kL;
  Board board(grid);
  REQUIRE(board.ClearFullRows() == 1);
  Board::Grid expected{};
  expected[19][3] = PieceType::kT;
  expected[1][7] = PieceType::kL;
  REQUIRE(board.cells() == expected);
  REQUIRE(board.ClearFullRows() == 0);
}

void ClearConsecutive() {
  for (int count = 2; count <= 4; ++count) {
    Board::Grid grid{};
    for (int y = 20 - count; y < 20; ++y) FillRow(grid, y);
    grid[19 - count][2] = PieceType::kS;
    grid[0][8] = PieceType::kZ;
    Board board(grid);
    REQUIRE(board.ClearFullRows() == count);
    Board::Grid expected{};
    expected[19][2] = PieceType::kS;
    expected[count][8] = PieceType::kZ;
    REQUIRE(board.cells() == expected);
  }
}

void ClearSeparatedTop() {
  Board::Grid grid{};
  FillRow(grid, 0);
  FillRow(grid, 17);
  FillRow(grid, 19);
  grid[18][5] = PieceType::kO;
  grid[16][1] = PieceType::kT;
  grid[1][9] = PieceType::kL;
  Board board(grid);
  REQUIRE(board.ClearFullRows() == 3);
  Board::Grid expected{};
  expected[19][5] = PieceType::kO;
  expected[18][1] = PieceType::kT;
  expected[3][9] = PieceType::kL;
  REQUIRE(board.cells() == expected);
}

void ClearAll() {
  Board::Grid grid{};
  for (int y = 0; y < 20; ++y) FillRow(grid, y);
  Board board(grid);
  REQUIRE(board.ClearFullRows() == 20);
  REQUIRE(board.cells() == Board::Grid{});
}

}  // namespace

int main(int argc, char** argv) {
  struct TestCase {
    const char* name;
    void (*run)();
  };
  const std::array<TestCase, 12> kCases{{
      {"shapes", Shapes},
      {"rotations", Rotations},
      {"boundaries", Boundaries},
      {"collisions", Collisions},
      {"movement", Movement},
      {"rotation_rejection", RotationRejection},
      {"lock_atomic", LockAtomic},
      {"clear_none", ClearNone},
      {"clear_single", ClearSingle},
      {"clear_consecutive", ClearConsecutive},
      {"clear_separated_top", ClearSeparatedTop},
      {"clear_all", ClearAll},
  }};
  int executed = 0;
  for (const auto& test : kCases) {
    if (argc > 1 && std::string(test.name) != argv[1]) continue;
    ++executed;
    test.run();
    std::cout << "PASS " << test.name << '\n';
  }
  if (executed == 0) {
    std::cerr << "Unknown test case\n";
    return 2;
  }
  return 0;
}
