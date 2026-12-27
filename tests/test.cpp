#include "window.h"
#include <QtTest/QTest>
#include <QTcpServer>
#include <QTcpSocket>
#include <cstdio>

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #expr);                                          \
            return 1;                                                                                        \
        }                                                                                                    \
    } while (0)
namespace {
bool waitFor(std::function<bool()> ok, int ms = 2000) {
    QElapsedTimer t;
    t.start();
    while (!ok() && t.elapsed() < ms)
        QTest::qWait(10);
    return ok();
}
QPushButton *findButton(QWidget *w, QString name) {
    for (auto b : w->findChildren<QPushButton *>())
        if (b->text() == name)
            return b;
    return nullptr;
}
void acceptConfirm() {
    QTimer::singleShot(40, [] {
        if (auto box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget()))
            box->button(QMessageBox::Yes)->click();
    });
}
} // namespace
int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    QApplication app(argc, argv);
    QTemporaryDir tmp;
    CHECK(tmp.isValid());
    app.setOrganizationName("T560Tests");
    app.setApplicationName("Temporary");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, tmp.path());
    for (auto t : {0LL, 10LL, 2000LL, 1234567890120LL, 10000000000000LL})
        for (int u = 0; u < 5; u++)
            CHECK(parseTime(timeText(t, u), u) == t);
    CHECK(parseTime("0.00000000001", 4) == 10);
    CHECK(parseTime("10.00000000001", 4) < 0);
    CHECK(parseTime("1e-9", 4) < 0 && parseTime("-10", 1) < 0);
    Pulse p;
    CHECK(parsePulse("Ch A NEG OFF Dly 00.000,000,000,010 Wid 00.000,000,002,000", 0, p));
    CHECK(p.delay == 10 && p.width == 2000 && p.mode == 3);
    CHECK(!parsePulse("Ch A POS ON Dly 0 Wid 0.000000001", 0, p));
    CHECK(!parsePulse("Ch A POS ON Dly 0.000000000001 Wid 1", 0, p));
    Channels ch;
    CHECK(maxRate(ch) == 1e12 / 2060000);
    for (auto &a : ch)
        a.mode = 2;
    CHECK(maxRate(ch) == 16e6);
    Simulator sim;
    CHECK(sim.process("AU 0;AD 10n;AS NE;AS OF") == "OK;OK;OK;OK");
    CHECK(sim.process("AS") != sim.process("AP"));
    CHECK(sim.process("UN") == "OK" && sim.process("AS") == sim.process("AP"));
    CHECK(sim.process("QD 30n;QW 20n;IN;AU 1") == "OK;OK;OK;OK");
    CHECK(sim.process("DD") == "0.00000003");
    CHECK(sim.process("TR RE;FI;SH") == "OK;OK;1");
    CHECK(sim.process("BAD;FI") == "??" && sim.process("SH") == "1");
    CHECK(sim.process("BN 3;BM 5;GA RE;GA FI;SH") == "OK;OK;OK;OK;4");
    CHECK(sim.process("SA;CT 321;RE;CT") == "OK;OK;OK;2048");
    puts("PASS model and simulator");
    Window w(true);
    w.setAttribute(Qt::WA_DontShowOnScreen);
    w.resize(1340, 850);
    w.show();
    Panel *a = w.panel(0);
    CHECK(waitFor([&] { return a->session.online && !a->session.busy(); }));
    CHECK(!a->dirty());
    auto box = a->findChild<QLineEdit *>("ADelay");
    CHECK(box);
    auto fire = findButton(a, "单次触发");
    CHECK(fire && fire->isEnabled());
    auto tabs = a->findChild<QTabWidget *>();
    CHECK(tabs && tabs->count() == 7);
    for (int i = 0; i < 7; i++) {
        tabs->setCurrentIndex(i);
        QTest::qWait(20);
        CHECK(w.grab().save("build/page" + QString::number(i) + ".png"));
    }
    tabs->setCurrentIndex(0);
    box->setText("20.01");
    CHECK(a->dirty());
    QString file = tmp.filePath("recipe.json");
    CHECK(a->saveFile(file));
    box->setText("100");
    CHECK(a->loadFile(file) && box->text() == "20.01");
    QFile bad(file);
    CHECK(bad.open(QIODevice::WriteOnly));
    bad.write("{}");
    bad.close();
    CHECK(!a->loadFile(file) && box->text() == "20.01");
    Endpoint other;
    other.startup = true;
    other.name = "Second";
    CHECK(w.addDevice(other) && !w.addDevice(other));
    auto b = w.panel(1);
    CHECK(waitFor([&] { return b->session.online && !b->session.busy(); }));
    CHECK(box->text() == "20.01" && b->findChild<QLineEdit *>("ADelay")->text() == "0");
    acceptConfirm();
    findButton(a, "应用四路并核对")->click();
    CHECK(waitFor([&] { return !a->session.busy(); }));
    CHECK(!a->dirty() && a->session.online);
    QString ra, rb;
    a->session.send("AD", [&](QString s) { ra = s; });
    b->session.send("AD", [&](QString s) { rb = s; });
    CHECK(waitFor([&] { return !ra.isEmpty() && !rb.isEmpty(); }));
    CHECK(ra == "0.00000002001" && rb == "0");
    a->findChild<QComboBox *>("source")->setCurrentIndex(5);
    a->findChild<QLineEdit *>("frequency")->setText("123.456");
    acceptConfirm();
    findButton(a, "应用触发设置并核对")->click();
    CHECK(waitFor([&] { return !a->session.busy(); }));
    CHECK(!a->dirty() && !fire->isEnabled());
    // A superseded status callback must never re-enable the trigger.
    bool invoked = false;
    a->session.send("ST", [&](QString) {
        invoked = true;
        a->session.send("TR SY");
    });
    a->session.send("TR OF", {}, true);
    ra.clear();
    a->session.send("TR", [&](QString s) { ra = s; });
    CHECK(waitFor([&] { return !ra.isEmpty(); }) && ra.startsWith("Trig OFF") && !invoked);
    a->session.close();
    CHECK(!a->session.online && b->session.online);
    auto press = [&](QString label) {
        auto btn = findButton(b, label);
        if (!btn || !btn->isEnabled())
            return false;
        acceptConfirm();
        btn->click();
        return waitFor([&] { return !b->session.busy(); }) && b->session.online;
    };
    CHECK(press("手动生效"));
    b->findChild<QLineEdit *>("ADelay")->setText("30");
    CHECK(press("应用四路并核对") && b->dirty());
    CHECK(press("统一生效") && !b->dirty());
    CHECK(press("自动生效"));
    b->findChild<QCheckBox *>("burst")->setChecked(true);
    b->findChild<QComboBox *>("gate")->setCurrentIndex(4);
    CHECK(press("应用脉冲串及门控") && !b->dirty());
    CHECK(findButton(b, "发送单串")->isEnabled());
    b->findChild<QSpinBox *>("trim")->setValue(2030);
    CHECK(press("应用时钟设置") && !b->dirty());
    CHECK(press("应用整套方案") && !b->dirty());
    puts("PASS priority cancellation, pending settings, burst, gate, clock and full recipe");
    CHECK(!b->session.send(QString(256, 'X')));
    CHECK(!b->session.send("ID\rFI"));
    puts("PASS Widgets, independent sessions, timing apply, DDS, JSON");
    QTcpServer server;
    CHECK(server.listen(QHostAddress::LocalHost, 0));
    QStringList rx;
    QObject::connect(&server, &QTcpServer::newConnection, &server, [&] {
        auto sock = server.nextPendingConnection();
        auto request = std::make_shared<QByteArray>();
        QObject::connect(sock, &QTcpSocket::readyRead, sock, [&, sock, request] {
            request->append(sock->readAll());
            while (request->contains('\r')) {
                int pos = request->indexOf('\r');
                auto cmd = QString::fromLatin1(request->left(pos));
                request->remove(0, pos + 1);
                rx << cmd;
                if (cmd == "SILENT")
                    continue;
                if (cmd == "DROP") {
                    sock->disconnectFromHost();
                    continue;
                }
                auto r = sim.process(cmd).toLatin1() + "\r\n";
                sock->write(r.left(4));
                QTimer::singleShot(15, sock, [r, sock] { sock->write(r.mid(4)); });
            }
        });
    });
    Endpoint net;
    net.type = "TCP";
    net.host = "127.0.0.1";
    net.port = server.serverPort();
    net.timeout = 500;
    net.startup = true;
    CHECK(w.addDevice(net));
    auto &s = w.panel(2)->session;
    CHECK(waitFor([&] { return s.online && !s.busy(); }));
    CHECK(rx.join(",") == "ID,ST,AP,BP,CP,DP");
    s.send("BAD;FI");
    s.send("FI");
    CHECK(waitFor([&] { return !s.online; }));
    CHECK(!rx.contains("FI"));
    s.open();
    CHECK(waitFor([&] { return s.online && !s.busy(); }));
    s.send("SILENT");
    s.send("FI");
    rb.clear();
    b->session.send("ID", [&](QString result) { rb = result; });
    CHECK(waitFor([&] { return !rb.isEmpty(); }) && s.busy());
    CHECK(waitFor([&] { return !s.online; }));
    CHECK(!rx.contains("FI"));
    s.open();
    CHECK(waitFor([&] { return s.online && !s.busy(); }));
    s.send("DROP");
    CHECK(waitFor([&] { return !s.online; }));
    puts("PASS TCP loopback, fragmentation, batch error, timeout, disconnect and reconnect");
    return 0;
}
