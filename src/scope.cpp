#include "scope.h"
#include <QtWidgets>
#include <cmath>

Scope::Scope(QWidget *p) : QWidget(p) {
    setMinimumHeight(178);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}
void Scope::fit() {
    span = 10000;
    start = 0;
    for (auto &p : data)
        if (p.mode < 2)
            span = qMax(span, (p.delay + p.width) * 1.12);
    cursors[0] = cursors[1] = -1;
    update();
}
void Scope::zoom(double factor, double anchor) {
    double before = span;
    span = qBound(100., span * factor, 3e13);
    start = qBound(0., start + (before - span) * anchor, 3e13 - span);
    update();
}
double Scope::at(int x) const {
    return start + (x - 74) * span / qMax(1, width() - 126);
}
void Scope::wheelEvent(QWheelEvent *e) {
    if (!burst)
        zoom(e->angleDelta().y() > 0 ? 0.75 : 1.333, (at(int(e->position().x())) - start) / span);
}
void Scope::mousePressEvent(QMouseEvent *e) {
    if (burst)
        return;
    last = e->x();
    if (e->button() == Qt::RightButton) {
        cursors[cursorIndex] = qMax(0., at(last));
        cursorIndex = 1 - cursorIndex;
        update();
    }
}
void Scope::mouseMoveEvent(QMouseEvent *e) {
    if (burst)
        return;
    if (e->buttons() & Qt::LeftButton) {
        start = qBound(0., start + at(last) - at(e->x()), 3e13 - span);
        last = e->x();
        update();
    } else {
        int i = qBound(0, (e->y() - 21) * 4 / qMax(1, height() - 47), 3);
        auto p = data[i];
        setToolTip(QString("%1   t = %2 ns   %3")
                       .arg(QChar(65 + i))
                       .arg(at(e->x()) / 1000, 0, 'f', 3)
                       .arg(p.mode < 2 ? QString("起点 %1 ns   终点 %2 ns")
                                             .arg(timeText(p.delay, 1), timeText(p.delay + p.width, 1))
                                       : "固定电平"));
    }
}
void Scope::paintEvent(QPaintEvent *) {
    QPainter g(this);
    g.fillRect(rect(), QColor("#10283e"));
    const int end = width() - 52, w = end - 74, h = height() - 47;
    if (w <= 0)
        return;
    QColor colors[] = {QColor("#77b9ff"), QColor("#54e2ce"), QColor("#cb9efa"), QColor("#ffbd75")};
    int steps = burst ? int(qMin<quint64>(24, 2ULL * m)) : 8;
    if (!steps)
        return;
    auto x = [&](double t) { return 74 + w * qBound(0., (t - start) / span, 1.); };
    int u = span >= 1e12 ? 4 : span >= 1e9 ? 3 : span >= 1e6 ? 2 : 1;
    for (int k = 0; k <= steps; k++) {
        int pos = 74 + w * k / steps;
        g.setPen(QColor("#2b475f"));
        g.drawLine(pos, 20, pos, 20 + h);
        g.setPen(QColor("#bdd0e4"));
        if (!burst || k < steps)
            g.drawText(QRect(pos - 48, h + 21, 96, 24), Qt::AlignCenter,
                       burst ? QString::number(k + 1)
                             : QString::number((start + span * k / steps) / std::pow(1000, u), 'g', 7));
    }
    g.setPen(Qt::white);
    if (burst)
        g.drawText(12, 16, "理想放行序列（最多显示前 24 次）");
    else {
        g.drawText(12, 16, "t / " + units[u]);
        if (cursors[0] >= 0 && cursors[1] >= 0)
            g.drawText(95, 16, QString("Δt = %1 ns").arg(qAbs(cursors[0] - cursors[1]) / 1000, 0, 'f', 3));
    }
    for (int i = 0; i < (burst ? 2 : 4); i++) {
        auto p = data[i];
        int y = 21 + (2 * i + 1) * h / (burst ? 4 : 8), amp = qMin(14, h / 13);
        if (p.mode % 2 && !burst)
            amp = -amp;
        g.setPen(QPen(colors[i], 2));
        g.drawText(14, y + 5,
                   burst ? QString(i ? "放行" : "触发")
                         : QString(QChar(65 + i)) + "   " + QStringList{"正", "负", "恒低", "恒高"}[p.mode]);
        QPolygonF wave;
        wave << QPointF(74, y + amp);
        auto pulse = [&](double a, double b) {
            wave << QPointF(a, y + amp) << QPointF(a, y - amp) << QPointF(b, y - amp) << QPointF(b, y + amp);
        };
        if (burst) {
            for (int k = 0; k < steps; k++)
                if (!i || quint32(k) % m < n)
                    pulse(74 + w * (k + .2) / steps, 74 + w * (k + .55) / steps);
        } else if (p.mode < 2) {
            double a = x(p.delay), b = x(p.delay + p.width);
            if (a < b)
                pulse(a, b);
        }
        wave << QPointF(end, y + amp);
        g.drawPolyline(wave);
    }
    if (!burst)
        for (double t : cursors)
            if (t >= start && t <= start + span) {
                g.setPen(QPen(Qt::white, 1, Qt::DashLine));
                g.drawLine(QPointF(x(t), 20), QPointF(x(t), h + 21));
            }
}
