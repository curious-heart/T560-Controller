#pragma once
#include "panel.h"

class Window : public QMainWindow {
  public:
    explicit Window(bool demo = false);
    bool addDevice(Endpoint e);
    Panel *panel(int index) const;

  protected:
    void closeEvent(QCloseEvent *event) override;

  private:
    QListWidget *list;
    QStackedWidget *stack;
    QLabel *count;
    bool isolated;
    void edit(int index);
    void remove();
    void save();
    void updateList();
};
