#include "gui_view.h"

#include <QBrush>
#include <QColor>
#include <QLinearGradient>
#include <QPainter>
#include <algorithm>
#include <array>

#include "tetris/board.h"
#include "tetris/game.h"
#include "tetris/tetromino.h"

namespace tetris {
namespace {

constexpr QColor kPanel = QColor(22, 35, 50);
constexpr QColor kBorder = QColor(43, 62, 80);
constexpr QColor kWell = QColor(10, 18, 28);
constexpr QColor kGrid = QColor(18, 31, 44);
constexpr QColor kInk = QColor(234, 244, 250);
constexpr QColor kAccent = QColor(116, 239, 205);
constexpr std::array<QColor, 7> kColors = {
    QColor(94, 210, 241),  QColor(250, 201, 98),  QColor(177, 151, 250),
    QColor(109, 220, 167), QColor(251, 125, 139), QColor(118, 158, 251),
    QColor(255, 163, 102),
};
constexpr int kBoardX = 18;
constexpr int kBoardY = 18;
constexpr int kBlockSize = 28;

QRect Bounds(int left, int top, int right, int bottom) {
  return {left, top, right - left, bottom - top};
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

void DrawMenuBoard(const Painter& p, const GuiOptions& options) {
  p.Box(Bounds(0, 0, 364, 605), kPanel, kBorder, 23);
  p.Box(Bounds(24, 26, 340, 580), kWell, kBorder, 16);
  constexpr int kTile = 30;
  constexpr int kX = 32;
  constexpr int kY = 34;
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

void DrawBoard(const Painter& p, const Game& game, BlockStyle style,
               const Board::RowMask& rows, int glow) {
  p.Box(Bounds(0, 0, 316, 596), kPanel, kBorder, 19);
  p.Fill(Bounds(kBoardX, kBoardY, kBoardX + Board::kWidth * kBlockSize,
                kBoardY + Board::kHeight * kBlockSize),
         kWell);
  for (int y = 0; y < Board::kHeight; ++y) {
    const int top = kBoardY + y * kBlockSize;
    const bool highlighted = glow > 0 && rows.test(y);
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

template <typename Draw>
QPixmap PaintImage(QSize size, QSize canvas, qreal pixel_ratio, Draw draw) {
  QPixmap image((QSizeF(size) * pixel_ratio).toSize());
  image.setDevicePixelRatio(pixel_ratio);
  image.fill(Qt::transparent);
  const QSizeF scaled = QSizeF(canvas).scaled(size, Qt::KeepAspectRatio);
  {
    QPainter target(&image);
    target.setRenderHint(QPainter::Antialiasing);
    target.translate((size.width() - scaled.width()) / 2,
                     (size.height() - scaled.height()) / 2);
    const qreal scale = scaled.width() / canvas.width();
    target.scale(scale, scale);
    draw(Painter(target));
  }
  return image;
}

}  // namespace

QPixmap MenuBoardImage(QSize size, qreal pixel_ratio,
                       const GuiOptions& options) {
  return PaintImage(size, {364, 605}, pixel_ratio, [&](const Painter& painter) {
    DrawMenuBoard(painter, options);
  });
}

QPixmap BoardImage(QSize size, qreal pixel_ratio, const Game& game,
                   BlockStyle style, const Board::RowMask& rows, int glow) {
  return PaintImage(size, {316, 596}, pixel_ratio, [&](const Painter& painter) {
    DrawBoard(painter, game, style, rows, glow);
  });
}

QPixmap NextPieceImage(QSize size, qreal pixel_ratio, PieceType type,
                       BlockStyle style) {
  return PaintImage(size, {134, 96}, pixel_ratio, [&](const Painter& painter) {
    int left = 3, right = 0, top = 3, bottom = 0;
    for (const Point cell : LocalCells(type, 0)) {
      left = std::min(left, cell.x);
      right = std::max(right, cell.x);
      top = std::min(top, cell.y);
      bottom = std::max(bottom, cell.y);
    }
    constexpr int kPreviewSize = 24;
    DrawPiece(painter, Piece{type, 0, 0, 0},
              67 - (left + right + 1) * kPreviewSize / 2,
              48 - (top + bottom + 1) * kPreviewSize / 2, kPreviewSize, style);
  });
}

QPixmap StylePreview(BlockStyle style, qreal pixel_ratio) {
  return PaintImage(
      {260, 80}, {260, 80}, pixel_ratio, [style](const Painter& painter) {
        painter.Fill(Bounds(0, 0, 260, 80), kWell);
        DrawPiece(painter, Piece{PieceType::kI, 0, 0, 0}, 23, 16, 24, style);
        DrawPiece(painter, Piece{PieceType::kT, 0, 0, 0}, 157, 16, 24, style);
      });
}

}  // namespace tetris
