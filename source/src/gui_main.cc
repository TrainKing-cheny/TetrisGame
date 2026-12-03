#include <QApplication>
#include <QDialog>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QResizeEvent>
#include <QScreen>
#include <QStyle>
#include <QTimer>
#include <QWidget>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <optional>

#include "gui_settings.h"
#include "gui_view.h"
#include "tetris/score_storage.h"
#include "tetris/session.h"
#include "ui_game_window.h"
#include "ui_seed_dialog.h"

namespace tetris {
namespace {

using std::chrono::milliseconds;

constexpr int kFeedbackFrameMs = 24;
constexpr milliseconds kRowHighlightDuration{340};
constexpr milliseconds kClearFeedbackDuration{850};

struct ClearFeedback {
  Board::RowMask rows;
  std::int64_t points;
  Session::Clock::time_point started;
};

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

QString BestValue(const ScoreRecord& score) {
  return score.status == ScoreStatus::kLoaded ? QString::number(score.value)
                                              : QStringLiteral("—");
}

bool ScoreReadFailed(const ScoreRecord& score) {
  return score.status == ScoreStatus::kReadError ||
         score.status == ScoreStatus::kInvalid;
}

QString RoundOptionsText(GameOptions options) {
  const QString landing = options.show_landing ? QStringLiteral("预测开启")
                                               : QStringLiteral("无预测 ×1.5");
  return QStringLiteral("%1 · %2").arg(DifficultyName(options.difficulty),
                                       landing);
}

void SetNumberText(QLabel* label, const QString& value, qsizetype limit) {
  const bool compact = value.size() > limit;
  if (label->property("compact").toBool() != compact) {
    label->setProperty("compact", compact);
    label->style()->unpolish(label);
    label->style()->polish(label);
  }
  label->setText(value);
}

int Fade(milliseconds age, milliseconds plateau, milliseconds end) {
  if (age <= plateau) {
    return 100;
  }
  return static_cast<int>(std::max(end - age, milliseconds{0}).count() * 100 /
                          (end - plateau).count());
}

class GameWindow : public QGraphicsView {
 public:
  GameWindow() {
    // Keep the Designer form's proportions when the desktop window is resized.
    auto* form = new QWidget;
    ui_.setupUi(form);
    bonus_panel_style_ = ui_.bonusPanel->styleSheet();
    ui_.bonusPanel->hide();

    const QSize canvas_size = form->size();
    scene_.addWidget(form);
    scene_.setSceneRect(QRectF(QPointF(), canvas_size));
    setWindowTitle(form->windowTitle());
    setFrameShape(QFrame::NoFrame);
    setMinimumSize(600, 520);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setBackgroundBrush(Qt::black);
    setRenderHint(QPainter::SmoothPixmapTransform);
    setScene(&scene_);

    const QRect work_area = screen()->availableGeometry();
    resize(canvas_size.boundedTo(work_area.size() * 0.9));
    QWidget::move(work_area.center() - rect().center());

    connect(ui_.startButton, &QPushButton::clicked, this,
            [this] { Advance(Action::kStart); });
    connect(ui_.challengeButton, &QPushButton::clicked, this,
            &GameWindow::OpenChallenge);
    connect(ui_.settingsButton, &QPushButton::clicked, this,
            &GameWindow::OpenSettings);
    connect(ui_.exitButton, &QPushButton::clicked, this,
            [this] { Advance(Action::kQuit); });
    connect(ui_.primaryPlayButton, &QPushButton::clicked, this, [this] {
      Advance(session_.screen() == Screen::kResult ? Action::kStart
                                                   : Action::kPause);
    });
    connect(ui_.secondaryPlayButton, &QPushButton::clicked, this, [this] {
      Advance(session_.screen() == Screen::kRunning ? Action::kRestart
                                                    : Action::kBack);
    });

    session_.SetNextGameOptions(options_.game);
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
      RefreshBoard(*session_.game());
    });
    RefreshView();
  }

 protected:
  void keyPressEvent(QKeyEvent* event) override {
    if (event->key() == Qt::Key_F3 && session_.screen() == Screen::kMenu) {
      if (!event->isAutoRepeat()) {
        OpenChallenge();
      }
      return;
    }
    if (event->key() == Qt::Key_F2 && session_.screen() == Screen::kMenu) {
      if (!event->isAutoRepeat()) {
        OpenSettings();
      }
      return;
    }
    const Action action = KeyAction(event->key());
    if (action == Action::kNone) {
      QGraphicsView::keyPressEvent(event);
      return;
    }
    if (!event->isAutoRepeat() || Repeats(action)) {
      Advance(action);
    }
  }

  void resizeEvent(QResizeEvent* event) override {
    QGraphicsView::resizeEvent(event);
    const QRectF canvas = sceneRect();
    if (canvas.isEmpty()) {
      return;
    }
    const qreal scale = std::min(viewport()->width() / canvas.width(),
                                 viewport()->height() / canvas.height());
    setTransform(QTransform::fromScale(scale, scale));
    RefreshView();
  }

 private:
  qreal PixelRatio() const {
    return std::max(1.0, devicePixelRatioF() * transform().m11());
  }

  void RefreshBoard(const Game& game) {
    const auto age = feedback_ ? std::chrono::duration_cast<milliseconds>(
                                     Session::Clock::now() - feedback_->started)
                               : kClearFeedbackDuration;
    const auto rows = feedback_ ? feedback_->rows : Board::RowMask{};
    const int glow = Fade(age, milliseconds{64}, kRowHighlightDuration);
    ui_.boardView->setPixmap(BoardImage(ui_.boardView->size(), PixelRatio(),
                                        game, options_.style, rows, glow));

    RefreshBonus(Fade(age, milliseconds{515}, kClearFeedbackDuration), rows);
  }

  void RefreshBonus(int strength, const Board::RowMask& rows) {
    const bool visible = feedback_ && strength > 0;
    ui_.bonusPanel->setVisible(visible);
    if (!visible) {
      return;
    }
    SetNumberText(ui_.bonusPoints,
                  QStringLiteral("+") + QString::number(feedback_->points), 8);
    ui_.bonusRows->setText(QStringLiteral("消除 %1 行").arg(rows.count()));

    if (strength != bonus_strength_) {
      bonus_strength_ = strength;
      const int alpha = strength * 255 / 100;
      ui_.bonusPanel->setStyleSheet(
          bonus_panel_style_ +
          QStringLiteral(
              "QFrame#bonusPanel { background-color: rgba(34, 61, 70, %1);"
              "border-color: rgba(49, 94, 94, %1); }")
              .arg(alpha));
      ui_.bonusPoints->setStyleSheet(
          QStringLiteral("color: rgba(116, 239, 205, %1);").arg(alpha));
      ui_.bonusRows->setStyleSheet(
          QStringLiteral("color: rgba(234, 244, 250, %1);").arg(alpha));
    }
  }

  void RefreshView() {
    const Screen screen = session_.screen();
    if (screen == Screen::kExit) {
      return;
    }
    const ScoreRecord& score = scores_.record();
    const QString best = BestValue(score);
    if (screen == Screen::kMenu) {
      ui_.pages->setCurrentWidget(ui_.menuPage);
      SetNumberText(ui_.menuRecordValue, best, 14);
      ui_.menuModeValue->setText(RoundOptionsText(options_.game));
      ui_.menuErrorValue->setText(ScoreReadFailed(score)
                                      ? QStringLiteral("暂时无法读取最高分")
                                      : QString());
      ui_.menuBoard->setPixmap(
          MenuBoardImage(ui_.menuBoard->size(), PixelRatio(), options_));
      return;
    }

    const Game& game = *session_.game();
    const bool running = screen == Screen::kRunning;
    const bool paused = screen == Screen::kPaused;
    const bool result = screen == Screen::kResult;
    ui_.pages->setCurrentWidget(ui_.playPage);
    const auto seed = session_.challenge_seed();
    const QString mode = RoundOptionsText(game.options());
    ui_.playModeValue->setText(seed ? QStringLiteral("种子挑战 · %1").arg(mode)
                                    : mode);
    ui_.scoreTitle->setText(result ? QStringLiteral("最终分数")
                                   : QStringLiteral("本局分数"));
    SetNumberText(ui_.scoreValue, QString::number(game.score()), 7);
    ui_.levelValue->setText(QString::number(game.level()));
    ui_.linesValue->setText(QString::number(game.cleared_rows()));
    ui_.recordTitle->setText(seed ? QStringLiteral("挑战种子")
                                  : QStringLiteral("最高分"));
    ui_.recordValue->setTextInteractionFlags(seed ? Qt::TextSelectableByMouse
                                                  : Qt::NoTextInteraction);
    SetNumberText(ui_.recordValue, seed ? QString::number(*seed) : best, 8);
    if (result) {
      ui_.nextView->clear();
    } else {
      ui_.nextView->setPixmap(NextPieceImage(ui_.nextView->size(), PixelRatio(),
                                             game.next_piece(),
                                             options_.style));
    }

    const QString replay =
        seed ? QStringLiteral("再挑战") : QStringLiteral("再来一局");
    ui_.primaryPlayButton->setText(running  ? QStringLiteral("暂停")
                                   : paused ? QStringLiteral("继续")
                                            : replay);
    ui_.secondaryPlayButton->setText(running ? QStringLiteral("重开")
                                             : QStringLiteral("返回菜单"));
    ui_.roundOverlay->setVisible(!running);
    ui_.overlayTitle->setText(paused ? QStringLiteral("暂停")
                                     : QStringLiteral("本局结束"));
    ui_.overlayHelp->setText(paused ? QStringLiteral("P  继续游戏")
                                    : QStringLiteral("Enter  %1").arg(replay));

    QString error;
    if (!seed && result && save_error_ != ScoreSaveError::kNone) {
      error = QStringLiteral("最高分保存失败，原纪录已保留");
    } else if (!seed && ScoreReadFailed(score)) {
      error = QStringLiteral("暂时无法读取最高分");
    }
    ui_.playHelp->setVisible(error.isEmpty());
    ui_.playErrorValue->setText(error);
    RefreshBoard(game);
  }

  void OpenChallenge() {
    auto* dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    Ui::SeedForm ui;
    ui.setupUi(dialog);

    auto* seed = ui.seedEdit;
    seed->setValidator(new QRegularExpressionValidator(
        QRegularExpression(QStringLiteral("[0-9]{1,10}")), seed));
    const auto randomize = [seed] {
      seed->setText(QString::number(QRandomGenerator::global()->generate()));
      seed->setFocus();
      seed->selectAll();
    };
    connect(ui.randomButton, &QPushButton::clicked, dialog, randomize);
    connect(seed, &QLineEdit::textChanged, dialog,
            [seed, start = ui.challengeStartButton](const QString& text) {
              bool in_range = false;
              text.toUInt(&in_range);
              start->setEnabled(seed->hasAcceptableInput() && in_range);
            });
    connect(dialog, &QDialog::accepted, this,
            [this, seed] { Advance(Action::kStart, seed->text().toUInt()); });
    randomize();
    dialog->open();
  }

  void OpenSettings() {
    auto* dialog = new SettingsDialog(this, options_);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog] {
      options_ = dialog->options();
      session_.SetNextGameOptions(options_.game);
      RefreshView();
      if (!SaveGuiOptions(options_)) {
        QMessageBox::warning(this, QStringLiteral("游戏设置"),
                             QStringLiteral("设置已应用，无法保存到本机。"));
      }
    });
    dialog->open();
  }

  void ClearFeedbackAnimation() {
    feedback_timer_.stop();
    feedback_.reset();
  }

  void Advance(Action action,
               std::optional<std::uint32_t> seed = std::nullopt) {
    const Screen previous = session_.screen();
    const auto old_score = session_.game() ? session_.game()->score() : 0;
    const auto now = Session::Clock::now();
    const bool changed = seed ? session_.StartChallenge(*seed, now)
                              : session_.Advance(action, now);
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
    if (previous != Screen::kResult && screen == Screen::kResult &&
        !session_.challenge_seed()) {
      save_error_ = scores_.Update(session_.game()->score());
    }
    if (changed) {
      RefreshView();
    }

    if (const auto deadline = session_.next_drop()) {
      const auto remaining = std::chrono::ceil<std::chrono::milliseconds>(
          *deadline - Session::Clock::now());
      drop_timer_.start(std::max(remaining, std::chrono::milliseconds{1}));
    } else {
      drop_timer_.stop();
    }
  }

  QGraphicsScene scene_;
  Ui::GameForm ui_;
  QString bonus_panel_style_;
  int bonus_strength_ = 0;
  GuiOptions options_ = LoadGuiOptions();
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
