#ifndef SOURCE_SRC_GUI_VIEW_H_
#define SOURCE_SRC_GUI_VIEW_H_

#include <QPixmap>
#include <QSize>

#include "gui_settings.h"
#include "tetris/board.h"
#include "tetris/game.h"
#include "tetris/tetromino.h"

namespace tetris {

QPixmap MenuBoardImage(QSize size, qreal pixel_ratio,
                       const GuiOptions& options);
QPixmap BoardImage(QSize size, qreal pixel_ratio, const Game& game,
                   BlockStyle style, const Board::RowMask& rows, int glow);
QPixmap NextPieceImage(QSize size, qreal pixel_ratio, PieceType piece,
                       BlockStyle style);
QPixmap StylePreview(BlockStyle style, qreal pixel_ratio);

}  // namespace tetris

#endif  // SOURCE_SRC_GUI_VIEW_H_
