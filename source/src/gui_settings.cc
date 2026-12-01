#include "gui_settings.h"

#include <QDialogButtonBox>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>
#include <QVBoxLayout>

#include "gui_view.h"

namespace tetris {
namespace {

const QStringList kDifficultyNames = {
    QStringLiteral("宝宝模式"), QStringLiteral("简单"), QStringLiteral("普通"),
    QStringLiteral("困难"),     QStringLiteral("地狱"),
};
const QStringList kStyleNames = {
    QStringLiteral("经典"),
    QStringLiteral("磨砂"),
    QStringLiteral("玻璃"),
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

QButtonGroup* AddChoices(QVBoxLayout& layout, const QStringList& labels,
                         int selected) {
  auto* row = new QHBoxLayout;
  row->setSpacing(8);
  auto* choices = new QButtonGroup(layout.parentWidget());
  for (int i = 0; i < labels.size(); ++i) {
    auto* button = new QPushButton(labels.at(i));
    button->setCheckable(true);
    button->setAutoDefault(false);
    choices->addButton(button, i);
    row->addWidget(button, 1);
  }
  choices->button(selected)->setChecked(true);
  layout.addLayout(row);
  return choices;
}

void AddHeading(QVBoxLayout& layout, const QString& text) {
  auto* heading = new QLabel(text);
  heading->setObjectName(QStringLiteral("sectionHeading"));
  layout.addWidget(heading);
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
      ReadChoice(file, QStringLiteral("blockStyle"), kStyleNames.size(),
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
  setWindowTitle(QStringLiteral("游戏设置"));
  setStyleSheet(QStringLiteral(R"css(
    QDialog { background: #0d1621; }
    QLabel, QCheckBox { color: #eaf4fa; font-size: 15px; }
    QLabel#sectionHeading { font-size: 18px; font-weight: bold; }
    QLabel#settingHint { color: #9ab1c2; }
    QCheckBox { spacing: 9px; padding: 4px 0; }
    QPushButton {
      color: #eaf4fa; background: #162332; border: 1px solid #2b3e50;
      border-radius: 7px; padding: 8px 13px; font-size: 15px;
    }
    QPushButton:hover, QPushButton:focus { border-color: #74efcd; }
    QPushButton:checked, QPushButton#saveOptions {
      color: #0a121c; background: #74efcd; border-color: #74efcd;
      font-weight: bold;
    }
    QPushButton#saveOptions:hover { background: #a0f7dd; }
  )css"));

  auto* layout = new QVBoxLayout(this);
  layout->setSizeConstraint(QLayout::SetFixedSize);
  layout->setContentsMargins(24, 21, 24, 21);
  layout->setSpacing(9);
  layout->addStrut(500);

  show_landing_ = new QCheckBox;
  show_landing_->setObjectName(QStringLiteral("showLanding"));
  const auto show_prediction_status = [this](bool enabled) {
    show_landing_->setText(enabled ? QStringLiteral("落点预测 · 已开启")
                                   : QStringLiteral("落点预测 · 已关闭"));
  };
  connect(show_landing_, &QCheckBox::toggled, this, show_prediction_status);
  show_landing_->setChecked(options.game.show_landing);
  show_prediction_status(show_landing_->isChecked());
  layout->addWidget(show_landing_);
  auto* bonus = new QLabel(QStringLiteral("关闭预测后，消行得分 ×1.5"));
  bonus->setObjectName(QStringLiteral("settingHint"));
  layout->addWidget(bonus);

  layout->addSpacing(10);
  AddHeading(*layout, QStringLiteral("游戏难度"));
  difficulties_ = AddChoices(*layout, kDifficultyNames,
                             static_cast<int>(options.game.difficulty));
  difficulties_->setObjectName(QStringLiteral("difficultyChoices"));
  auto* speed = new QLabel;
  speed->setObjectName(QStringLiteral("settingHint"));
  layout->addWidget(speed);
  const auto show_speed = [speed](int choice) {
    const auto interval = DropInterval(static_cast<Difficulty>(choice), 1);
    speed->setText(
        QStringLiteral("开局每格 %1 毫秒，升级后加速").arg(interval.count()));
  };
  connect(difficulties_, &QButtonGroup::idClicked, this, show_speed);
  show_speed(difficulties_->checkedId());

  layout->addSpacing(10);
  AddHeading(*layout, QStringLiteral("方块风格"));
  styles_ = AddChoices(*layout, kStyleNames, static_cast<int>(options.style));
  styles_->setObjectName(QStringLiteral("styleChoices"));
  auto* preview = new QLabel;
  preview->setObjectName(QStringLiteral("stylePreview"));
  preview->setAccessibleName(QStringLiteral("方块风格预览"));
  layout->addWidget(preview, 0, Qt::AlignHCenter);
  const auto show_style = [preview](int choice) {
    preview->setPixmap(StylePreview(static_cast<BlockStyle>(choice),
                                    preview->devicePixelRatioF()));
  };
  connect(styles_, &QButtonGroup::idClicked, this, show_style);
  show_style(styles_->checkedId());

  layout->addSpacing(6);
  auto* buttons = new QDialogButtonBox;
  auto* save = buttons->addButton(QStringLiteral("保存设置"),
                                  QDialogButtonBox::AcceptRole);
  save->setObjectName(QStringLiteral("saveOptions"));
  save->setDefault(true);
  buttons->addButton(QStringLiteral("取消"), QDialogButtonBox::RejectRole);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  layout->addWidget(buttons);
}

GuiOptions SettingsDialog::options() const {
  return {{static_cast<Difficulty>(difficulties_->checkedId()),
           show_landing_->isChecked()},
          static_cast<BlockStyle>(styles_->checkedId())};
}

}  // namespace tetris
