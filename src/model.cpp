#include "model.h"

QString Endpoint::address() const {
    if (type == "TCP")
        return host + ":" + QString::number(port);
    if (type == "COM")
        return portName + " · " + QString::number(baud);
    return "离线模拟";
}
QString Endpoint::key() const {
    return type + "/" + (type == "SIM" ? id : type == "COM" ? portName : address()).toLower();
}
QVariantMap Endpoint::save() const {
    return {{"id", id},
            {"name", name},
            {"type", type},
            {"host", host},
            {"portName", portName},
            {"port", port},
            {"baud", baud},
            {"bits", bits},
            {"parity", parity},
            {"stop", stop},
            {"timeout", timeout},
            {"startup", startup},
            {"reconnect", reconnect}};
}
Endpoint Endpoint::load(const QVariantMap &m) {
    Endpoint e;
    e.id = m.value("id", e.id).toString();
    e.name = m.value("name", e.name).toString();
    e.type = m.value("type", e.type).toString();
    e.host = m.value("host").toString();
    e.portName = m.value("portName").toString();
    e.port = m.value("port", 2000).toInt();
    e.baud = m.value("baud", 38400).toInt();
    e.bits = m.value("bits", 8).toInt();
    e.parity = m.value("parity", 0).toInt();
    e.stop = m.value("stop", 1).toInt();
    e.timeout = qBound(500, m.value("timeout", 2000).toInt(), 30000);
    e.startup = m.value("startup").toBool();
    e.reconnect = m.value("reconnect").toBool();
    return e;
}

bool Pulse::valid() const {
    return mode >= 0 && mode <= 3 && delay >= 0 && width >= 2000 && delay <= 10000000000000LL &&
           width <= 10000000000000LL && !(delay % 10 || width % 10);
}
QString timeText(qint64 ps, int unit) {
    QString s = QString::number(ps);
    if (!unit)
        return s;
    int digits = unit * 3;
    s = s.rightJustified(digits + 1, '0');
    s.insert(s.size() - digits, '.');
    while (s.endsWith('0'))
        s.chop(1);
    if (s.endsWith('.'))
        s.chop(1);
    return s;
}
qint64 parseTime(QString text, int unit) {
    static const QRegularExpression re(R"(^([0-9]{1,14})(?:\.([0-9]{1,14}))?$)");
    auto m = re.match(text.trimmed());
    if (!m.hasMatch() || unit < 0 || unit > 4)
        return -1;
    QString frac = m.captured(2);
    while (frac.endsWith('0'))
        frac.chop(1);
    if (frac.size() > unit * 3)
        return -1;
    bool ok = false;
    auto value = (m.captured(1) + frac.leftJustified(unit * 3, '0')).toLongLong(&ok);
    return ok && value <= 10000000000000LL ? value : -1;
}
QString Pulse::response(int i) const {
    return QString("Ch %1 %2 %3 Dly %4 Wid %5")
        .arg(QChar('A' + i))
        .arg(mode % 2 ? "NEG" : "POS", mode < 2 ? "ON" : "OFF", timeText(delay, 4), timeText(width, 4));
}
QString Pulse::command(int i) const {
    return QString("%1D %2n;%1W %3n;%1S %4;%1S %5")
        .arg(QChar('A' + i))
        .arg(timeText(delay, 1), timeText(width, 1), mode % 2 ? "NE" : "PO", mode < 2 ? "ON" : "OF");
}
bool parsePulse(QString line, int i, Pulse &out) {
    static const QRegularExpression re(
        R"(^CH\s+([A-D])\s+(POS|NEG)\s+(ON|OFF)\s+DLY\s+([\d.]+)\s+WID\s+([\d.]+)$)");
    auto m = re.match(line.remove(',').trimmed().toUpper());
    if (!m.hasMatch() || m.captured(1) != QChar('A' + i))
        return false;
    Pulse p{parseTime(m.captured(4), 4), parseTime(m.captured(5), 4),
            (m.captured(2) == "NEG" ? 1 : 0) + (m.captured(3) == "OFF" ? 2 : 0)};
    if (!p.valid())
        return false;
    out = p;
    return true;
}
double maxRate(const Channels &ch) {
    qint64 end = 0;
    for (auto &p : ch)
        if (p.mode < 2)
            end = qMax(end, p.delay + p.width);
    return qMin(16e6, 1e12 / (end + 60000));
}
QString errorText(const QString &report) {
    QStringList reasons;
    const QMap<QString, QString> flags = {{"XTRIM", "时钟微调丢失"},   {"RECAL", "恢复配置失败"},
                                          {"CALIB", "校准表丢失"},     {"LOGIC", "逻辑异常"},
                                          {"XLOCK", "外部时钟未锁定"}, {"TUNE", "上电校准异常"},
                                          {"DPLL", "数字锁相环不稳定"}};
    for (auto it = flags.begin(); it != flags.end(); ++it)
        if (report.contains(it.key(), Qt::CaseInsensitive))
            reasons << it.value();
    return reasons.join("，");
}
