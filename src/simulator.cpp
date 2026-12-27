#include "simulator.h"

Simulator::Simulator() {
    for (int i = 0; i < 4; i++)
        now.ch[i].delay = i * 2000000;
    pending = now.ch;
    saved = now;
    timer.start();
}
QString Simulator::process(QString line) {
    QStringList replies;
    for (const auto &cmd : line.split(';')) {
        QString r = one(cmd.simplified().toUpper());
        replies << r;
        if (r == "??")
            break;
    }
    if (now.automatic)
        now.ch = pending;
    return replies.join(';');
}
QString Simulator::one(QString cmd) {
    QString op = cmd.section(' ', 0, 0).left(2), arg = cmd.section(' ', 1);
    QString a = arg.left(2);
    bool query = arg.isEmpty(), ok = false;
    uint v = arg.toUInt(&ok);
    auto on = [](bool b) { return b ? "ON" : "OFF"; };
    int i = op.isEmpty() ? -1 : QString("ABCD").indexOf(op.front());
    if ((i >= 0 || op.startsWith('Q')) && op.size() == 2 && QString("DWSP").contains(op[1])) {
        if (query && i >= 0) {
            if (op[1] == 'P')
                return pending[i].response(i);
            if (op[1] == 'S')
                return now.ch[i].response(i);
            return timeText(op[1] == 'D' ? now.ch[i].delay : now.ch[i].width, 4);
        }
        for (int j = 0; j < 4; j++) {
            if (i >= 0 && j != i)
                continue;
            Pulse p = pending[j];
            if (op[1] == 'S') {
                if (a == "NE" || a == "PO")
                    p.mode = (p.mode & 2) + (a == "NE");
                else if (a == "ON" || a == "OF")
                    p.mode = (p.mode & 1) + 2 * (a == "OF");
                else
                    return "??";
            } else {
                int u = arg.isEmpty() ? -1 : QString("PNUMS").indexOf(arg.back());
                if (u >= 0)
                    arg.chop(1);
                if (op[1] != 'D' && op[1] != 'W')
                    return "??";
                (op[1] == 'D' ? p.delay : p.width) = parseTime(arg, u < 0 ? 1 : u);
                if (i < 0 && u >= 0)
                    arg += QString("PNUMS")[u];
            }
            if (!p.valid())
                return "??";
            pending[j] = p;
        }
    } else if (op == "ID")
        return "T560-2 Firmware SIM";
    else if (op == "ST") {
        QStringList result{"Highland Technology Model T560 Digital Delay Generator",
                           "Firmware SIM SN 0000 Dash 2 Cal date --",
                           one("TR"),
                           one("GA"),
                           one("BU"),
                           QString("Verbos %1 Autoinstall %2 Usec %3 DPLL 00003")
                               .arg(on(now.verbose), on(now.automatic), one("US")),
                           one("CL"),
                           one("ER")};
        for (int j = 0; j < 4; j++)
            result << now.ch[j].response(j);
        return result.join("\r\n");
    } else if (op == "IN")
        now.ch = pending;
    else if (op == "UN")
        pending = now.ch;
    else if (op == "AU" && ok && v < 2)
        now.automatic = v != 0;
    else if (op == "TR") {
        if (query)
            return QString("Trig %1 %2 Level %3 Div %4 SYN %5")
                .arg(now.trigger, now.term)
                .arg(now.level)
                .arg(now.divisor)
                .arg(now.freq, 0, 'f', 3);
        if (a == "TE" || a == "HI")
            now.term = a == "TE" ? "50R" : "HIZ";
        else {
            QString mode = QMap<QString, QString>{{"RE", "REM"}, {"IN", "INT"}, {"SY", "SYN"},
                                                  {"PO", "POS"}, {"NE", "NEG"}, {"OF", "OFF"}}
                               .value(a);
            if (mode.isEmpty())
                return "??";
            now.trigger = mode;
        }
    } else if (op == "TL" || op == "SY") {
        double &x = op == "TL" ? now.level : now.freq;
        if (query)
            return QString::number(x, 'f', 3);
        double d = arg.toDouble(&ok);
        if (!ok || (op == "TL" ? (d < 0.25 || d > 3.3) : (d < 0 || d > 16e6)))
            return "??";
        x = d;
    } else if (op == "BN" || op == "BM" || op == "TD" || op == "SH") {
        quint32 &x = op == "BN" ? now.n : op == "BM" ? now.m : op == "TD" ? now.divisor : shots;
        if (query)
            return QString::number(x);
        if (!ok)
            return "??";
        x = v;
    } else if (op == "BU") {
        if (query)
            return QString("Burst %1 N %2 of M %3").arg(on(now.burst)).arg(now.n).arg(now.m);
        if (a != "RE")
            now.burst = a == "ON";
    } else if (op == "GA") {
        if (query)
            return QString("Gate %1 %2 %3 Shots %4").arg(now.gate, now.active, now.load).arg(shots);
        if (a == "FI") {
            if (now.gate != "REM")
                return "??";
            shots += now.n;
        } else if (a == "NE" || a == "PO")
            now.active = a == "NE" ? "NEG" : "POS";
        else if (a == "HI" || a == "TE")
            now.load = a == "HI" ? "HIZ" : "50R";
        else
            now.gate =
                QMap<QString, QString>{
                    {"OF", "OFF"}, {"IN", "IN"}, {"OU", "OUT"}, {"BU", "BUR"}, {"RE", "REM"}}
                    .value(a, "OFF");
    } else if (op == "CL") {
        if (query)
            return QString("Clock %1 Trim %2 Temp +32.4").arg(now.clock).arg(now.trim);
        if (a == "SA")
            saved.trim = now.trim;
        else
            now.clock = a == "HI" ? "HIZ" : a == "OU" ? "OUT" : "IN";
    } else if (op == "CT") {
        if (query)
            return QString::number(now.trim);
        if (!ok || v > 4095)
            return "??";
        now.trim = int(v);
    } else if (op == "FI") {
        if (now.trigger != "REM")
            return "??";
        ++shots;
    } else if (op == "VE") {
        if (query)
            return now.verbose ? "1" : "0";
        now.verbose = v != 0;
    } else if (op == "US") {
        if (query)
            return QString::number(quint32(timer.elapsed() * 1000));
        timer.restart();
    } else if (op == "IR")
        return QString::number(timer.elapsed() / 25);
    else if (op == "HE")
        return "SIM: ID ST TR TL TD SY FI FE GA BU BN BM CL CT AS AP AD AW IN AU UN ER SH US IR";
    else if (op == "ER") {
        if (query)
            return "Errs None";
    } else if (op == "SA")
        saved = now;
    else if (op == "RE" || op == "RS") {
        now = saved;
        pending = now.ch;
    } else if (op == "LO" || op == "RU") {
        now = Simulator().now;
        pending = now.ch;
        if (op == "RU") {
            now.trigger = "INT";
            now.divisor = 4000;
        }
    } else if (op != "FE" && op != "CO" && op != "WA")
        return "??";
    return "OK";
}
