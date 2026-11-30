#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>

#include "tetris/score_storage.h"

namespace {

namespace fs = std::filesystem;
using tetris::ScoreSaveError;
using tetris::ScoreStatus;
using tetris::ScoreStorage;

#define REQUIRE(condition)                                        \
  do {                                                            \
    if (!(condition)) {                                           \
      std::cerr << #condition << " at line " << __LINE__ << '\n'; \
      std::exit(EXIT_FAILURE);                                    \
    }                                                             \
  } while (false)

class ScoreFixture {
 public:
  ScoreFixture()
      : root_(fs::current_path() /
              ("score-test-" + std::to_string(GetCurrentProcessId()) + "-" +
               std::to_string(GetTickCount64()))) {
    REQUIRE(fs::create_directory(root_));
  }

  ~ScoreFixture() {
    std::error_code error;
    fs::remove(file(), error);
    fs::remove(file().wstring() + L".tmp", error);
    fs::remove(file().wstring() + L".lock", error);
    fs::remove(file().parent_path(), error);
    fs::remove(root_, error);
  }

  fs::path file() const { return root_ / "CourseTetris" / "highscore.txt"; }

 private:
  fs::path root_;
};

void WriteFileContent(const fs::path& path, std::string_view bytes) {
  std::ofstream output(path, std::ios::binary);
  output << bytes;
  output.close();
  REQUIRE(output);
}

std::string ReadFileContent(const fs::path& path) {
  std::ifstream input(path, std::ios::binary);
  REQUIRE(input);
  return {std::istreambuf_iterator<char>(input),
          std::istreambuf_iterator<char>()};
}

void Load() {
  ScoreFixture fixture;
  const fs::path path = fixture.file();
  const ScoreStorage missing(path);
  REQUIRE(missing.record().status == ScoreStatus::kMissing);
  REQUIRE(missing.record().value == 0);
  REQUIRE(!fs::exists(path.parent_path()));

  REQUIRE(fs::create_directory(path.parent_path()));
  WriteFileContent(path, "0");
  const ScoreStorage zero(path);
  REQUIRE(zero.record().status == ScoreStatus::kLoaded);
  REQUIRE(zero.record().value == 0);
  WriteFileContent(path, "9223372036854775807\r\n");
  const ScoreStorage maximum(path);
  REQUIRE(maximum.record().status == ScoreStatus::kLoaded);
  REQUIRE(maximum.record().value == INT64_MAX);

  for (std::string_view invalid :
       {"", "-0", "12x", "100\n200\n", "9223372036854775808", " 100"}) {
    WriteFileContent(path, invalid);
    const ScoreStorage corrupt(path);
    REQUIRE(corrupt.record().status == ScoreStatus::kInvalid);
    REQUIRE(corrupt.record().value == 0);
  }
  WriteFileContent(path, std::string_view("2\0", 2));
  const ScoreStorage binary(path);
  REQUIRE(binary.record().status == ScoreStatus::kInvalid);

  const HANDLE exclusive = CreateFileW(path.c_str(), GENERIC_READ, 0, nullptr,
                                       OPEN_EXISTING, 0, nullptr);
  REQUIRE(exclusive != INVALID_HANDLE_VALUE);
  ScoreStorage unreadable(path);
  REQUIRE(unreadable.record().status == ScoreStatus::kReadError);
  REQUIRE(unreadable.record().value == 0);
  REQUIRE(unreadable.Update(100) == ScoreSaveError::kRead);
  REQUIRE(CloseHandle(exclusive));
  REQUIRE(ReadFileContent(path) == std::string_view("2\0", 2));
}

void Update() {
  ScoreFixture fixture;
  const fs::path path = fixture.file();
  ScoreStorage score(path);
  REQUIRE(score.Update(0) == ScoreSaveError::kNone);
  REQUIRE(!fs::exists(path.parent_path()));
  REQUIRE(score.Update(100) == ScoreSaveError::kNone);
  REQUIRE(ReadFileContent(path) == "100\n");
  REQUIRE(score.record().value == 100);
  REQUIRE(score.record().status == ScoreStatus::kLoaded);
  REQUIRE(ScoreStorage(path).record().value == 100);

  WriteFileContent(path, "0200\r\n");
  ScoreStorage reloaded(path);
  REQUIRE(reloaded.Update(200) == ScoreSaveError::kNone);
  REQUIRE(reloaded.Update(100) == ScoreSaveError::kNone);
  REQUIRE(ReadFileContent(path) == "0200\r\n");

  WriteFileContent(path, "damaged");
  ScoreStorage repair(path);
  REQUIRE(repair.record().status == ScoreStatus::kInvalid);
  REQUIRE(repair.Update(100) == ScoreSaveError::kNone);
  REQUIRE(ReadFileContent(path) == "100\n");
  REQUIRE(!fs::exists(path.wstring() + L".tmp"));
  REQUIRE(!fs::exists(path.wstring() + L".lock"));
}

void ReplaceFailure() {
  ScoreFixture fixture;
  const fs::path path = fixture.file();
  ScoreStorage score(path);
  REQUIRE(score.Update(100) == ScoreSaveError::kNone);

  const HANDLE reader = CreateFileW(path.c_str(), GENERIC_READ,
                                     FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                     0, nullptr);
  REQUIRE(reader != INVALID_HANDLE_VALUE);
  REQUIRE(score.Update(200) == ScoreSaveError::kReplace);
  REQUIRE(score.record().value == 100);
  REQUIRE(ReadFileContent(path) == "100\n");
  REQUIRE(!fs::exists(path.wstring() + L".tmp"));
  REQUIRE(!fs::exists(path.wstring() + L".lock"));
  REQUIRE(CloseHandle(reader));

  const fs::path blocked_temporary = path.wstring() + L".tmp";
  REQUIRE(fs::create_directory(blocked_temporary));
  REQUIRE(score.Update(200) == ScoreSaveError::kWrite);
  REQUIRE(score.record().value == 100);
  REQUIRE(ReadFileContent(path) == "100\n");
  REQUIRE(fs::remove(blocked_temporary));

  REQUIRE(score.Update(200) == ScoreSaveError::kNone);
  REQUIRE(ReadFileContent(path) == "200\n");
}

void ConcurrentUpdate() {
  ScoreFixture fixture;
  const fs::path path = fixture.file();
  ScoreStorage first(path);
  ScoreStorage second(path);
  REQUIRE(first.Update(200) == ScoreSaveError::kNone);
  REQUIRE(second.Update(100) == ScoreSaveError::kNone);
  REQUIRE(second.record().value == 200);
  REQUIRE(ReadFileContent(path) == "200\n");

  const fs::path lock_file = path.wstring() + L".lock";
  const HANDLE lock =
      CreateFileW(lock_file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                  FILE_FLAG_DELETE_ON_CLOSE, nullptr);
  REQUIRE(lock != INVALID_HANDLE_VALUE);
  REQUIRE(second.Update(300) == ScoreSaveError::kLock);
  REQUIRE(ReadFileContent(path) == "200\n");
  REQUIRE(CloseHandle(lock));
  REQUIRE(second.Update(300) == ScoreSaveError::kNone);
  REQUIRE(ReadFileContent(path) == "300\n");
}

void InvalidDirectory() {
  ScoreStorage unavailable(fs::path{});
  REQUIRE(unavailable.record().status == ScoreStatus::kReadError);
  REQUIRE(unavailable.Update(100) == ScoreSaveError::kDirectory);

  ScoreFixture fixture;
  const fs::path path = fixture.file();
  WriteFileContent(path.parent_path(), "not a directory");
  ScoreStorage blocked(path);
  REQUIRE(blocked.Update(100) == ScoreSaveError::kDirectory);
  REQUIRE(ReadFileContent(path.parent_path()) == "not a directory");
}

}  // namespace

int main(int argc, char** argv) {
  REQUIRE(argc == 2);
  const std::string_view test = argv[1];
  if (test == "load") {
    Load();
  } else if (test == "update") {
    Update();
  } else if (test == "replace_failure") {
    ReplaceFailure();
  } else if (test == "concurrent_update") {
    ConcurrentUpdate();
  } else if (test == "invalid_directory") {
    InvalidDirectory();
  } else {
    REQUIRE(false);
  }
  std::cout << "PASS " << test << '\n';
}
