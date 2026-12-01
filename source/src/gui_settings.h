#ifndef SOURCE_SRC_GUI_SETTINGS_H_
#define SOURCE_SRC_GUI_SETTINGS_H_

#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QString>

#include "tetris/game.h"

namespace tetris {

enum class BlockStyle { kClassic, kMatte, kGlass };

struct GuiOptions {
  GameOptions game;
  BlockStyle style = BlockStyle::kClassic;
};

QString DifficultyName(Difficulty difficulty);
GuiOptions LoadGuiOptions();
bool SaveGuiOptions(const GuiOptions& options);

class SettingsDialog : public QDialog {
 public:
  SettingsDialog(QWidget* parent, const GuiOptions& options);
  GuiOptions options() const;

 private:
  QCheckBox* show_landing_;
  QButtonGroup* difficulties_;
  QButtonGroup* styles_;
};

}  // namespace tetris

#endif  // SOURCE_SRC_GUI_SETTINGS_H_
