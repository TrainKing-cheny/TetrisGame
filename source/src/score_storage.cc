#include "tetris/score_storage.h"

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <array>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace tetris {
namespace {

namespace fs = std::filesystem;

class FileHandle {
 public:
  explicit FileHandle(HANDLE handle) : handle_(handle) {}
  FileHandle(const FileHandle&) = delete;
  FileHandle& operator=(const FileHandle&) = delete;
  ~FileHandle() {
    if (*this) {
      CloseHandle(handle_);
    }
  }

  explicit operator bool() const { return handle_ != INVALID_HANDLE_VALUE; }
  HANDLE get() const { return handle_; }

 private:
  HANDLE handle_;
};

fs::path LocalScorePath() {
  constexpr wchar_t kLocalAppData[] = L"LOCALAPPDATA";
  const DWORD capacity = GetEnvironmentVariableW(kLocalAppData, nullptr, 0);
  if (capacity == 0) {
    return {};
  }
  std::wstring local_data(capacity, L'\0');
  const DWORD length =
      GetEnvironmentVariableW(kLocalAppData, local_data.data(), capacity);
  if (length == 0 || length >= capacity) {
    return {};
  }
  local_data.resize(length);
  const fs::path root(local_data);
  if (!root.is_absolute()) {
    return {};
  }
  return root / L"CourseTetris" / L"highscore.txt";
}

ScoreRecord ReadScore(const fs::path& path) {
  if (path.empty()) {
    return {ScoreStatus::kReadError};
  }
  const FileHandle input(CreateFileW(path.c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, 0, nullptr));
  if (!input) {
    const DWORD error = GetLastError();
    return {error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
                ? ScoreStatus::kMissing
                : ScoreStatus::kReadError};
  }

  // A signed 64-bit score has at most 19 digits. Allow CRLF and one extra byte
  // to detect oversized files without allocating based on their size.
  std::array<char, 22> buffer{};
  DWORD count = 0;
  const auto capacity = static_cast<DWORD>(buffer.size());
  if (!ReadFile(input.get(), buffer.data(), capacity, &count, nullptr)) {
    return {ScoreStatus::kReadError};
  }
  if (count == capacity) {
    return {ScoreStatus::kInvalid};
  }
  std::string_view digits(buffer.data(), count);
  if (!digits.empty() && digits.back() == '\n') {
    digits.remove_suffix(1);
    if (!digits.empty() && digits.back() == '\r') {
      digits.remove_suffix(1);
    }
  }
  if (digits.empty() || digits.front() < '0' || digits.front() > '9') {
    return {ScoreStatus::kInvalid};
  }

  std::int64_t value = 0;
  const char* const end = digits.data() + digits.size();
  const auto parsed = std::from_chars(digits.data(), end, value);
  if (parsed.ec != std::errc{} || parsed.ptr != end) {
    return {ScoreStatus::kInvalid};
  }
  return {ScoreStatus::kLoaded, value};
}

ScoreSaveError WriteScore(const fs::path& path, std::int64_t score) {
  fs::path temporary = path;
  temporary += L".tmp";
  bool complete = false;
  {
    const FileHandle output(CreateFileW(temporary.c_str(), GENERIC_WRITE, 0,
                                       nullptr, CREATE_ALWAYS,
                                       FILE_FLAG_OPEN_REPARSE_POINT, nullptr));
    if (!output) {
      return ScoreSaveError::kWrite;
    }
    const std::string contents = std::to_string(score) + "\n";
    const auto size = static_cast<DWORD>(contents.size());
    DWORD count = 0;
    complete =
        WriteFile(output.get(), contents.data(), size, &count, nullptr) &&
        count == size && FlushFileBuffers(output.get());
  }
  if (!complete) {
    DeleteFileW(temporary.c_str());
    return ScoreSaveError::kWrite;
  }
  if (!MoveFileExW(temporary.c_str(), path.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    DeleteFileW(temporary.c_str());
    return ScoreSaveError::kReplace;
  }
  return ScoreSaveError::kNone;
}

}  // namespace

ScoreStorage::ScoreStorage() : ScoreStorage(LocalScorePath()) {}

ScoreStorage::ScoreStorage(fs::path file)
    : file_(std::move(file)), record_(ReadScore(file_)) {}

ScoreSaveError ScoreStorage::Update(std::int64_t score) {
  if (score <= record_.value) {
    return ScoreSaveError::kNone;
  }
  if (file_.empty()) {
    return ScoreSaveError::kDirectory;
  }
  std::error_code directory_error;
  fs::create_directory(file_.parent_path(), directory_error);
  if (directory_error) {
    return ScoreSaveError::kDirectory;
  }

  fs::path lock_path = file_;
  lock_path += L".lock";
  const FileHandle lock(CreateFileW(
      lock_path.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
      FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE |
          FILE_FLAG_OPEN_REPARSE_POINT,
      nullptr));
  if (!lock) {
    return ScoreSaveError::kLock;
  }

  // Another instance may have saved a higher score since this one started.
  const ScoreRecord current = ReadScore(file_);
  if (current.status == ScoreStatus::kReadError) {
    return ScoreSaveError::kRead;
  }
  record_ = current;
  if (score <= record_.value) {
    return ScoreSaveError::kNone;
  }

  const ScoreSaveError error = WriteScore(file_, score);
  if (error == ScoreSaveError::kNone) {
    record_ = {ScoreStatus::kLoaded, score};
  }
  return error;
}

}  // namespace tetris
