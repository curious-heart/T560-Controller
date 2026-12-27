#pragma once
#include <QtCore>
#include <array>
static_assert(QT_VERSION == QT_VERSION_CHECK(5, 15, 2), "Requires Qt 5.15.2");

struct Endpoint {
    QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString name = "T560", type = "SIM", host, portName;
    int port = 2000, baud = 38400, bits = 8, parity = 0, stop = 1, timeout = 2000;
    bool startup = false, reconnect = false;
    QString address() const;
    QString key() const;
    QVariantMap save() const;
    static Endpoint load(const QVariantMap &map);
};

struct Pulse {
    qint64 delay = 0, width = 2000000;
    int mode = 0; // POS ON, NEG ON, POS OFF, NEG OFF
    bool operator==(const Pulse &p) const { return delay == p.delay && width == p.width && mode == p.mode; }
    bool valid() const;
    QString response(int index) const;
    QString command(int index) const;
};
using Channels = std::array<Pulse, 4>;
inline const QStringList units{"ps", "ns", "µs", "ms", "s"};
QString timeText(qint64 ps, int unit);
qint64 parseTime(QString text, int unit);
double maxRate(const Channels &ch);
bool parsePulse(QString line, int index, Pulse &result);
QString errorText(const QString &report);
