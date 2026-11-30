#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <array>
#include <chrono>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "tetris/board.h"
#include "tetris/game.h"
#include "tetris/session.h"
#include "tetris/tetromino.h"

namespace tetris {
namespace {

constexpr int kColumns = 60;
constexpr int kRows = 26;
constexpr int kSidebar = 26;
using Frame = std::array<std::wstring, kRows>;

Action KeyAction(WORD code) {
  switch (code) {
    case VK_RETURN:
      return Action::kStart;
    case VK_LEFT:
    case 'A':
      return Action::kLeft;
    case VK_RIGHT:
    case 'D':
      return Action::kRight;
    case VK_UP:
    case 'W':
      return Action::kRotate;
    case VK_DOWN:
    case 'S':
      return Action::kDown;
    case 'P':
      return Action::kPause;
    case 'R':
      return Action::kRestart;
    case VK_ESCAPE:
      return Action::kBack;
    case 'Q':
      return Action::kQuit;
    default:
      return Action::kNone;
  }
}

bool Repeats(Action action) {
  return action == Action::kLeft || action == Action::kRight ||
         action == Action::kRotate || action == Action::kDown;
}

struct Input {
  Action action = Action::kNone;
  int count = 1;
  bool resized = false;
};

DWORD WaitTime(std::optional<Session::Clock::time_point> deadline) {
  if (!deadline) {
    return INFINITE;
  }
  const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(
      *deadline - Session::Clock::now());
  return remaining.count() > 0 ? static_cast<DWORD>(remaining.count()) : 0;
}

bool WriteConsoleText(HANDLE output, std::wstring_view text) {
  const auto size = static_cast<DWORD>(text.size());
  DWORD written = 0;
  return WriteConsoleW(output, text.data(), size, &written, nullptr) &&
         written == size;
}

class Console {
 public:
  Console() {
    CONSOLE_SCREEN_BUFFER_INFO screen{};
    if (!GetConsoleMode(input_, &input_mode_) ||
        !GetConsoleMode(output_, &output_mode_) ||
        !GetConsoleCursorInfo(output_, &cursor_) ||
        !GetConsoleScreenBufferInfo(output_, &screen)) {
      throw std::runtime_error("CourseTetris requires a Windows console.");
    }
    attributes_ = screen.wAttributes;
  }

  Console(const Console&) = delete;
  Console& operator=(const Console&) = delete;

  ~Console() {
    if (alternate_) {
      WriteConsoleText(output_, L"\x1b[?1049l");
      SetConsoleTextAttribute(output_, attributes_);
      SetConsoleCursorInfo(output_, &cursor_);
    }
    SetConsoleMode(input_, input_mode_);
    SetConsoleMode(output_, output_mode_);
  }

  void Enter() {
    const DWORD input_mode = (input_mode_ | ENABLE_EXTENDED_FLAGS |
                              ENABLE_WINDOW_INPUT) &
                             ~(ENABLE_MOUSE_INPUT | ENABLE_QUICK_EDIT_MODE |
                               ENABLE_VIRTUAL_TERMINAL_INPUT);
    if (!SetConsoleMode(input_, input_mode) ||
        !SetConsoleMode(output_, output_mode_ | ENABLE_PROCESSED_OUTPUT |
                                     ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
      throw std::runtime_error("Cannot configure the Windows console.");
    }
    alternate_ = true;
    Write(L"\x1b[?1049h\x1b[?25l\x1b[0m");
  }

  void Write(std::wstring_view text) const {
    if (!WriteConsoleText(output_, text)) {
      throw std::runtime_error("Cannot write to the Windows console.");
    }
  }

  bool Fits() const {
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (!GetConsoleScreenBufferInfo(output_, &info)) {
      throw std::runtime_error("Cannot read the console window size.");
    }
    const auto& window = info.srWindow;
    return window.Right - window.Left + 1 >= kColumns &&
           window.Bottom - window.Top + 1 >= kRows;
  }

  Input Read(std::optional<Session::Clock::time_point> deadline) {
    const DWORD result = WaitForSingleObject(input_, WaitTime(deadline));
    if (result == WAIT_TIMEOUT) {
      return {};
    }

    INPUT_RECORD record{};
    DWORD read = 0;
    if (result != WAIT_OBJECT_0 ||
        !ReadConsoleInputW(input_, &record, 1, &read)) {
      throw std::runtime_error("Cannot read the console keyboard.");
    }
    if (record.EventType == WINDOW_BUFFER_SIZE_EVENT) {
      Input input;
      input.resized = true;
      return input;
    }
    if (record.EventType != KEY_EVENT) {
      return {};
    }
    const auto& key = record.Event.KeyEvent;
    const WORD code = key.wVirtualKeyCode;
    if (code >= held_keys_.size()) {
      return {};
    }
    const bool repeat = held_keys_[code];
    held_keys_[code] = key.bKeyDown != FALSE;
    if (!key.bKeyDown) {
      return {};
    }

    const Action action = KeyAction(code);
    if (Repeats(action)) {
      return {action, key.wRepeatCount};
    }
    return repeat ? Input{} : Input{action};
  }

 private:
  HANDLE input_ = GetStdHandle(STD_INPUT_HANDLE);
  HANDLE output_ = GetStdHandle(STD_OUTPUT_HANDLE);
  DWORD input_mode_ = 0;
  DWORD output_mode_ = 0;
  CONSOLE_CURSOR_INFO cursor_{};
  WORD attributes_ = 0;
  bool alternate_ = false;
  std::array<bool, 256> held_keys_{};
};

void SetSidebar(Frame& frame, int row, const std::wstring& text) {
  frame[row].resize(kSidebar, L' ');
  frame[row] += text;
}

void DrawGame(Frame& frame, Screen screen, const Game& game) {
  const std::wstring border =
      L"+" + std::wstring(Board::kWidth * 2, L'-') + L"+";
  frame[1] = border;
  frame[Board::kHeight + 2] = border;
  for (int y = 0; y < Board::kHeight; ++y) {
    auto& line = frame[y + 2];
    line = L"|";
    for (int x = 0; x < Board::kWidth; ++x) {
      line += game.board().At(x, y) ? L"##" : L"  ";
    }
    line += L'|';
  }
  if (const auto& active = game.active_piece()) {
    for (const Point cell : LocalCells(active->type, active->rotation)) {
      frame[active->y + cell.y + 2].replace(1 + 2 * (active->x + cell.x), 2,
                                           L"[]");
    }
  }

  SetSidebar(frame, 3, L"分数  " + std::to_wstring(game.score()));
  SetSidebar(frame, 5, L"等级  " + std::to_wstring(game.level()));
  SetSidebar(frame, 7, L"消行  " + std::to_wstring(game.cleared_rows()));
  if (screen == Screen::kPaused) {
    frame[0] += L"  暂停";
    frame[24] = L"P 继续   R 重开   Esc 返回菜单";
  } else if (screen == Screen::kResult) {
    frame[0] += L"  本局结束";
    frame[24] = L"Enter / R 再来一局   Esc 返回菜单";
  } else {
    SetSidebar(frame, 10, L"方向键 / WASD 操作");
    frame[24] = L"P 暂停   R 重开   Esc 返回菜单";
  }
}

void Render(const Console& console, const Session& session) {
  if (!console.Fits()) {
    console.Write(L"\x1b[H\x1b[J请将控制台窗口调到 60 列 × 26 行");
    return;
  }
  Frame frame{};
  frame[0] = L"俄罗斯方块";
  if (session.screen() == Screen::kMenu) {
    frame[3] = L"Enter 开始   Q / Esc 退出";
    frame[6] = L"← → 或 A / D   左右移动";
    frame[7] = L"↑ 或 W         旋转";
    frame[8] = L"↓ 或 S         软降";
    frame[9] = L"P 暂停或继续   R 重开";
    frame[10] = L"局内 Esc 返回主菜单";
  } else {
    DrawGame(frame, session.screen(), *session.game());
  }

  std::wstring output = L"\x1b[H";
  for (int row = 0; row < kRows; ++row) {
    if (row != 0) {
      output += L"\r\n";
    }
    output += frame[row];
    output += L"\x1b[K";
  }
  console.Write(output);
}

void Run() {
  Console console;
  console.Enter();
  Session session;
  Render(console, session);

  while (session.screen() != Screen::kExit) {
    const Input input = console.Read(session.next_drop());
    const auto now = Session::Clock::now();
    bool changed = input.resized;
    for (int repeat = 0; repeat < input.count; ++repeat) {
      changed = session.Advance(input.action, now) || changed;
    }
    if (changed && session.screen() != Screen::kExit) {
      Render(console, session);
    }
  }
}

}  // namespace
}  // namespace tetris

int main() {
  try {
    tetris::Run();
    return 0;
  } catch (const std::runtime_error& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
