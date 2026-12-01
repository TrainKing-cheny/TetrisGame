#ifndef SOURCE_SRC_WINDOWS_ACTIONS_H_
#define SOURCE_SRC_WINDOWS_ACTIONS_H_

#include <windows.h>

#include "tetris/session.h"

namespace tetris {

inline Action KeyAction(WPARAM key) {
  switch (key) {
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
    case VK_SPACE:
      return Action::kHardDrop;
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

inline bool Repeats(Action action) {
  return action == Action::kLeft || action == Action::kRight ||
         action == Action::kRotate || action == Action::kDown;
}

}  // namespace tetris

#endif  // SOURCE_SRC_WINDOWS_ACTIONS_H_
