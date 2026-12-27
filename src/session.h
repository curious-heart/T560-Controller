#pragma once
#include "simulator.h"
#include <functional>
#include <algorithm>

class Session : public QObject {
  public:
    using Reply = std::function<void(QString)>;
    explicit Session(QObject *parent);
    Endpoint device;
    std::function<void()> changed, onReady;
    std::function<void(QString)> log;
    void open();
    void close();
    bool send(QString cmd, Reply done = {}, bool priority = false);
    bool online = false, opening = false;
    QString state = "未连接";
    bool busy() const { return active || !queue.isEmpty(); }

  private:
    struct Job {
        QString cmd;
        Reply done;
    };
    Simulator simulator;
    QIODevice *io = nullptr;
    QTimer deadline, quiet, retry;
    QQueue<Job> queue;
    Job current;
    QByteArray buffer;
    bool active = false, superseded = false;
    quint64 generation = 0;
    void next();
    void receive(QByteArray data);
    void complete();
    void connected();
    void fail(const QString &reason);
};
