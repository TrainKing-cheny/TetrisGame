#include "gui_settings.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>

#include "gui_view.h"

namespace tetris {
namespace {

const QStringList kDifficultyNames = {
    QStringLiteral("宝宝模式"), QStringLiteral("简单"), QStringLiteral("普通"),
    QStringLiteral("困难"),     QStringLiteral("地狱"),
};
QString SettingsPath() {
  QString root = qEnvironmentVariable("LOCALAPPDATA");
  if (!QDir::isAbsolutePath(root)) {
    root =
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
  }
  return QDir(root).filePath(QStringLiteral("CourseTetris/settings.ini"));
}

int ReadChoice(const QSettings& file, const QString& key, int count,
               int default_value) {
  bool ok;
  const int value = file.value(key).toInt(&ok);
  return ok && value >= 0 && value < count ? value : default_value;
}

}  // namespace

QString DifficultyName(Difficulty difficulty) {
  return kDifficultyNames.at(static_cast<int>(difficulty));
}

GuiOptions LoadGuiOptions() {
  const QSettings file(SettingsPath(), QSettings::IniFormat);
  GuiOptions options;
  options.game.show_landing = ReadChoice(file, QStringLiteral("showLanding"), 2,
                                         options.game.show_landing);
  options.game.difficulty = static_cast<Difficulty>(
      ReadChoice(file, QStringLiteral("difficulty"), kDifficultyNames.size(),
                 static_cast<int>(options.game.difficulty)));
  options.style = static_cast<BlockStyle>(
      ReadChoice(file, QStringLiteral("blockStyle"),
                 static_cast<int>(BlockStyle::kGlass) + 1,
                 static_cast<int>(options.style)));
  return options;
}

bool SaveGuiOptions(const GuiOptions& options) {
  QSettings file(SettingsPath(), QSettings::IniFormat);
  file.setValue(QStringLiteral("showLanding"),
                options.game.show_landing ? 1 : 0);
  file.setValue(QStringLiteral("difficulty"),
                static_cast<int>(options.game.difficulty));
  file.setValue(QStringLiteral("blockStyle"), static_cast<int>(options.style));
  file.sync();
  return file.status() == QSettings::NoError;
}

SettingsDialog::SettingsDialog(QWidget* parent, const GuiOptions& options)
    : QDialog(parent) {
  ui_.setupUi(this);
  ui_.difficultyChoices->setId(ui_.babyDifficulty,
                               static_cast<int>(Difficulty::kBaby));
  ui_.difficultyChoices->setId(ui_.easyDifficulty,
                               static_cast<int>(Difficulty::kEasy));
  ui_.difficultyChoices->setId(ui_.normalDifficulty,
                               static_cast<int>(Difficulty::kNormal));
  ui_.difficultyChoices->setId(ui_.hardDifficulty,
                               static_cast<int>(Difficulty::kHard));
  ui_.difficultyChoices->setId(ui_.hellDifficulty,
                               static_cast<int>(Difficulty::kHell));
  ui_.styleChoices->setId(ui_.classicStyle,
                          static_cast<int>(BlockStyle::kClassic));
  ui_.styleChoices->setId(ui_.matteStyle, static_cast<int>(BlockStyle::kMatte));
  ui_.styleChoices->setId(ui_.glassStyle, static_cast<int>(BlockStyle::kGlass));

  ui_.showLanding->setChecked(options.game.show_landing);
  ui_.difficultyChoices->button(static_cast<int>(options.game.difficulty))
      ->setChecked(true);
  ui_.styleChoices->button(static_cast<int>(options.style))->setChecked(true);

  const auto update_prediction = [this](bool enabled) {
    ui_.showLanding->setText(enabled ? QStringLiteral("落点预测 · 已开启")
                                     : QStringLiteral("落点预测 · 已关闭"));
  };
  const auto update_speed = [this](int choice) {
    const auto interval = DropInterval(static_cast<Difficulty>(choice), 1);
    ui_.speedHint->setText(
        QStringLiteral("开局每格 %1 毫秒，升级后加速").arg(interval.count()));
  };
  const auto update_style = [this](int choice) {
    ui_.stylePreview->setPixmap(
        StylePreview(static_cast<BlockStyle>(choice),
                     ui_.stylePreview->devicePixelRatioF()));
  };

  connect(ui_.showLanding, &QCheckBox::toggled, this, update_prediction);
  connect(ui_.difficultyChoices, &QButtonGroup::idClicked, this, update_speed);
  connect(ui_.styleChoices, &QButtonGroup::idClicked, this, update_style);
  update_prediction(ui_.showLanding->isChecked());
  update_speed(ui_.difficultyChoices->checkedId());
  update_style(ui_.styleChoices->checkedId());
}

GuiOptions SettingsDialog::options() const {
  return {{static_cast<Difficulty>(ui_.difficultyChoices->checkedId()),
           ui_.showLanding->isChecked()},
          static_cast<BlockStyle>(ui_.styleChoices->checkedId())};
}

}  // namespace tetris
