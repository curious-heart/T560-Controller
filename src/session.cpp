#include "session.h"
#include <QTcpSocket>
#include <QSerialPort>

Session::Session(QObject *parent) : QObject(parent) {
    for (auto t : {&deadline, &quiet, &retry})
        t->setSingleShot(true);
    connect(&deadline, &QTimer::timeout, this, [this] { fail("响应超时，状态未知"); });
    connect(&quiet, &QTimer::timeout, this, [this] { complete(); });
    connect(&retry, &QTimer::timeout, this, [this] { open(); });
}
void Session::close() {
    ++generation;
    retry.stop();
    deadline.stop();
    quiet.stop();
    queue.clear();
    current = {};
    buffer.clear();
    active = online = opening = false;
    if (io) {
        io->disconnect(this);
        io->close();
        io->deleteLater();
        io = nullptr;
    }
    state = "未连接";
    if (changed)
        changed();
}
void Session::fail(const QString &reason) {
    close();
    state = reason;
    if (log)
        log("错误  " + reason + "。已清空队列，请核实设备状态。");
    if (device.reconnect) {
        retry.start(4000);
        state += " · 等待重连";
    }
    if (changed)
        changed();
}
void Session::open() {
    if (online || opening)
        return;
    close();
    opening = true;
    state = "正在连接";
    if (changed)
        changed();
    deadline.start(device.timeout + 2000);
    if (device.type == "SIM") {
        connected();
        return;
    }
    if (device.type == "TCP") {
        auto socket = new QTcpSocket(this);
        io = socket;
        connect(socket, &QTcpSocket::connected, this, [this] { connected(); });
        connect(socket, &QTcpSocket::errorOccurred, this,
                [this, socket](auto) { fail(socket->errorString()); });
        connect(socket, &QTcpSocket::disconnected, this, [this] { fail("对端已断开"); });
        connect(io, &QIODevice::readyRead, this, [this] { receive(io->readAll()); });
        socket->connectToHost(device.host, quint16(device.port));
    } else if (device.type == "COM") {
        auto port = new QSerialPort(this);
        io = port;
        port->setPortName(device.portName);
        if (!port->setBaudRate(device.baud) || !port->setDataBits(QSerialPort::DataBits(device.bits)) ||
            !port->setParity(QSerialPort::Parity(device.parity)) ||
            !port->setStopBits(QSerialPort::StopBits(device.stop)) || !port->open(QIODevice::ReadWrite)) {
            fail(port->errorString());
            return;
        }
        connect(port, &QSerialPort::errorOccurred, this, [this, port](auto e) {
            if (e != QSerialPort::NoError)
                fail(port->errorString());
        });
        connect(io, &QIODevice::readyRead, this, [this] { receive(io->readAll()); });
        connected();
    } else
        fail("未知接口");
}
void Session::connected() {
    deadline.stop();
    state = "正在识别";
    online = true;
    send("ID", [this](QString r) {
        if (!r.contains("T560", Qt::CaseInsensitive)) {
            fail("无法识别 T560");
            return;
        }
        state = r.simplified();
        opening = false;
        if (onReady)
            onReady();
        if (changed)
            changed();
    });
}
bool Session::send(QString cmd, Reply done, bool priority) {
    cmd = cmd.trimmed();
    if (!online || cmd.isEmpty() || cmd.size() > 255 || cmd.contains(QRegularExpression("[^ -~]")) ||
        cmd.contains(':') || cmd.contains(";;") || cmd.startsWith(';') || cmd.endsWith(';')) {
        if (log)
            log("未发送：请检查连接、ASCII 内容和长度（最多 255 字符）");
        return false;
    }
    if (priority) {
        // A subsequent abort must not discard a pending request to inhibit triggers.
        bool inhibit = cmd == "FE" && std::any_of(queue.cbegin(), queue.cend(),
                                                  [](const Job &j) { return j.cmd == "TR OF"; });
        queue.clear();
        if (inhibit)
            queue.enqueue({"TR OF", {}});
        superseded = active;
    }
    queue.enqueue({cmd, done});
    next();
    return true;
}
void Session::next() {
    if (active || !online || queue.isEmpty())
        return;
    active = true;
    superseded = false;
    current = queue.dequeue();
    buffer.clear();
    if (log)
        log("TX   " + current.cmd);
    if (changed)
        changed();
    qint64 wait = 0;
    for (QString cmd : current.cmd.split(';')) {
        cmd = cmd.simplified().toUpper();
        if (cmd.startsWith("WA"))
            wait += cmd.section(' ', 1).toUInt() / 1000;
        if (cmd.startsWith("RS"))
            wait += 5000;
    }
    deadline.start(int(qMin<qint64>(wait + device.timeout, INT_MAX)));
    if (io) {
        QByteArray packet = current.cmd.toLatin1() + '\r';
        if (io->write(packet) != packet.size())
            fail("写入失败");
    } else {
        auto token = generation;
        QTimer::singleShot(4, this, [this, token] {
            if (generation == token && active)
                receive(simulator.process(current.cmd).toLatin1() + "\r\n");
        });
    }
}
void Session::receive(QByteArray data) {
    if (!active) {
        if (log)
            log("额外回复  " + QString::fromLatin1(data));
        return;
    }
    quiet.stop();
    buffer += data;
    if (buffer.size() > 65536) {
        fail("回包过长");
        return;
    }
    if (!buffer.endsWith('\n'))
        return;
    QString op = current.cmd.left(2).toUpper();
    if (buffer.contains("??")) {
        complete();
        return;
    }
    if (op == "ST" && !QString::fromLatin1(buffer).contains(
                          QRegularExpression(R"(\bCH\s+D\s+)", QRegularExpression::CaseInsensitiveOption)))
        return;
    // HELP has no documented final marker. Wait for an idle interval after a complete line.
    if (op == "HE" || op == "ST")
        quiet.start(device.type == "SIM" ? 1 : op == "HE" ? 350 : 60);
    else
        complete();
}
void Session::complete() {
    if (!active)
        return;
    deadline.stop();
    quiet.stop();
    auto job = current;
    auto answer = QString::fromLatin1(buffer).trimmed();
    if (log)
        log("RX   " + answer);
    if (answer.contains("??") || answer.isEmpty() ||
        (job.cmd.contains(';') && answer.count(';') != job.cmd.count(';'))) {
        fail("命令错误或回复不完整，部分设置可能已生效");
        return;
    }
    // GUI setters require one OK per command, before dependent writes can run.
    if (!job.done && job.cmd.left(2).toUpper() != "RS") {
        for (auto r : answer.split(';'))
            if (r.trimmed() != "OK") {
                fail("未确认写入");
                return;
            }
    }
    current = {};
    buffer.clear();
    if (job.done && !superseded)
        job.done(answer);
    active = false;
    if (changed)
        changed();
    next();
}
