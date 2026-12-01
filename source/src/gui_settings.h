#ifndef SOURCE_SRC_GUI_SETTINGS_H_
#define SOURCE_SRC_GUI_SETTINGS_H_

#include <QDialog>
#include <QString>

#include "tetris/game.h"
#include "ui_settings_dialog.h"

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
  Ui::SettingsForm ui_;
};

}  // namespace tetris

#endif  // SOURCE_SRC_GUI_SETTINGS_H_
