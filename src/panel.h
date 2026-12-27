#pragma once
#include "session.h"
#include "scope.h"
#include <QtWidgets>

class Panel : public QWidget {
  public:
    Panel(Endpoint e, QWidget *parent = nullptr);
    Session session;
    std::function<void()> notify;
    void toggle();
    void refresh(bool force = false);
    bool dirty() const;
    bool loadFile(QString file);
    bool saveFile(QString file);

  private:
    bool eventFilter(QObject *obj, QEvent *ev) override;
    QJsonObject readback;
    struct Row {
        QLineEdit *name, *delay, *width;
        QComboBox *mode, *unit;
        QLabel *end, *state;
        int lastUnit = 1;
    } rows[4];
    Scope *scope, *burstScope;
    QLabel *title, *status, *summary, *info, *rate, *pendingLabel, *burstInfo;
    QPlainTextEdit *log, *report;
    QComboBox *source, *term, *gate, *polarity, *load, *clockMode, *history, *spacingUnit;
    QCheckBox *burst;
    QLineEdit *divisor, *freq, *n, *m, *spacing;
    QDoubleSpinBox *level;
    QSpinBox *trim;
    QPushButton *link, *fire, *single, *applyAll;
    QList<QPushButton *> writes;
    QMap<QString, QWidget *> fields;
    QTabWidget *tabs;
    Channels actual, pending;
    bool ready = false, editing = false, automatic = true, loading = false, needsFit = true;
    QString trigger, gateState;
    double runningHz = 0;
    void makeChannels();
    void makeSettings();
    void makeTools();
    void updateState();
    void preview();
    void showRow(int i, Pulse p);
    bool draft(Channels &out);
    bool decode(QString text, bool force);
    void apply(int index = -1, QString quad = {});
    void configure(QString group);
    bool ask(QString text);
    void warn(QString text);
    void action(QString cmd, QString confirm = {});
    void raw(QString cmd);
    void append(QString line);
    void ratePreview();
    QJsonObject settings() const;
    QPushButton *button(QString label, std::function<void()> fn, bool online = true);
    QComboBox *choice(QString key, QStringList values);
    QLineEdit *number(QString key, QString value);
    QVBoxLayout *page(QString name);
};
