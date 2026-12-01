#ifndef SOURCE_SRC_GUI_VIEW_H_
#define SOURCE_SRC_GUI_VIEW_H_

#include <QPainter>
#include <QPoint>
#include <chrono>
#include <cstdint>

#include "tetris/board.h"
#include "tetris/score_storage.h"
#include "tetris/session.h"

namespace tetris {

inline constexpr int kCanvasWidth = 900;
inline constexpr int kCanvasHeight = 744;
inline constexpr std::chrono::milliseconds kRowHighlightDuration{340};
inline constexpr std::chrono::milliseconds kClearFeedbackDuration{850};

struct ClearFeedback {
  Board::RowMask rows;
  std::int64_t points;
  Session::Clock::time_point started;
};

void DrawWindow(QPainter& painter, const Session& session,
                const ScoreRecord& score, ScoreSaveError save_error,
                const ClearFeedback* feedback);
Action ButtonAction(Screen screen, QPoint point);

}  // namespace tetris

#endif  // SOURCE_SRC_GUI_VIEW_H_
