#ifndef SOURCE_INCLUDE_TETRIS_PIECE_BAG_H_
#define SOURCE_INCLUDE_TETRIS_PIECE_BAG_H_

#include <array>
#include <cstddef>
#include <random>

#include "tetris/tetromino.h"

namespace tetris {

class PieceBag {
 public:
  explicit PieceBag(std::mt19937::result_type seed);
  PieceType operator()();

 private:
  std::mt19937 engine_;
  std::array<PieceType, 7> pieces_{PieceType::kI, PieceType::kO, PieceType::kT,
                                   PieceType::kS, PieceType::kZ, PieceType::kJ,
                                   PieceType::kL};
  std::size_t next_ = pieces_.size();
};

}  // namespace tetris

#endif  // SOURCE_INCLUDE_TETRIS_PIECE_BAG_H_
