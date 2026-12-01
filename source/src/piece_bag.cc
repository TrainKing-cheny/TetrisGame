#include "tetris/piece_bag.h"

#include <algorithm>

namespace tetris {

PieceBag::PieceBag(std::mt19937::result_type seed) : engine_(seed) {}

PieceType PieceBag::operator()() {
  if (next_ == pieces_.size()) {
    std::shuffle(pieces_.begin(), pieces_.end(), engine_);
    next_ = 0;
  }
  return pieces_[next_++];
}

}  // namespace tetris
