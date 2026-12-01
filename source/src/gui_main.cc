#include <windows.h>
#include <windowsx.h>

#include <algorithm>
#include <chrono>
#include <exception>

#include "gui_view.h"
#include "tetris/score_storage.h"
#include "tetris/session.h"
#include "windows_actions.h"

namespace tetris {
namespace {

constexpr UINT_PTR kDropTimer = 1;
constexpr wchar_t kWindowClass[] = L"CourseTetrisGui";

// Both drawing and hit testing use the same centered, uniformly scaled area.
RECT CanvasRect(HWND window) {
  RECT client{};
  GetClientRect(window, &client);
  const double scale =
      std::min(static_cast<double>(client.right) / kCanvasWidth,
               static_cast<double>(client.bottom) / kCanvasHeight);
  const int width = static_cast<int>(kCanvasWidth * scale);
  const int height = static_cast<int>(kCanvasHeight * scale);
  const LONG left = (client.right - width) / 2;
  const LONG top = (client.bottom - height) / 2;
  return {left, top, left + width, top + height};
}

class GameWindow {
 public:
  int Run(HINSTANCE instance, int show) {
    WNDCLASSW window_class{};
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = WindowProc;
    window_class.hInstance = instance;
    window_class.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.lpszClassName = kWindowClass;
    if (!RegisterClassW(&window_class)) {
      return 1;
    }

    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    RECT desired{0, 0, kCanvasWidth, kCanvasHeight};
    constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;
    AdjustWindowRect(&desired, kStyle, FALSE);
    const LONG width =
        std::min(desired.right - desired.left, work.right - work.left);
    const LONG height =
        std::min(desired.bottom - desired.top, work.bottom - work.top);
    const HWND window =
        CreateWindowExW(0, kWindowClass, L"俄罗斯方块", kStyle,
                        work.left + (work.right - work.left - width) / 2,
                        work.top + (work.bottom - work.top - height) / 2, width,
                        height, nullptr, nullptr, instance, this);
    if (!window) {
      return 1;
    }
    ShowWindow(window, show);
    MSG message{};
    BOOL has_message;
    while ((has_message = GetMessageW(&message, nullptr, 0, 0)) > 0) {
      TranslateMessage(&message);
      DispatchMessageW(&message);
    }
    return has_message == 0 ? static_cast<int>(message.wParam) : 1;
  }

 private:
  static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wparam,
                                     LPARAM lparam) {
    if (message == WM_NCCREATE) {
      const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lparam);
      auto* self = static_cast<GameWindow*>(create->lpCreateParams);
      self->window_ = hwnd;
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self =
        reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self) {
      return self->Handle(message, wparam, lparam);
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
  }

  LRESULT Handle(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
      case WM_KEYDOWN: {
        const Action action = KeyAction(wparam);
        const bool held = (lparam & (1L << 30)) != 0;
        if (action != Action::kNone && (!held || Repeats(action))) {
          Advance(action);
        }
        return 0;
      }
      case WM_LBUTTONUP: {
        const Action action =
            HitTest({GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)});
        if (action != Action::kNone) {
          Advance(action);
        }
        return 0;
      }
      case WM_SETCURSOR: {
        if (LOWORD(lparam) == HTCLIENT) {
          POINT point{};
          GetCursorPos(&point);
          ScreenToClient(window_, &point);
          SetCursor(LoadCursorW(
              nullptr, HitTest(point) == Action::kNone ? IDC_ARROW : IDC_HAND));
          return TRUE;
        }
        break;
      }
      case WM_TIMER:
        if (wparam == kDropTimer) {
          Advance(Action::kNone);
          return 0;
        }
        break;
      case WM_ERASEBKGND:
        return 1;
      case WM_PAINT: {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(window_, &paint);
        Paint(dc);
        EndPaint(window_, &paint);
        return 0;
      }
      case WM_PRINTCLIENT:
        Paint(reinterpret_cast<HDC>(wparam));
        return 0;
      case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(lparam);
        limits->ptMinTrackSize = {600, 520};
        return 0;
      }
      case WM_DESTROY:
        KillTimer(window_, kDropTimer);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window_, message, wparam, lparam);
  }

  Action HitTest(POINT point) const {
    const RECT canvas = CanvasRect(window_);
    if (!PtInRect(&canvas, point)) {
      return Action::kNone;
    }
    return ButtonAction(
        session_.screen(),
        {(point.x - canvas.left) * kCanvasWidth / (canvas.right - canvas.left),
         (point.y - canvas.top) * kCanvasHeight /
             (canvas.bottom - canvas.top)});
  }

  void Advance(Action action) {
    const Screen previous = session_.screen();
    const bool changed = session_.Advance(action, Session::Clock::now());
    if (session_.screen() == Screen::kExit) {
      DestroyWindow(window_);
      return;
    }
    if (previous != Screen::kResult && session_.screen() == Screen::kResult) {
      save_error_ = scores_.Update(session_.game()->score());
    }
    if (changed) {
      InvalidateRect(window_, nullptr, FALSE);
    }
    if (const auto deadline = session_.next_drop()) {
      const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(
          *deadline - Session::Clock::now());
      SetTimer(window_, kDropTimer,
               static_cast<UINT>(std::max(remaining.count(), 1LL)), nullptr);
    } else {
      KillTimer(window_, kDropTimer);
    }
  }

  void Paint(HDC dc) const {
    RECT client{};
    GetClientRect(window_, &client);
    FillRect(dc, &client, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));

    const RECT canvas = CanvasRect(window_);
    if (IsRectEmpty(&canvas)) {
      return;
    }
    const HDC buffer = CreateCompatibleDC(dc);
    if (!buffer) {
      return;
    }
    const HBITMAP image =
        CreateCompatibleBitmap(dc, kCanvasWidth, kCanvasHeight);
    if (image) {
      const HGDIOBJ previous = SelectObject(buffer, image);
      DrawWindow(buffer, session_, scores_.record(), save_error_);
      SetStretchBltMode(dc, HALFTONE);
      SetBrushOrgEx(dc, 0, 0, nullptr);
      StretchBlt(dc, canvas.left, canvas.top, canvas.right - canvas.left,
                 canvas.bottom - canvas.top, buffer, 0, 0, kCanvasWidth,
                 kCanvasHeight, SRCCOPY);
      SelectObject(buffer, previous);
      DeleteObject(image);
    }
    DeleteDC(buffer);
  }

  HWND window_ = nullptr;
  Session session_;
  ScoreStorage scores_;
  ScoreSaveError save_error_ = ScoreSaveError::kNone;
};

}  // namespace
}  // namespace tetris

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show) {
  SetProcessDPIAware();
  try {
    return tetris::GameWindow().Run(instance, show);
  } catch (const std::exception&) {
    MessageBoxW(nullptr, L"无法启动俄罗斯方块。", L"俄罗斯方块",
                MB_OK | MB_ICONERROR);
    return 1;
  }
}
