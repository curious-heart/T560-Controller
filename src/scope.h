#pragma once
#include "model.h"
#include <QWidget>
class Scope : public QWidget {
  public:
    explicit Scope(QWidget *parent = nullptr);
    Channels data;
    bool burst = false;
    quint32 n = 2, m = 5;
    void fit();
    void zoom(double factor, double anchor = 0.5);

  protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;

  private:
    double start = 0, span = 1e6, cursors[2] = {-1, -1};
    int cursorIndex = 0, last = 0;
    double at(int x) const;
};
