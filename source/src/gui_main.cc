#include <QApplication>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QTimer>
#include <QWidget>
#include <algorithm>
#include <chrono>
#include <exception>
#include <optional>

#include "gui_view.h"
#include "tetris/score_storage.h"
#include "tetris/session.h"

namespace tetris {
namespace {

constexpr int kFeedbackFrameMs = 24;

Action KeyAction(int key) {
  switch (key) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
      return Action::kStart;
    case Qt::Key_Left:
    case Qt::Key_A:
      return Action::kLeft;
    case Qt::Key_Right:
    case Qt::Key_D:
      return Action::kRight;
    case Qt::Key_Up:
    case Qt::Key_W:
      return Action::kRotate;
    case Qt::Key_Down:
    case Qt::Key_S:
      return Action::kDown;
    case Qt::Key_Space:
      return Action::kHardDrop;
    case Qt::Key_P:
      return Action::kPause;
    case Qt::Key_R:
      return Action::kRestart;
    case Qt::Key_Escape:
      return Action::kBack;
    case Qt::Key_Q:
      return Action::kQuit;
    default:
      return Action::kNone;
  }
}

bool Repeats(Action action) {
  return action == Action::kLeft || action == Action::kRight ||
         action == Action::kRotate || action == Action::kDown;
}

class GameWindow : public QWidget {
 public:
  GameWindow() {
    setWindowTitle(QStringLiteral("俄罗斯方块"));
    setMinimumSize(600, 520);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);

    const QRect work_area = screen()->availableGeometry();
    resize(
        QSize(kCanvasWidth, kCanvasHeight).boundedTo(work_area.size() * 0.9));
    QWidget::move(work_area.center() - rect().center());

    drop_timer_.setSingleShot(true);
    drop_timer_.setTimerType(Qt::PreciseTimer);
    connect(&drop_timer_, &QTimer::timeout, this,
            [this] { Advance(Action::kNone); });
    feedback_timer_.setInterval(kFeedbackFrameMs);
    connect(&feedback_timer_, &QTimer::timeout, this, [this] {
      if (Session::Clock::now() - feedback_->started >=
          kClearFeedbackDuration) {
        ClearFeedbackAnimation();
      }
      update();
    });
  }

 protected:
  void keyPressEvent(QKeyEvent* event) override {
    const Action action = KeyAction(event->key());
    if (action == Action::kNone) {
      QWidget::keyPressEvent(event);
      return;
    }
    if (!event->isAutoRepeat() || Repeats(action)) {
      Advance(action);
    }
  }

  void mouseReleaseEvent(QMouseEvent* event) override {
    if (event->button() == Qt::LeftButton) {
      const Action action = HitTest(event->position());
      if (action != Action::kNone) {
        Advance(action);
      }
    }
  }

  void mouseMoveEvent(QMouseEvent* event) override {
    setCursor(HitTest(event->position()) == Action::kNone
                  ? Qt::ArrowCursor
                  : Qt::PointingHandCursor);
  }

  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.fillRect(rect(), Qt::black);
    const QRectF canvas = CanvasRect();
    painter.translate(canvas.topLeft());
    const qreal scale = canvas.width() / kCanvasWidth;
    painter.scale(scale, scale);
    painter.setRenderHint(QPainter::Antialiasing);
    DrawWindow(painter, session_, scores_.record(), save_error_,
               feedback_ ? &*feedback_ : nullptr);
  }

 private:
  // Drawing and hit testing share the same centered, uniformly scaled area.
  QRectF CanvasRect() const {
    const QSizeF canvas =
        QSizeF(kCanvasWidth, kCanvasHeight).scaled(size(), Qt::KeepAspectRatio);
    return {(width() - canvas.width()) / 2, (height() - canvas.height()) / 2,
            canvas.width(), canvas.height()};
  }

  Action HitTest(QPointF point) const {
    const QRectF canvas = CanvasRect();
    if (!canvas.contains(point)) {
      return Action::kNone;
    }
    const QPointF logical =
        (point - canvas.topLeft()) * (kCanvasWidth / canvas.width());
    return ButtonAction(session_.screen(), {static_cast<int>(logical.x()),
                                            static_cast<int>(logical.y())});
  }

  void ClearFeedbackAnimation() {
    feedback_timer_.stop();
    feedback_.reset();
  }

  void Advance(Action action) {
    const Screen previous = session_.screen();
    const auto old_score = session_.game() ? session_.game()->score() : 0;
    const auto now = Session::Clock::now();
    const bool changed = session_.Advance(action, now);
    const Screen screen = session_.screen();
    if (screen == Screen::kExit) {
      close();
      return;
    }

    const bool new_round =
        screen == Screen::kRunning &&
        (action == Action::kRestart || previous != Screen::kRunning);
    if (new_round || screen == Screen::kMenu || screen == Screen::kPaused) {
      ClearFeedbackAnimation();
    }
    if (const Game* game = session_.game();
        previous == Screen::kRunning && game && game->score() > old_score) {
      feedback_ = ClearFeedback{game->last_cleared_rows(),
                                game->score() - old_score, now};
      feedback_timer_.start();
    }
    if (previous != Screen::kResult && screen == Screen::kResult) {
      save_error_ = scores_.Update(session_.game()->score());
    }
    if (changed) {
      update();
    }

    if (const auto deadline = session_.next_drop()) {
      const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(
          *deadline - Session::Clock::now());
      drop_timer_.start(std::max(remaining, std::chrono::milliseconds{1}));
    } else {
      drop_timer_.stop();
    }
  }

  Session session_;
  ScoreStorage scores_;
  ScoreSaveError save_error_ = ScoreSaveError::kNone;
  std::optional<ClearFeedback> feedback_;
  QTimer drop_timer_;
  QTimer feedback_timer_;
};

}  // namespace
}  // namespace tetris

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  try {
    tetris::GameWindow window;
    window.show();
    window.setFocus();
    return app.exec();
  } catch (const std::exception&) {
    QMessageBox::critical(nullptr, QStringLiteral("俄罗斯方块"),
                          QStringLiteral("无法启动俄罗斯方块。"));
    return 1;
  }
}
