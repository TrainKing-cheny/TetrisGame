#include "gui_view.h"

#include <QBrush>
#include <QColor>
#include <QFont>
#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainter>
#include <QString>
#include <algorithm>
#include <array>
#include <chrono>

#include "tetris/board.h"
#include "tetris/game.h"
#include "tetris/tetromino.h"

namespace tetris {
namespace {

constexpr QColor kBackground = QColor(13, 22, 33);
constexpr QColor kPanel = QColor(22, 35, 50);
constexpr QColor kBorder = QColor(43, 62, 80);
constexpr QColor kWell = QColor(10, 18, 28);
constexpr QColor kGrid = QColor(18, 31, 44);
constexpr QColor kInk = QColor(234, 244, 250);
constexpr QColor kMuted = QColor(154, 177, 194);
constexpr QColor kAccent = QColor(116, 239, 205);
constexpr QColor kWarm = QColor(255, 183, 139);
constexpr std::array<QColor, 7> kColors = {
    QColor(94, 210, 241),  QColor(250, 201, 98),  QColor(177, 151, 250),
    QColor(109, 220, 167), QColor(251, 125, 139), QColor(118, 158, 251),
    QColor(255, 163, 102),
};
constexpr int kBoardX = 77;
constexpr int kBoardY = 121;
constexpr int kBlockSize = 28;
constexpr QRect kSettingsButton(62, 449, 166, 49);

QRect Bounds(int left, int top, int right, int bottom) {
  return {left, top, right - left, bottom - top};
}

struct Button {
  QRect bounds;
  QString label;
  Action action;
};

std::array<Button, 2> Buttons(Screen screen) {
  switch (screen) {
    case Screen::kMenu:
      return {{{Bounds(62, 378, 339, 436), QStringLiteral("开始游戏"),
                Action::kStart},
               {Bounds(240, 449, 339, 498), QStringLiteral("退出"),
                Action::kQuit}}};
    case Screen::kPaused:
      return {
          {{Bounds(414, 607, 619, 662), QStringLiteral("继续"), Action::kPause},
           {Bounds(637, 607, 841, 662), QStringLiteral("返回菜单"),
            Action::kBack}}};
    case Screen::kResult:
      return {{{Bounds(414, 607, 619, 662), QStringLiteral("再来一局"),
                Action::kStart},
               {Bounds(637, 607, 841, 662), QStringLiteral("返回菜单"),
                Action::kBack}}};
    default:
      return {
          {{Bounds(414, 607, 619, 662), QStringLiteral("暂停"), Action::kPause},
           {Bounds(637, 607, 841, 662), QStringLiteral("重开"),
            Action::kRestart}}};
  }
}

class Painter {
 public:
  explicit Painter(QPainter& painter) : painter_(painter) {}

  void Fill(QRect bounds, QColor color) const {
    painter_.fillRect(bounds, color);
  }

  void Box(QRect bounds, const QBrush& fill, QColor edge,
           int diameter = 15) const {
    painter_.setBrush(fill);
    painter_.setPen(edge);
    const qreal radius = diameter / 2.0;
    painter_.drawRoundedRect(QRectF(bounds).adjusted(0.5, 0.5, -0.5, -0.5),
                             radius, radius);
  }

  void Text(int x, int y, const QString& text, int size, QColor color,
            QFont::Weight weight = QFont::Normal, bool center = false) const {
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(size);
    font.setWeight(weight);
    painter_.setFont(font);
    painter_.setPen(color);
    const QFontMetricsF metrics(font, painter_.device());
    const qreal left = center ? x - metrics.horizontalAdvance(text) / 2 : x;
    painter_.drawText(QPointF(left, y + metrics.ascent()), text);
  }

 private:
  QPainter& painter_;
};

QColor Mix(QColor a, QColor b, int amount) {
  const auto channel = [amount](int x, int y) {
    return (x * (100 - amount) + y * amount) / 100;
  };
  return QColor(channel(a.red(), b.red()), channel(a.green(), b.green()),
                channel(a.blue(), b.blue()));
}

void Block(const Painter& p, int x, int y, int size, PieceType type,
           BlockStyle style, bool ghost = false) {
  const QColor color = kColors[static_cast<int>(type)];
  const QRect bounds = Bounds(x + 2, y + 2, x + size - 1, y + size - 1);
  if (ghost) {
    p.Box(bounds, Mix(kWell, color, 12), Mix(kWell, color, 56), 6);
    return;
  }
  if (style == BlockStyle::kMatte) {
    p.Box(bounds, Mix(color, kPanel, 22), Mix(color, kInk, 18), 5);
    return;
  }
  if (style == BlockStyle::kGlass) {
    QLinearGradient fill(bounds.topLeft(), bounds.bottomLeft());
    fill.setColorAt(0.0, Mix(color, kInk, 67));
    fill.setColorAt(0.45, Mix(color, kInk, 25));
    fill.setColorAt(0.5, Mix(color, kWell, 17));
    fill.setColorAt(1.0, Mix(color, kWell, 43));
    p.Box(bounds, QBrush(fill), Mix(color, kInk, 49), 9);
    return;
  }
  p.Box(bounds, color, Mix(color, kInk, 30), 6);
  p.Fill(Bounds(x + 5, y + 5, x + size - 4, y + 7), Mix(color, kInk, 47));
  p.Fill(Bounds(x + 5, y + size - 5, x + size - 4, y + size - 3),
         Mix(color, kWell, 28));
}

void DrawPiece(const Painter& p, const Piece& piece, int x, int y, int size,
               BlockStyle style, bool ghost = false) {
  for (const Point cell : LocalCells(piece.type, piece.rotation)) {
    Block(p, x + (piece.x + cell.x) * size, y + (piece.y + cell.y) * size, size,
          piece.type, style, ghost);
  }
}

void DrawButton(const Painter& p, QRect bounds, const QString& label,
                bool primary = false) {
  p.Box(bounds, primary ? kAccent : kPanel, primary ? kAccent : kBorder);
  p.Text(bounds.center().x(), bounds.center().y() - 12, label, 19,
         primary ? kWell : kInk, QFont::Bold, true);
}

void ButtonsFor(const Painter& p, Screen screen) {
  const auto buttons = Buttons(screen);
  for (int i = 0; i < 2; ++i) {
    const Button& button = buttons[i];
    DrawButton(p, button.bounds, button.label, i == 0);
  }
}

QString BestValue(const ScoreRecord& score) {
  return score.status == ScoreStatus::kLoaded ? QString::number(score.value)
                                              : QStringLiteral("—");
}

void KeyHint(const Painter& p, int x, int y, const QString& key,
             const QString& action) {
  p.Box(Bounds(x, y, x + 107, y + 29), kWell, kBorder, 7);
  p.Text(x + 53, y + 4, key, 15, kAccent, QFont::DemiBold, true);
  p.Text(x + 119, y + 3, action, 17, kInk);
}

QString RoundOptionsText(GameOptions options) {
  return QStringLiteral("%1 · %2").arg(DifficultyName(options.difficulty),
                                       options.show_landing
                                           ? QStringLiteral("预测开启")
                                           : QStringLiteral("无预测 ×1.5"));
}

void DrawMenu(const Painter& p, const GuiOptions& options,
              const ScoreRecord& score) {
  p.Fill(Bounds(62, 98, 111, 102), kAccent);
  p.Text(62, 122, QStringLiteral("俄罗斯方块"), 62, kInk, QFont::Bold);
  p.Text(65, 209, QStringLiteral("消去满行，挑战最高分"), 24, kMuted);
  p.Box(Bounds(62, 268, 339, 347), kPanel, kBorder);
  p.Text(84, 282, QStringLiteral("最高分"), 16, kMuted);
  p.Text(84, 307, BestValue(score), 24, kAccent, QFont::Bold);
  ButtonsFor(p, Screen::kMenu);
  DrawButton(p, kSettingsButton, QStringLiteral("设置"));
  p.Text(62, 518, QStringLiteral("Enter 开始  ·  F2 设置  ·  Esc 退出"), 15,
         kMuted);
  p.Text(62, 553, RoundOptionsText(options.game), 17, kAccent);
  if (score.status == ScoreStatus::kReadError ||
      score.status == ScoreStatus::kInvalid) {
    p.Text(62, 586, QStringLiteral("暂时无法读取最高分"), 16, kWarm);
  }

  p.Box(Bounds(478, 71, 842, 676), kPanel, kBorder, 23);
  p.Box(Bounds(502, 97, 818, 651), kWell, kBorder, 16);
  constexpr int kTile = 30;
  constexpr int kX = 510;
  constexpr int kY = 105;
  for (int y = 0; y < 18; ++y) {
    for (int x = 0; x < 10; ++x) {
      const int left = kX + x * kTile;
      const int top = kY + y * kTile;
      p.Fill(Bounds(left, top, left + kTile - 1, top + kTile - 1), kGrid);
    }
  }
  for (const Piece piece :
       {Piece{PieceType::kT, 0, 3, 3}, Piece{PieceType::kT, 0, 3, 13},
        Piece{PieceType::kS, 0, 0, 16}, Piece{PieceType::kI, 0, 3, 16},
        Piece{PieceType::kL, 1, 7, 15}, Piece{PieceType::kO, 0, 1, 14}}) {
    const bool ghost = piece.type == PieceType::kT && piece.y == 13;
    if (!ghost || options.game.show_landing) {
      DrawPiece(p, piece, kX, kY, kTile, options.style, ghost);
    }
  }
}

int Fade(std::chrono::milliseconds age, std::chrono::milliseconds plateau,
         std::chrono::milliseconds end) {
  if (age <= plateau) {
    return 100;
  }
  return static_cast<int>(
      std::max(end - age, std::chrono::milliseconds{0}).count() * 100 /
      (end - plateau).count());
}

void DrawBoard(const Painter& p, const Game& game, BlockStyle style,
               const ClearFeedback* feedback, int glow) {
  p.Box(Bounds(59, 103, 375, 699), kPanel, kBorder, 19);
  p.Fill(Bounds(kBoardX, kBoardY, kBoardX + Board::kWidth * kBlockSize,
                kBoardY + Board::kHeight * kBlockSize),
         kWell);
  for (int y = 0; y < Board::kHeight; ++y) {
    const int top = kBoardY + y * kBlockSize;
    const bool highlighted = feedback && glow > 0 && feedback->rows.test(y);
    const QColor cell_background =
        highlighted ? Mix(kGrid, kAccent, glow * 44 / 100) : kGrid;
    for (int x = 0; x < Board::kWidth; ++x) {
      const int left = kBoardX + x * kBlockSize;
      p.Fill(Bounds(left, top, left + kBlockSize - 1, top + kBlockSize - 1),
             cell_background);
      if (const auto cell = game.board().At(x, y)) {
        Block(p, left, top, kBlockSize, *cell, style);
      }
    }
    if (highlighted) {
      p.Fill(
          Bounds(kBoardX, top, kBoardX + Board::kWidth * kBlockSize, top + 2),
          Mix(kWell, kAccent, glow * 84 / 100));
    }
  }
  if (game.options().show_landing) {
    if (const auto landing = game.landing_piece()) {
      DrawPiece(p, *landing, kBoardX, kBoardY, kBlockSize, style, true);
    }
  }
  if (const auto& active = game.active_piece()) {
    DrawPiece(p, *active, kBoardX, kBoardY, kBlockSize, style);
  }
}

void Metric(const Painter& p, int left, int right, const QString& label,
            const QString& value) {
  p.Box(Bounds(left, 279, right, 360), kPanel, kBorder);
  p.Text(left + 17, 295, label, 15, kMuted);
  p.Text(left + 17, 320, value, value.size() > 10 ? 15 : 25, kInk, QFont::Bold);
}

void DrawPlay(const Painter& p, Screen screen, const Game& game,
              BlockStyle style, const ScoreRecord& score,
              ScoreSaveError save_error, const ClearFeedback* feedback) {
  using std::chrono::milliseconds;
  const auto age = feedback ? std::chrono::duration_cast<milliseconds>(
                                  Session::Clock::now() - feedback->started)
                            : kClearFeedbackDuration;
  p.Text(58, 27, QStringLiteral("俄罗斯方块"), 35, kInk, QFont::Bold);
  p.Text(676, 37, RoundOptionsText(game.options()), 16, kMuted);
  p.Fill(Bounds(59, 82, 841, 83), kBorder);
  DrawBoard(p, game, style, feedback,
            Fade(age, milliseconds{64}, kRowHighlightDuration));
  p.Box(Bounds(414, 103, 588, 260), kPanel, kBorder);
  p.Text(434, 122, QStringLiteral("下一块"), 16, kMuted);
  if (screen != Screen::kResult) {
    const auto cells = LocalCells(game.next_piece(), 0);
    int left = 3, right = 0, top = 3, bottom = 0;
    for (const Point cell : cells) {
      left = std::min(left, cell.x);
      right = std::max(right, cell.x);
      top = std::min(top, cell.y);
      bottom = std::max(bottom, cell.y);
    }
    constexpr int kPreviewSize = 24;
    DrawPiece(p, Piece{game.next_piece(), 0, 0, 0},
              501 - (left + right + 1) * 12, 195 - (top + bottom + 1) * 12,
              kPreviewSize, style);
  }
  p.Box(Bounds(606, 103, 841, 260), kPanel, kBorder);
  p.Text(627, 122,
         screen == Screen::kResult ? QStringLiteral("最终分数")
                                   : QStringLiteral("本局分数"),
         16, kMuted);
  const auto value = QString::number(game.score());
  p.Text(627, 153, value, value.size() > 7 ? 23 : 54, kAccent, QFont::Bold);
  const int strength = Fade(age, milliseconds{515}, kClearFeedbackDuration);
  if (feedback && strength > 0) {
    p.Box(Bounds(626, 219, 820, 247), Mix(kPanel, kAccent, strength * 13 / 100),
          Mix(kPanel, kAccent, strength * 29 / 100), 8);
    const auto delta = QStringLiteral("+") + QString::number(feedback->points);
    p.Text(639, 221, delta, delta.size() > 8 ? 13 : 18,
           Mix(kPanel, kAccent, strength), QFont::Bold);
    p.Text(742, 223, QStringLiteral("消除 %1 行").arg(feedback->rows.count()),
           15, Mix(kPanel, kInk, strength));
  }
  Metric(p, 414, 532, QStringLiteral("等级"), QString::number(game.level()));
  Metric(p, 544, 662, QStringLiteral("消行"),
         QString::number(game.cleared_rows()));
  Metric(p, 674, 841, QStringLiteral("最高分"), BestValue(score));

  p.Box(Bounds(414, 382, 841, 583), kPanel, kBorder);
  p.Text(433, 399, QStringLiteral("键盘操作"), 17, kInk, QFont::Bold);
  KeyHint(p, 432, 438, QStringLiteral("← → / A D"), QStringLiteral("移动"));
  KeyHint(p, 635, 438, QStringLiteral("↑ / W"), QStringLiteral("旋转"));
  KeyHint(p, 432, 478, QStringLiteral("↓ / S"), QStringLiteral("软降"));
  KeyHint(p, 635, 478, QStringLiteral("空格"), QStringLiteral("硬降"));
  KeyHint(p, 432, 518, QStringLiteral("P"), QStringLiteral("暂停"));
  KeyHint(p, 635, 518, QStringLiteral("Esc"), QStringLiteral("返回"));
  ButtonsFor(p, screen);

  if (screen == Screen::kPaused || screen == Screen::kResult) {
    const bool paused = screen == Screen::kPaused;
    p.Box(Bounds(80, 307, 354, 475), kPanel, kBorder, 19);
    p.Fill(Bounds(195, 332, 239, 335), kAccent);
    p.Text(217, 354,
           paused ? QStringLiteral("暂停") : QStringLiteral("本局结束"), 34,
           kInk, QFont::Bold, true);
    p.Text(217, 416,
           paused ? QStringLiteral("P  继续游戏")
                  : QStringLiteral("Enter  再来一局"),
           17, kMuted, QFont::Normal, true);
  }
  if (screen == Screen::kResult && save_error != ScoreSaveError::kNone) {
    p.Text(414, 684, QStringLiteral("最高分保存失败，原纪录已保留"), 16, kWarm);
  } else if (score.status == ScoreStatus::kReadError ||
             score.status == ScoreStatus::kInvalid) {
    p.Text(414, 684, QStringLiteral("暂时无法读取最高分"), 16, kWarm);
  } else {
    p.Text(414, 684, QStringLiteral("R 重开   ·   Esc 返回菜单"), 16, kMuted);
  }
}

}  // namespace

void DrawWindow(QPainter& target, const Session& session,
                const GuiOptions& options, const ScoreRecord& score,
                ScoreSaveError save_error, const ClearFeedback* feedback) {
  const Painter painter(target);
  painter.Fill(Bounds(0, 0, kCanvasWidth, kCanvasHeight), kBackground);
  if (session.screen() == Screen::kMenu) {
    DrawMenu(painter, options, score);
  } else if (const Game* game = session.game()) {
    DrawPlay(painter, session.screen(), *game, options.style, score, save_error,
             feedback);
  }
}

Action ButtonAction(Screen screen, QPoint point) {
  for (const Button& button : Buttons(screen)) {
    if (button.bounds.contains(point)) {
      return button.action;
    }
  }
  return Action::kNone;
}

bool IsSettingsButton(Screen screen, QPoint point) {
  return screen == Screen::kMenu && kSettingsButton.contains(point);
}

QPixmap StylePreview(BlockStyle style, qreal device_pixel_ratio) {
  QPixmap preview((QSizeF(260, 80) * device_pixel_ratio).toSize());
  preview.setDevicePixelRatio(device_pixel_ratio);
  preview.fill(kWell);
  QPainter target(&preview);
  target.setRenderHint(QPainter::Antialiasing);
  const Painter painter(target);
  DrawPiece(painter, Piece{PieceType::kI, 0, 0, 0}, 23, 16, 24, style);
  DrawPiece(painter, Piece{PieceType::kT, 0, 0, 0}, 157, 16, 24, style);
  return preview;
}

}  // namespace tetris
