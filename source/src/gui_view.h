#ifndef SOURCE_SRC_GUI_VIEW_H_
#define SOURCE_SRC_GUI_VIEW_H_

#include <windows.h>

#include "tetris/score_storage.h"
#include "tetris/session.h"

namespace tetris {

inline constexpr int kCanvasWidth = 900;
inline constexpr int kCanvasHeight = 744;

void DrawWindow(HDC dc, const Session& session, const ScoreRecord& score,
                ScoreSaveError save_error);
Action ButtonAction(Screen screen, POINT point);

}  // namespace tetris

#endif  // SOURCE_SRC_GUI_VIEW_H_
