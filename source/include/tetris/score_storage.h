#ifndef SOURCE_INCLUDE_TETRIS_SCORE_STORAGE_H_
#define SOURCE_INCLUDE_TETRIS_SCORE_STORAGE_H_

#include <cstdint>
#include <filesystem>

namespace tetris {

enum class ScoreStatus { kMissing, kLoaded, kInvalid, kReadError };
enum class ScoreSaveError {
  kNone,
  kDirectory,
  kLock,
  kRead,
  kWrite,
  kReplace,
};

struct ScoreRecord {
  ScoreStatus status;
  std::int64_t value = 0;
};

class ScoreStorage {
 public:
  ScoreStorage();
  explicit ScoreStorage(std::filesystem::path file);

  const ScoreRecord& record() const { return record_; }
  // Call once when a game is completed. Ties and lower scores are skipped.
  ScoreSaveError Update(std::int64_t score);

 private:
  std::filesystem::path file_;
  ScoreRecord record_;
};

}  // namespace tetris

#endif  // SOURCE_INCLUDE_TETRIS_SCORE_STORAGE_H_
