#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <utility>

#include "tetris/board.h"
#include "tetris/game.h"
#include "tetris/piece_bag.h"
#include "tetris/session.h"

namespace {

using tetris::Action;
using tetris::Board;
using tetris::Difficulty;
using tetris::Direction;
using tetris::Game;
using tetris::GameOptions;
using tetris::Piece;
using tetris::PieceType;
using tetris::Screen;
using tetris::Session;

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
  Board::RowMask removed;
  REQUIRE(board.ClearFullRows(removed) == 3);
  REQUIRE(removed.count() == 3);
  REQUIRE(removed.test(0) && removed.test(17) && removed.test(19));
  Board::Grid expected{};
  expected[19][5] = PieceType::kO;
  expected[18][1] = PieceType::kT;
  expected[3][9] = PieceType::kL;
  REQUIRE(board.cells() == expected);
  REQUIRE(board.ClearFullRows(removed) == 0);
  REQUIRE(removed.none());
}

void ClearAll() {
  Board::Grid grid{};
  for (int y = 0; y < 20; ++y) FillRow(grid, y);
  Board board(grid);
  REQUIRE(board.ClearFullRows() == 20);
  REQUIRE(board.cells() == Board::Grid{});
}

void DropPieceAt(Game& game, int x) {
  REQUIRE(game.active_piece());
  while (game.active_piece()->x > x) {
    REQUIRE(game.Move(Direction::kLeft));
  }
  while (game.active_piece()->x < x) {
    REQUIRE(game.Move(Direction::kRight));
  }
  for (int step = 0; step <= Board::kHeight; ++step) {
    REQUIRE(game.Move(Direction::kDown));
    if (!game.active_piece() || game.active_piece()->y == 0) {
      return;
    }
  }
  REQUIRE(false);
}

void DropFiveSquares(Game& game) {
  for (int x : {7, -1, 1, 3, 5}) {
    DropPieceAt(game, x);
  }
}

void GameStart() {
  const std::array<PieceType, 7> types{
      PieceType::kI, PieceType::kO, PieceType::kT, PieceType::kS,
      PieceType::kZ, PieceType::kJ, PieceType::kL};
  for (PieceType type : types) {
    int draws = 0;
    Game game([&] { return draws++ == 0 ? type : PieceType::kO; });

    REQUIRE(game.active_piece());
    REQUIRE(SamePiece(*game.active_piece(), {type, 0, 3, 0}));
    REQUIRE(!game.is_over());
    REQUIRE(game.board().cells() == Board::Grid{});
    REQUIRE(game.next_piece() == PieceType::kO);
    REQUIRE(game.next_piece() == PieceType::kO);
    REQUIRE(draws == 2);
    REQUIRE(game.score() == 0);
    REQUIRE(game.cleared_rows() == 0);
    REQUIRE(game.level() == 1);
    REQUIRE(game.drop_interval() == std::chrono::milliseconds(800));
  }

  const Game random_game;
  REQUIRE(random_game.active_piece());
  REQUIRE(std::find(types.begin(), types.end(),
                    random_game.active_piece()->type) != types.end());
  REQUIRE(std::find(types.begin(), types.end(), random_game.next_piece()) !=
          types.end());
}

void GameDropAndLock() {
  const std::array<PieceType, 3> sequence{PieceType::kI, PieceType::kO,
                                          PieceType::kT};
  int draws = 0;
  Game game([&] { return sequence.at(draws++); });

  REQUIRE(game.Move(Direction::kDown));
  REQUIRE(game.active_piece());
  REQUIRE(SamePiece(*game.active_piece(), {PieceType::kI, 0, 3, 1}));
  REQUIRE(game.board().cells() == Board::Grid{});
  REQUIRE(game.next_piece() == PieceType::kO);
  REQUIRE(draws == 2);

  DropPieceAt(game, 3);
  Board::Grid expected{};
  for (int x = 3; x <= 6; ++x) {
    expected[19][x] = PieceType::kI;
  }
  REQUIRE(game.board().cells() == expected);
  REQUIRE(game.active_piece());
  REQUIRE(SamePiece(*game.active_piece(), {PieceType::kO, 0, 3, 0}));
  REQUIRE(game.next_piece() == PieceType::kT);
  REQUIRE(draws == 3);
  REQUIRE(game.score() == 0);
  REQUIRE(game.cleared_rows() == 0);
}

void DropDistance() {
  Board::Grid grid{};
  grid[14][4] = PieceType::kI;
  grid[18][5] = PieceType::kJ;
  const Board board(grid);
  REQUIRE(board.DropDistance({PieceType::kO, 0, 3, 0}) == 12);
  REQUIRE(board.DropDistance({PieceType::kO, 0, 3, 12}) == 0);

  // Compare every orientation at each legal column to a stepwise descent.
  for (const auto type :
       {PieceType::kI, PieceType::kO, PieceType::kT, PieceType::kS,
        PieceType::kZ, PieceType::kJ, PieceType::kL}) {
    for (int rotation = 0; rotation < 4; ++rotation) {
      for (int x = -2; x < Board::kWidth; ++x) {
        Piece piece{type, rotation, x, 0};
        if (!board.CanPlace(piece)) {
          continue;
        }
        const int distance = board.DropDistance(piece);
        while (board.TryMove(piece, Direction::kDown)) {
        }
        REQUIRE(distance == piece.y);
      }
    }
  }
}

void GameHardDrop() {
  Game game([] { return PieceType::kO; });
  for (int x : {-1, 1, 3, 5, 7}) {
    while (game.active_piece()->x > x) {
      REQUIRE(game.Move(Direction::kLeft));
    }
    while (game.active_piece()->x < x) {
      REQUIRE(game.Move(Direction::kRight));
    }
    const auto grid = game.board().cells();
    REQUIRE(game.landing_piece());
    REQUIRE(SamePiece(*game.landing_piece(), {PieceType::kO, 0, x, 18}));
    REQUIRE(game.active_piece()->y == 0);
    REQUIRE(game.board().cells() == grid);
    REQUIRE(game.HardDrop());
    REQUIRE(game.active_piece()->y == 0);
    if (x < 7) {
      REQUIRE(game.board().At(x + 1, 18) == PieceType::kO);
      REQUIRE(game.score() == 0);
    }
  }
  REQUIRE(game.board().cells() == Board::Grid{});
  REQUIRE(game.cleared_rows() == 2);
  REQUIRE(game.score() == 300);
  REQUIRE(game.last_cleared_rows().count() == 2);
  REQUIRE(game.last_cleared_rows().test(18));
  REQUIRE(game.last_cleared_rows().test(19));
  REQUIRE(game.HardDrop());
  REQUIRE(game.last_cleared_rows().none());
  REQUIRE(game.score() == 300);
}

void GamePieceBag() {
  constexpr std::array<PieceType, 7> kTypes{
      PieceType::kI, PieceType::kO, PieceType::kT, PieceType::kS,
      PieceType::kZ, PieceType::kJ, PieceType::kL};
  auto expected = kTypes;
  std::sort(expected.begin(), expected.end());
  tetris::PieceBag bag(42);
  bool shuffled = false;
  for (int refill = 0; refill < 16; ++refill) {
    std::array<PieceType, 7> pieces;
    for (auto& piece : pieces) {
      piece = bag();
    }
    shuffled |= pieces != kTypes;
    std::sort(pieces.begin(), pieces.end());
    REQUIRE(pieces == expected);
  }
  REQUIRE(shuffled);
}

void GameLevelTransition() {
  // Four pairs of rows, then two I pieces and an O for the ninth row.
  Game game([index = 0]() mutable {
    const int draw = index++;
    return draw == 20 || draw == 21 ? PieceType::kI : PieceType::kO;
  });
  for (int pair = 0; pair < 4; ++pair) {
    DropFiveSquares(game);
  }
  DropPieceAt(game, 0);
  DropPieceAt(game, 4);
  DropPieceAt(game, 7);

  REQUIRE(game.cleared_rows() == 9);
  REQUIRE(game.score() == 1300);
  REQUIRE(game.level() == 1);

  // Place the right O first. It sits above the survivor of the single clear.
  DropFiveSquares(game);
  Board::Grid expected{};
  expected[19][8] = expected[19][9] = PieceType::kO;
  REQUIRE(game.board().cells() == expected);
  REQUIRE(game.cleared_rows() == 11);
  REQUIRE(game.score() == 1600);
  REQUIRE(game.level() == 2);
  REQUIRE(game.drop_interval() == std::chrono::milliseconds(740));

  DropFiveSquares(game);
  REQUIRE(game.cleared_rows() == 13);
  REQUIRE(game.score() == 2200);
}

void GameLineScores() {
  Game triple([draw = 0]() mutable {
    return draw++ < 4 ? PieceType::kO : PieceType::kI;
  });
  for (int x : {-1, 1, 3, 5}) {
    DropPieceAt(triple, x);
  }
  DropPieceAt(triple, 0);
  DropPieceAt(triple, 4);
  for (int column : {8, 9}) {
    REQUIRE(triple.RotateClockwise());
    DropPieceAt(triple, column - 2);
  }
  REQUIRE(triple.cleared_rows() == 3);
  REQUIRE(triple.score() == 500);

  Game four([] { return PieceType::kI; });
  for (int column = 0; column < Board::kWidth; ++column) {
    REQUIRE(four.RotateClockwise());
    DropPieceAt(four, column - 2);
  }
  REQUIRE(four.cleared_rows() == 4);
  REQUIRE(four.score() == 800);
  REQUIRE(four.board().cells() == Board::Grid{});
}

void GameDropInterval() {
  Game game([] { return PieceType::kO; });
  for (int pair = 0; pair < 59; ++pair) {
    DropFiveSquares(game);
  }
  REQUIRE(game.cleared_rows() == 118);
  REQUIRE(game.level() == 12);
  REQUIRE(game.drop_interval() == std::chrono::milliseconds(140));

  DropFiveSquares(game);
  REQUIRE(game.cleared_rows() == 120);
  REQUIRE(game.level() == 13);
  REQUIRE(game.drop_interval() == std::chrono::milliseconds(100));

  for (int pair = 0; pair < 5; ++pair) {
    DropFiveSquares(game);
  }
  REQUIRE(game.cleared_rows() == 130);
  REQUIRE(game.level() == 14);
  REQUIRE(game.drop_interval() == std::chrono::milliseconds(100));
}

void GameOptionsAffectSpeedAndScore() {
  using std::chrono::milliseconds;
  const std::array<Difficulty, 5> difficulties = {
      Difficulty::kBaby, Difficulty::kEasy, Difficulty::kNormal,
      Difficulty::kHard, Difficulty::kHell,
  };
  const std::array<int, 5> start_ms{1600, 1120, 800, 560, 320};
  const std::array<int, 5> level_two_ms{1480, 1036, 740, 518, 296};
  const std::array<int, 5> minimum_ms{200, 140, 100, 70, 40};
  for (int i = 0; i < 5; ++i) {
    Game game([] { return PieceType::kO; }, {difficulties[i], false});
    REQUIRE(game.drop_interval() == milliseconds(start_ms[i]));
    REQUIRE(game.landing_piece());
    REQUIRE(game.HardDrop());
    REQUIRE(game.score() == 0);
    Game clears([] { return PieceType::kO; }, {difficulties[i], false});
    for (int pair = 0; pair < 5; ++pair) {
      DropFiveSquares(clears);
    }
    REQUIRE(clears.cleared_rows() == 10);
    REQUIRE(clears.score() == 2250);
    REQUIRE(clears.drop_interval() == milliseconds(level_two_ms[i]));
    DropFiveSquares(clears);
    REQUIRE(clears.score() == 3150);
    REQUIRE(tetris::DropInterval(difficulties[i], 50) ==
            milliseconds(minimum_ms[i]));
  }
}

void SessionNextGameOptions() {
  using std::chrono::milliseconds;
  const Session::Clock::time_point start{};
  Session session;
  session.SetNextGameOptions({Difficulty::kHell, false});
  REQUIRE(session.Advance(Action::kStart, start));
  REQUIRE(session.next_drop() == start + milliseconds(320));
  REQUIRE(!session.game()->options().show_landing);

  const auto initial_y = session.game()->active_piece()->y;
  REQUIRE(!session.Advance(Action::kNone, start + milliseconds(319)));
  REQUIRE(session.Advance(Action::kNone, start + milliseconds(320)));
  REQUIRE(session.game()->active_piece()->y == initial_y + 1);

  session.SetNextGameOptions(GameOptions{Difficulty::kBaby, true});
  REQUIRE(session.Advance(Action::kPause, start + milliseconds(321)));
  REQUIRE(!session.next_drop());
  REQUIRE(!session.Advance(Action::kNone, start + milliseconds(5000)));
  REQUIRE(session.Advance(Action::kPause, start + milliseconds(5000)));
  REQUIRE(session.next_drop() == start + milliseconds(5320));
  REQUIRE(!session.game()->options().show_landing);
  REQUIRE(session.Advance(Action::kRestart, start + milliseconds(5010)));
  REQUIRE(session.next_drop() == start + milliseconds(6610));
  REQUIRE(session.game()->options().show_landing);
}

void SessionSeededGame() {
  const Session::Clock::time_point now{};
  Session first;
  Session second;
  REQUIRE(first.StartChallenge(0, now));
  REQUIRE(second.StartChallenge(0, now));
  REQUIRE(first.challenge_seed() == 0);
  REQUIRE(!first.StartChallenge(42, now));

  const auto initial = first.game()->active_piece()->type;
  const auto next = first.game()->next_piece();
  constexpr std::array<Action, 3> moves{Action::kLeft, Action::kRight,
                                        Action::kNone};
  for (int bag = 0; bag < 2; ++bag) {
    std::set<PieceType> pieces;
    for (int i = 0; i < 7; ++i) {
      REQUIRE(first.screen() == Screen::kRunning);
      REQUIRE(second.screen() == Screen::kRunning);
      const PieceType type = first.game()->active_piece()->type;
      REQUIRE(type == second.game()->active_piece()->type);
      REQUIRE(first.game()->next_piece() == second.game()->next_piece());
      pieces.insert(type);
      const Action move = moves[(bag * 7 + i) % moves.size()];
      for (int step = 0; step < 5; ++step) {
        first.Advance(move, now);
        second.Advance(move, now);
      }
      REQUIRE(first.Advance(Action::kHardDrop, now));
      REQUIRE(second.Advance(Action::kHardDrop, now));
    }
    REQUIRE(pieces.size() == 7);
  }

  REQUIRE(first.Advance(Action::kRestart, now));
  REQUIRE(first.challenge_seed() == 0);
  REQUIRE(first.game()->active_piece()->type == initial);
  REQUIRE(first.game()->next_piece() == next);
  for (int i = 0; i < 20 && first.screen() == Screen::kRunning; ++i) {
    REQUIRE(first.Advance(Action::kHardDrop, now));
  }
  REQUIRE(first.screen() == Screen::kResult);
  REQUIRE(first.Advance(Action::kStart, now));
  REQUIRE(first.game()->active_piece()->type == initial);
  REQUIRE(first.game()->next_piece() == next);

  REQUIRE(first.Advance(Action::kBack, now));
  REQUIRE(!first.challenge_seed());
  REQUIRE(first.Advance(Action::kStart, now));
  REQUIRE(!first.challenge_seed());
  REQUIRE(first.Advance(Action::kBack, now));
  REQUIRE(first.StartChallenge(UINT32_MAX, now));
  REQUIRE(first.challenge_seed() == UINT32_MAX);
}

void GameOver() {
  int draws = 0;
  Game game([&] {
    ++draws;
    return PieceType::kO;
  });
  DropFiveSquares(game);
  for (int piece = 0; piece < 10; ++piece) {
    REQUIRE(!game.is_over());
    DropPieceAt(game, 3);
  }
  REQUIRE(game.is_over());
  REQUIRE(!game.active_piece());
  Board::Grid expected{};
  for (auto& row : expected) {
    row[4] = row[5] = PieceType::kO;
  }
  REQUIRE(game.board().cells() == expected);
  REQUIRE(game.score() == 300);
  REQUIRE(game.cleared_rows() == 2);

  const int stopped_draws = draws;
  REQUIRE(!game.Move(Direction::kDown));
  REQUIRE(!game.Move(Direction::kLeft));
  REQUIRE(!game.RotateClockwise());
  REQUIRE(!game.landing_piece());
  REQUIRE(!game.HardDrop());
  REQUIRE(game.board().cells() == expected);
  REQUIRE(game.score() == 300);
  REQUIRE(game.cleared_rows() == 2);
  REQUIRE(draws == stopped_draws);
}

void SessionPauseAndResume() {
  using namespace std::chrono_literals;
  const Session::Clock::time_point start{};
  Session session;
  REQUIRE(session.screen() == Screen::kMenu);
  REQUIRE(!session.next_drop());
  REQUIRE(session.Advance(Action::kStart, start));
  REQUIRE(!session.Advance(Action::kNone, start + 799ms));
  REQUIRE(session.Advance(Action::kNone, start + 800ms));
  const Piece before_pause = *session.game()->active_piece();
  REQUIRE(before_pause.y == 1);

  REQUIRE(session.Advance(Action::kPause, start + 900ms));
  REQUIRE(session.screen() == Screen::kPaused);
  REQUIRE(!session.next_drop());
  REQUIRE(!session.Advance(Action::kDown, start + 10s));
  REQUIRE(SamePiece(*session.game()->active_piece(), before_pause));

  REQUIRE(session.Advance(Action::kPause, start + 10s));
  REQUIRE(session.screen() == Screen::kRunning);
  REQUIRE(session.next_drop() == start + 10s + 800ms);
  REQUIRE(!session.Advance(Action::kNone, start + 10s + 799ms));
  REQUIRE(session.Advance(Action::kNone, start + 10s + 800ms));
  REQUIRE(session.game()->active_piece()->y == 2);
}

void SessionMergesDrops() {
  using namespace std::chrono_literals;
  const Session::Clock::time_point start{};
  Session session;
  REQUIRE(session.Advance(Action::kStart, start));

  REQUIRE(session.Advance(Action::kDown, start + 800ms));
  REQUIRE(session.game()->active_piece()->y == 1);
  REQUIRE(session.next_drop() == start + 1600ms);
  REQUIRE(session.Advance(Action::kRight, start + 900ms));
  REQUIRE(session.game()->active_piece()->x == 4);
  REQUIRE(session.next_drop() == start + 1600ms);

  REQUIRE(!session.Advance(Action::kNone, start + 1599ms));
  REQUIRE(session.Advance(Action::kNone, start + 1600ms));
  REQUIRE(session.game()->active_piece()->y == 2);
}

void SessionHardDrop() {
  using namespace std::chrono_literals;
  const Session::Clock::time_point start{};
  Session session;
  REQUIRE(!session.Advance(Action::kHardDrop, start));
  REQUIRE(session.Advance(Action::kStart, start));
  REQUIRE(session.Advance(Action::kPause, start));
  REQUIRE(!session.Advance(Action::kHardDrop, start + 1s));
  REQUIRE(session.game()->board().cells() == Board::Grid{});
  REQUIRE(session.Advance(Action::kPause, start + 1s));

  const PieceType next = session.game()->next_piece();
  REQUIRE(session.Advance(Action::kHardDrop, start + 1800ms));
  REQUIRE(session.game()->board().cells() != Board::Grid{});
  REQUIRE(SamePiece(*session.game()->active_piece(), {next, 0, 3, 0}));
  REQUIRE(session.next_drop() == start + 2600ms);

  for (int step = 0;
       step < Board::kHeight && session.screen() == Screen::kRunning; ++step) {
    REQUIRE(session.Advance(Action::kHardDrop, start + 1800ms));
  }
  REQUIRE(session.screen() == Screen::kResult);
  REQUIRE(!session.next_drop());
  REQUIRE(!session.Advance(Action::kHardDrop, start + 3s));
}

void SessionRestartAndExit() {
  using namespace std::chrono_literals;
  const Session::Clock::time_point start{};
  Session session;
  REQUIRE(session.Advance(Action::kStart, start));
  REQUIRE(session.Advance(Action::kDown, start));
  REQUIRE(session.Advance(Action::kLeft, start));
  REQUIRE(session.Advance(Action::kPause, start));

  REQUIRE(session.Advance(Action::kRestart, start + 5s));
  REQUIRE(session.screen() == Screen::kRunning);
  REQUIRE(session.game()->active_piece()->x == 3);
  REQUIRE(session.game()->active_piece()->y == 0);
  REQUIRE(session.game()->board().cells() == Board::Grid{});
  REQUIRE(session.game()->score() == 0);
  REQUIRE(session.next_drop() == start + 5s + 800ms);
  REQUIRE(!session.Advance(Action::kQuit, start + 5s));

  REQUIRE(session.Advance(Action::kBack, start + 5s));
  REQUIRE(session.screen() == Screen::kMenu);
  REQUIRE(session.game() == nullptr);
  REQUIRE(!session.next_drop());
  REQUIRE(session.Advance(Action::kQuit, start + 5s));
  REQUIRE(session.screen() == Screen::kExit);
}

void SessionResult() {
  const Session::Clock::time_point now{};
  Session session;
  REQUIRE(session.Advance(Action::kStart, now));
  for (int step = 0; step < 400 && session.screen() == Screen::kRunning;
       ++step) {
    REQUIRE(session.Advance(Action::kDown, now));
  }
  REQUIRE(session.screen() == Screen::kResult);
  REQUIRE(!session.next_drop());
  const auto final_board = session.game()->board().cells();
  const auto final_score = session.game()->score();
  REQUIRE(!session.Advance(Action::kDown, now));
  REQUIRE(session.game()->board().cells() == final_board);

  REQUIRE(session.Advance(Action::kBack, now));
  REQUIRE(session.screen() == Screen::kMenu);
  REQUIRE(session.game()->board().cells() == final_board);
  REQUIRE(session.game()->score() == final_score);

  REQUIRE(session.Advance(Action::kStart, now));
  REQUIRE(session.screen() == Screen::kRunning);
  REQUIRE(session.game()->board().cells() == Board::Grid{});
  REQUIRE(session.game()->score() == 0);
}

}  // namespace

int main(int argc, char** argv) {
  struct TestCase {
    const char* name;
    void (*run)();
  };
  const std::array<TestCase, 29> kCases{{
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
      {"drop_distance", DropDistance},
      {"game_start", GameStart},
      {"game_drop_and_lock", GameDropAndLock},
      {"game_hard_drop", GameHardDrop},
      {"game_piece_bag", GamePieceBag},
      {"game_level_transition", GameLevelTransition},
      {"game_line_scores", GameLineScores},
      {"game_drop_interval", GameDropInterval},
      {"game_options", GameOptionsAffectSpeedAndScore},
      {"game_spawn_blocked", GameOver},
      {"session_pause", SessionPauseAndResume},
      {"session_options", SessionNextGameOptions},
      {"session_seeded_game", SessionSeededGame},
      {"session_combined_drop", SessionMergesDrops},
      {"session_hard_drop", SessionHardDrop},
      {"session_restart_exit", SessionRestartAndExit},
      {"session_result", SessionResult},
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
