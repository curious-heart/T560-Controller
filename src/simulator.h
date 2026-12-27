#pragma once
#include "model.h"

class Simulator {
    struct State {
        Channels ch;
        QString trigger = "REM", term = "50R", gate = "OFF", active = "POS", load = "HIZ", clock = "OUT";
        double level = 1.25, freq = 10000;
        quint32 divisor = 0, n = 16, m = 64;
        int trim = 2048;
        bool burst = false, automatic = true, verbose = false;
    } now, saved;
    Channels pending;
    QElapsedTimer timer;
    quint32 shots = 0;
    QString one(QString cmd);

  public:
    Simulator();
    QString process(QString line);
};
