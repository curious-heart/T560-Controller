#include "panel.h"
#include <cmath>
#include <QSaveFile>

namespace {
const QStringList sources{"OFF", "REM", "POS", "NEG", "INT", "SYN"};
const QStringList gates{"OFF", "IN", "OUT", "BUR", "REM"};
const QStringList clocks{"HIZ", "IN", "OUT"};
QString countText(QString text) {
    return text.remove(',').trimmed();
}
QLabel *head(QString s) {
    auto w = new QLabel(s);
    w->setProperty("heading", true);
    return w;
}
QHBoxLayout *bar(QVBoxLayout *layout) {
    auto h = new QHBoxLayout;
    layout->addLayout(h);
    return h;
}
void setField(QWidget *w, QJsonValue v) {
    if (auto c = qobject_cast<QComboBox *>(w))
        c->setCurrentIndex(v.toInt());
    if (auto a = qobject_cast<QLineEdit *>(w))
        a->setText(v.toString());
    if (auto s = qobject_cast<QSpinBox *>(w))
        s->setValue(v.toInt());
    if (auto d = qobject_cast<QDoubleSpinBox *>(w))
        d->setValue(v.toDouble());
    if (auto b = qobject_cast<QCheckBox *>(w))
        b->setChecked(v.toBool());
}
bool uintValid(const QString &s) {
    static QRegularExpression digits("^[0-9]{1,10}$");
    bool ok = false;
    s.toUInt(&ok);
    return ok && digits.match(s).hasMatch();
}
bool frequencyValid(QString s) {
    static QRegularExpression decimal(R"(^[0-9]{1,8}(\.[0-9]{1,6})?$)");
    return decimal.match(s).hasMatch() && s.toDouble() >= .018 && s.toDouble() <= 16e6;
}
} // namespace

QPushButton *Panel::button(QString label, std::function<void()> fn, bool online) {
    auto w = new QPushButton(label);
    if (online)
        writes << w;
    connect(w, &QPushButton::clicked, this, [fn] { fn(); });
    return w;
}
QComboBox *Panel::choice(QString key, QStringList values) {
    auto w = new QComboBox;
    w->addItems(values);
    if (!key.isEmpty())
        fields[key] = w;
    return w;
}
QLineEdit *Panel::number(QString key, QString value) {
    auto w = new QLineEdit(value);
    w->setMaxLength(32);
    if (!key.isEmpty())
        fields[key] = w;
    return w;
}
QVBoxLayout *Panel::page(QString name) {
    auto w = new QWidget;
    auto layout = new QVBoxLayout(w);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(12);
    tabs->addTab(w, name);
    return layout;
}
Panel::Panel(Endpoint e, QWidget *parent) : QWidget(parent), session(this) {
    session.device = e;
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(12, 10, 12, 8);
    auto tools = bar(root);
    tools->addWidget(title = head(e.name), 1);
    tools->addWidget(link = button("连接", [this] { toggle(); }, false));
    tools->addWidget(button("刷新", [this] { refresh(); }));
    tools->addWidget(fire = button("单次触发", [this] { action("FI"); }));
    fire->setObjectName("primary");
    for (QString cmd : {"TR OF", "FE"}) {
        auto w = button(
            cmd == "FE" ? "中止当前周期" : "禁止触发",
            [this, cmd] {
                if (!session.online || session.opening)
                    return;
                session.send(cmd, {}, true);
                refresh();
            },
            false);
        w->setObjectName("stop");
        tools->addWidget(w);
    }
    root->addWidget(status = new QLabel);
    root->addWidget(tabs = new QTabWidget, 1);
    makeChannels();
    makeSettings();
    makeTools();
    root->addWidget(info = new QLabel("等待连接  ·  波形为设置预览"));
    for (auto it = fields.begin(); it != fields.end(); ++it) {
        auto w = it.value();
        w->setObjectName(it.key());
        auto change = [this] {
            if (!loading) {
                editing = true;
                ratePreview();
            }
        };
        if (auto c = qobject_cast<QComboBox *>(w))
            connect(c, qOverload<int>(&QComboBox::currentIndexChanged), this, change);
        if (auto a = qobject_cast<QLineEdit *>(w))
            connect(a, &QLineEdit::textChanged, this, change);
        if (auto s = qobject_cast<QSpinBox *>(w))
            connect(s, qOverload<int>(&QSpinBox::valueChanged), this, change);
        if (auto d = qobject_cast<QDoubleSpinBox *>(w))
            connect(d, qOverload<double>(&QDoubleSpinBox::valueChanged), this, change);
        if (auto b = qobject_cast<QCheckBox *>(w))
            connect(b, &QCheckBox::toggled, this, change);
    }
    session.log = [this](QString line) { append(line); };
    session.changed = [this] { updateState(); };
    session.onReady = [this] { refresh(); };
    preview();
    ratePreview();
    updateState();
}
void Panel::append(QString line) {
    log->appendPlainText(QTime::currentTime().toString("HH:mm:ss.zzz") + "   " + line);
}
void Panel::warn(QString s) {
    QMessageBox::warning(this, "T560 · " + session.device.name, s);
}
bool Panel::ask(QString s) {
    return QMessageBox::question(this, "请确认 · " + session.device.name, s,
                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes;
}
void Panel::toggle() {
    if (session.online || session.opening || session.state.contains("重连"))
        session.close();
    else
        session.open();
}
bool Panel::dirty() const {
    return editing;
}
void Panel::updateState() {
    if (!session.online) {
        ready = false;
        info->setText("设备状态未知  ·  断开通信不能保证停止输出");
        pendingLabel->setText("设备暂存未知");
        for (auto &r : rows)
            r.state->setText("未知");
    }
    link->setText(session.online || session.opening || session.state.contains("重连") ? "断开" : "连接");
    status->setText(session.device.address() + "    /    " + session.state +
                    (session.busy() ? "    ·    通信中"
                     : ready        ? "    ·    已读取"
                                    : "    ·    未同步") +
                    (editing ? "    ·    保留编辑值" : ""));
    for (auto w : writes)
        w->setEnabled(ready && !session.busy());
    fire->setEnabled(ready && trigger == "REM" && !session.busy());
    single->setEnabled(ready && gateState == "REM" && !session.busy());
    if (notify)
        notify();
}
void Panel::makeChannels() {
    auto v = page("通道与时序");
    auto top = bar(v);
    top->addWidget(head("通道输出"));
    top->addStretch();
    top->addWidget(button(
        "复制通道",
        [this] {
            bool ok = false;
            auto s = QInputDialog::getItem(this, "复制", "将该路参数复制到其余三路", {"A", "B", "C", "D"}, 0,
                                           false, &ok);
            Channels ch;
            if (ok && draft(ch)) {
                for (int k = 0; k < 4; k++)
                    showRow(k, ch[s[0].unicode() - 65]);
                editing = true;
                preview();
            }
        },
        false));
    top->addWidget(spacing = number("", "100"));
    spacing->setFixedWidth(78);
    top->addWidget(spacingUnit = choice("", units));
    spacingUnit->setCurrentIndex(1);
    top->addWidget(button(
        "等间距延时",
        [this] {
            Channels ch;
            qint64 dt = parseTime(spacing->text(), spacingUnit->currentIndex());
            if (!draft(ch) || dt < 0 || dt % 10 || ch[0].delay + 3 * dt > 10000000000000LL) {
                warn("请检查时间范围和 10 ps 步进。");
                return;
            }
            for (int i = 1; i < 4; i++) {
                ch[i].delay = ch[0].delay + i * dt;
                showRow(i, ch[i]);
            }
            editing = true;
            preview();
        },
        false));
    for (QString op : {"QD", "QW"})
        top->addWidget(button(op == "QD" ? "同设延时" : "同设脉宽", [this, op] { apply(-1, op); }));
    auto grid = new QGridLayout;
    v->addLayout(grid);
    grid->setSpacing(8);
    int col = 0;
    for (QString s : {"通道", "别名", "输出模式", "延时", "脉宽", "单位", "结束时间", "回读", ""})
        grid->addWidget(new QLabel(s), 0, col++);
    for (int i = 0; i < 4; i++) {
        auto &r = rows[i];
        QString tag = QString(QChar(65 + i));
        grid->addWidget(head(tag), i + 1, 0);
        grid->addWidget(r.name = number("", ""), i + 1, 1);
        r.name->setPlaceholderText("可选");
        r.name->setMaximumWidth(118);
        QSettings settings;
        QString key = "names/" + session.device.id + "/" + tag;
        r.name->setText(settings.value(key).toString());
        connect(r.name, &QLineEdit::editingFinished, this,
                [key, &r] { QSettings().setValue(key, r.name->text()); });
        grid->addWidget(r.mode = choice("", {"正脉冲", "负脉冲", "恒低", "恒高"}), i + 1, 2);
        grid->addWidget(r.delay = number("", QString::number(2000 * i)), i + 1, 3);
        grid->addWidget(r.width = number("", "2000"), i + 1, 4);
        grid->addWidget(r.unit = choice("", units), i + 1, 5);
        r.unit->setCurrentIndex(1);
        grid->addWidget(r.end = new QLabel, i + 1, 6);
        grid->addWidget(r.state = new QLabel("未知"), i + 1, 7);
        grid->addWidget(button("应用", [this, i] { apply(i); }), i + 1, 8);
        auto changed = [this] {
            if (!loading) {
                editing = true;
                preview();
            }
        };
        r.delay->setObjectName(tag + "Delay");
        r.width->setObjectName(tag + "Width");
        for (auto input : {r.delay, r.width}) {
            input->setMinimumWidth(96);
            connect(input, &QLineEdit::textChanged, this, changed);
            input->setToolTip("上下键或滚轮微调 10 ps");
            input->installEventFilter(this);
        }
        connect(r.mode, qOverload<int>(&QComboBox::currentIndexChanged), this, changed);
        connect(r.unit, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, i](int u) {
            auto &row = rows[i];
            qint64 d = parseTime(row.delay->text(), row.lastUnit),
                   w = parseTime(row.width->text(), row.lastUnit);
            if (d < 0 || w < 0) {
                QSignalBlocker b(row.unit);
                row.unit->setCurrentIndex(row.lastUnit);
                return;
            }
            row.lastUnit = u;
            showRow(i, {d, w, row.mode->currentIndex()});
            preview();
        });
    }
    v->addWidget(summary = new QLabel);
    auto b = bar(v);
    b->addWidget(head("时序预览"));
    b->addWidget(new QLabel("左键拖动平移，右键放置双游标"));
    b->addStretch();
    b->addWidget(button("−", [this] { scope->zoom(1.5); }, false));
    b->addWidget(button("+", [this] { scope->zoom(.66); }, false));
    b->addWidget(button("适应", [this] { scope->fit(); }, false));
    b->addWidget(button(
        "导出 PNG",
        [this] {
            auto file = QFileDialog::getSaveFileName(this, "导出预览", "timing.png", "PNG (*.png)");
            if (!file.isEmpty() && !scope->grab().save(file))
                warn("图片保存失败");
        },
        false));
    v->addWidget(scope = new Scope, 1);
    auto end = bar(v);
    end->addWidget(pendingLabel = new QLabel, 1);
    end->addWidget(button("重新载入设备值", [this] {
        if (!editing || ask("放弃所有本地编辑？"))
            refresh(true);
    }));
    end->addWidget(applyAll = button("应用四路并核对", [this] { apply(); }));
    applyAll->setObjectName("primary");
}
bool Panel::eventFilter(QObject *obj, QEvent *ev) {
    if (ev->type() != QEvent::KeyPress && ev->type() != QEvent::Wheel)
        return false;
    auto edit = qobject_cast<QLineEdit *>(obj);
    if (!edit || !edit->hasFocus())
        return false;
    int step = 0;
    if (ev->type() == QEvent::Wheel)
        step = static_cast<QWheelEvent *>(ev)->angleDelta().y() > 0 ? 1 : -1;
    else {
        int k = static_cast<QKeyEvent *>(ev)->key();
        step = k == Qt::Key_Up ? 1 : k == Qt::Key_Down ? -1 : 0;
    }
    if (!step)
        return false;
    for (auto &r : rows)
        if (edit == r.delay || edit == r.width) {
            auto t = parseTime(edit->text(), r.lastUnit);
            if (t >= 0)
                edit->setText(timeText(
                    qBound<qint64>(edit == r.width ? 2000 : 0, t + step * 10, 10000000000000LL), r.lastUnit));
            return true;
        }
    return false;
}
void Panel::showRow(int i, Pulse p) {
    auto &r = rows[i];
    QSignalBlocker a(r.delay), b(r.width), d(r.mode);
    r.delay->setText(timeText(p.delay, r.lastUnit));
    r.width->setText(timeText(p.width, r.lastUnit));
    r.mode->setCurrentIndex(p.mode);
}
bool Panel::draft(Channels &out) {
    bool valid = true;
    for (int i = 0; i < 4; i++) {
        auto &r = rows[i];
        out[i] = {parseTime(r.delay->text(), r.lastUnit), parseTime(r.width->text(), r.lastUnit),
                  r.mode->currentIndex()};
        valid &= out[i].valid();
    }
    return valid;
}
void Panel::preview() {
    Channels ch;
    bool ok = draft(ch);
    for (int i = 0; i < 4; i++) {
        auto &r = rows[i];
        auto p = ch[i];
        r.delay->setEnabled(p.mode < 2 || !p.valid());
        r.width->setEnabled(r.delay->isEnabled());
        r.end->setText(!p.valid() ? "无效" : p.mode >= 2 ? "—" : timeText(p.delay + p.width, r.lastUnit));
        r.state->setText(!ready ? "未知" : p == actual[i] ? "一致" : "有差异");
        r.state->setStyleSheet(ready && !(p == actual[i]) ? "color:#b45309" : "color:#08796c");
        r.state->setToolTip(ready ? actual[i].response(i) : "");
    }
    if (ok) {
        scope->data = ch;
        if (needsFit || editing)
            scope->fit();
        else
            scope->update();
        needsFit = false;
    }
    scope->setVisible(ok);
    summary->setText(
        ok ? QString("连续触发上限估算  %1 Hz     ·     恒高 = 负极性关闭脉冲     ·     时间步进 10 ps")
                 .arg(maxRate(ch), 0, 'g', 9)
           : "参数无效。延时 0 至 10 s，脉宽 2 ns 至 10 s，步进 10 ps。");
    updateState();
}

void Panel::makeSettings() {
    auto v = page("触发设置");
    auto form = new QFormLayout;
    form->setVerticalSpacing(14);
    v->addWidget(head("触发源与分频"));
    v->addLayout(form);
    form->addRow("触发源", source = choice("source", {"禁止触发", "远程单次", "外部上升沿", "外部下降沿",
                                                      "内部 80 MHz", "DDS 合成器"}));
    source->setCurrentIndex(1);
    form->addRow("输入终端", term = choice("term", {"50 Ω", "高阻"}));
    form->addRow("外部阈值 (V)", level = new QDoubleSpinBox);
    level->setRange(.25, 3.30);
    level->setDecimals(3);
    level->setValue(1.25);
    fields["level"] = level;
    form->addRow("分频 K（0 为取消）", divisor = number("divisor", "0"));
    form->addRow("DDS 频率 (Hz)", freq = number("frequency", "10000"));
    auto h = bar(v);
    h->addWidget(new QLabel("目标频率 (Hz)"));
    auto target = number("", "10000");
    h->addWidget(target);
    h->addWidget(button(
        "计算 80 MHz 分频",
        [this, target] {
            double f = target->text().toDouble();
            if (!std::isfinite(f) || f < 80e6 / 4294967295. || f > 16e6) {
                warn("超出 80 MHz 分频范围");
                return;
            }
            auto k = qRound64(80e6 / f);
            source->setCurrentIndex(4);
            divisor->setText(QString::number(k));
            rate->setText(rate->text() + QString("    误差 %1 Hz").arg(80e6 / k - f, 0, 'g', 8));
        },
        false));
    v->addWidget(rate = new QLabel);
    rate->setWordWrap(true);
    v->addWidget(new QLabel("内部时钟与 DDS 由设备连续发生。应用将先禁止触发，再配置并启用所选触发源。"));
    v->addStretch();
    v->addWidget(button("应用触发设置并核对", [this] { configure("trigger"); }));
    v = page("脉冲串与门控");
    h = bar(v);
    auto left = new QFormLayout, right = new QFormLayout;
    left->setVerticalSpacing(12);
    right->setVerticalSpacing(12);
    h->addLayout(left, 1);
    h->addSpacing(24);
    h->addLayout(right, 1);
    left->addRow(head("脉冲串  BURST"));
    left->addRow(burst = new QCheckBox("启用脉冲串"));
    fields["burst"] = burst;
    left->addRow("放行数 N", n = number("n", "2"));
    left->addRow("每组触发 M", m = number("m", "5"));
    left->addRow(button("复位脉冲串计数", [this] { action("BU RE"); }));
    right->addRow(head("门控  GATE"));
    right->addRow("模式", gate = choice("gate", {"关闭", "输入", "输出", "门控单串", "远程单串"}));
    right->addRow("有效电平", polarity = choice("polarity", {"高有效", "低有效"}));
    right->addRow("终端", load = choice("load", {"高阻", "50 Ω"}));
    right->addRow(single = button("发送单串", [this] { action("GA FI"); }));
    v->addWidget(burstInfo = new QLabel);
    v->addWidget(burstScope = new Scope, 1);
    burstScope->burst = true;
    v->addWidget(button("应用脉冲串及门控", [this] { configure("burst"); }));
    v = page("参考时钟");
    v->addWidget(head("10 MHz 参考时钟"));
    form = new QFormLayout;
    v->addLayout(form);
    form->addRow("接口模式", clockMode = choice("clock", {"高阻", "外部输入", "内部输出"}));
    form->addRow("微调值", trim = new QSpinBox);
    trim->setRange(0, 4095);
    trim->setValue(2048);
    fields["trim"] = trim;
    v->addWidget(new QLabel("板温见底部状态栏。外部参考失锁请查看状态与诊断。"));
    v->addWidget(button("应用时钟设置", [this] { configure("clock"); }));
    v->addWidget(button("保存设备当前微调值到 Flash",
                        [this] { action("CL SA", "确认永久保存当前设备的时钟微调值？"); }));
    v->addStretch();
}
void Panel::ratePreview() {
    uint k = divisor->text().toUInt();
    int mode = source->currentIndex();
    double hz = (mode == 4 ? 80e6 : freq->text().toDouble()) / qMax(k, 1u);
    rate->setText(
        mode < 4 ? "外部及远程触发的实际频率由输入决定。"
        : !uintValid(divisor->text()) || (mode == 4 && k < 5) || (mode == 5 && !frequencyValid(freq->text()))
            ? "请检查分频与频率"
            : QString("预计频率 %1 Hz     周期 %2 ns").arg(hz, 0, 'g', 12).arg(1e9 / hz, 0, 'g', 10));
    auto N = n->text().toUInt(), M = m->text().toUInt();
    burstInfo->setText(N && M >= N ? QString("每 %1 次放行前 %2 次，比例 %3%    ·    %4")
                                         .arg(M)
                                         .arg(N)
                                         .arg(N * 100. / M, 0, 'f', 2)
                                         .arg(burst->isChecked() ? "启用草稿" : "当前未勾选启用，仅预览参数")
                                   : "需满足 1 ≤ N ≤ M");
    burstScope->m = M;
    burstScope->n = N;
    burstScope->update();
    updateState();
}
void Panel::makeTools() {
    auto v = page("配置管理");
    v->addWidget(head("本地实验方案"));
    auto h = bar(v);
    h->addWidget(button(
        "保存草稿为 JSON",
        [this] {
            auto f = QFileDialog::getSaveFileName(this, "保存方案", "T560.json", "JSON (*.json)");
            if (!f.isEmpty() && !saveFile(f))
                warn("参数无效或无法写入文件");
        },
        false));
    h->addWidget(button(
        "载入方案并比较",
        [this] {
            auto f = QFileDialog::getOpenFileName(this, "载入方案", {}, "JSON (*.json)");
            if (!f.isEmpty() && !loadFile(f))
                warn("无效的方案或参数超限，原草稿已保留");
        },
        false));
    h->addWidget(button("应用整套方案", [this] { configure("all"); }));
    v->addWidget(head("设备通道暂存"));
    v->addWidget(new QLabel("统一生效、撤销和开启自动生效会影响所有通道。"));
    h = bar(v);
    for (auto pair : QList<QPair<QString, QString>>{
             {"AU 0", "手动生效"}, {"AU 1", "自动生效"}, {"IN", "统一生效"}, {"UN", "撤销暂存"}})
        h->addWidget(button(pair.second, [this, pair] {
            action(pair.first, "确认执行 " + pair.second + "？将影响设备全部通道。");
        }));
    v->addWidget(head("设备上电配置"));
    h = bar(v);
    for (auto pair : QList<QPair<QString, QString>>{
             {"SA", "保存当前设备配置"}, {"RE", "召回上电配置"}, {"LO DE", "加载默认值"}})
        h->addWidget(button(pair.second, [this, pair] {
            action(pair.first, "确认" + pair.second + "？可能覆盖设备配置或改变输出。");
        }));
    v->addStretch();
    v = page("状态与诊断");
    h = bar(v);
    for (auto pair : QList<QPair<QString, QString>>{
             {"SH", "触发次数"}, {"US", "微秒计数"}, {"IR", "中断计数"}, {"ER", "错误标志"}}) {
        h->addWidget(button(pair.second, [this, pair] {
            session.send(pair.first, [this, pair](QString s) {
                report->appendPlainText(pair.second + "  " + s + " " + errorText(s));
            });
        }));
        if (pair.first != "IR")
            h->addWidget(
                button("清零", [this, pair] { action(pair.first + " 0", "清零" + pair.second + "？"); }));
    }
    v->addWidget(report = new QPlainTextEdit, 1);
    report->setReadOnly(true);
    h = bar(v);
    h->addWidget(button("重新读取设备状态", [this] { refresh(); }));
    h->addWidget(
        button("演示模式", [this] { action("RU DE", "演示模式将以 20 kHz 自触发，确认已检查外部连接？"); }));
    h->addWidget(
        button("复位设备", [this] { action("RS", "设备将重启并恢复上电配置，可能产生输出。确认继续？"); }));
    v = page("命令工具");
    v->addWidget(log = new QPlainTextEdit, 1);
    log->setReadOnly(true);
    log->setMaximumBlockCount(3000);
    h = bar(v);
    auto help = choice("", {"总览", "通道", "触发", "时钟", "脉冲串", "门控", "其他"});
    h->addWidget(help);
    h->addWidget(button("读取帮助", [this, help] {
        raw(QStringList{"HE", "HE CH", "HE TR", "HE CL", "HE BU", "HE GA", "HE MI"}[help->currentIndex()]);
    }));
    for (int i : {0, 1})
        h->addWidget(button(i ? "数字分组" : "取消分组", [this, i] { action("VE " + QString::number(i)); }));
    h->addWidget(button(
        "导出日志",
        [this] {
            auto f = QFileDialog::getSaveFileName(this, "导出通信日志", "T560.log");
            if (f.isEmpty())
                return;
            QSaveFile out(f);
            auto bytes = log->toPlainText().toUtf8();
            if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit())
                warn("写入失败");
        },
        false));
    h->addWidget(button("清屏", [this] { log->clear(); }, false));
    h = bar(v);
    auto us = number("", "1000");
    h->addWidget(new QLabel("等待 µs"));
    h->addWidget(us);
    h->addWidget(button("执行等待", [this, us] {
        if (uintValid(us->text()))
            raw("WA " + us->text());
        else
            warn("等待参数无效");
    }));
    auto co = number("", "NOTE");
    h->addWidget(co);
    h->addWidget(button("发送注释", [this, co] { raw("CO " + co->text()); }));
    h = bar(v);
    history = choice("", {});
    history->setEditable(true);
    history->setMaxCount(100);
    h->addWidget(history, 1);
    h->addWidget(button("发送 ASCII", [this] { raw(history->currentText()); }));
}
void Panel::raw(QString cmd) {
    cmd = cmd.simplified();
    if (cmd.isEmpty())
        return;
    if (cmd.contains(';'))
        for (auto part : cmd.toUpper().split(';'))
            if (QStringList{"ST", "HE", "RS"}.contains(part.trimmed().left(2))) {
                warn("状态、帮助和复位请单独发送");
                return;
            }
    const bool helpOnly = QRegularExpression("^HE( (CH|TR|CL|BU|GA|MI))?$").match(cmd).hasMatch();
    if (!helpOnly &&
        !ask("原始命令会绕过图形参数检查，可能直接改变输出。长等待期间无法立即响应停止操作。继续发送？\n" +
             cmd))
        return;
    if (!ready || session.busy())
        return;
    if (session.send(cmd, [](QString) {})) {
        history->insertItem(0, cmd);
        history->setCurrentIndex(0);
        if (!helpOnly)
            refresh();
    }
}
void Panel::action(QString cmd, QString confirm) {
    if ((cmd == "IN" || cmd == "AU 1") && runningHz > maxRate(pending)) {
        warn("暂存参数不适合当前频率，请先禁止触发。");
        return;
    }
    if (!confirm.isEmpty() && !ask(confirm))
        return;
    if (!ready || session.busy())
        return;
    session.send(cmd);
    refresh();
}

QJsonObject Panel::settings() const {
    QJsonObject obj;
    for (auto it = fields.begin(); it != fields.end(); ++it) {
        auto w = it.value();
        auto k = it.key();
        if (auto c = qobject_cast<QComboBox *>(w))
            obj[k] = c->currentIndex();
        if (auto a = qobject_cast<QLineEdit *>(w))
            obj[k] = a->text();
        if (auto s = qobject_cast<QSpinBox *>(w))
            obj[k] = s->value();
        if (auto d = qobject_cast<QDoubleSpinBox *>(w))
            obj[k] = d->value();
        if (auto b = qobject_cast<QCheckBox *>(w))
            obj[k] = b->isChecked();
    }
    return obj;
}
bool Panel::decode(QString text, bool force) {
    QJsonObject values;
    Channels current;
    int mask = 0;
    QString temp, shots, errors;
    bool autoSeen = false;
    for (QString line : text.split('\n')) {
        auto s = countText(line).simplified().toUpper();
        auto parts = s.split(' ');
        auto word = [&](QString key) {
            int j = parts.indexOf(key);
            return j < 0 ? QString() : parts.value(j + 1);
        };
        if (s.startsWith("CH ")) {
            for (int j = 0; j < 4; j++)
                if (parsePulse(line, j, current[j]))
                    mask |= 1 << j;
        } else if (s.startsWith("TRIG ")) {
            trigger = parts.value(1).left(3);
            if (!sources.contains(trigger) || !uintValid(word("DIV")))
                return false;
            values["source"] = sources.indexOf(trigger);
            bool levelOk = false;
            const double volts = word("LEVEL").toDouble(&levelOk);
            if (!levelOk || volts < .25 || volts > 3.3)
                return false;
            values["level"] = volts;
            values["term"] = parts.value(2).startsWith("HI") ? 1 : 0;
            values["divisor"] = QString::number(word("DIV").toUInt());
            // SYN may also occur as the source, before the frequency field.
            bool synthOk = false;
            const double synth = parts.value(parts.lastIndexOf("SYN") + 1).toDouble(&synthOk);
            if (!synthOk || !std::isfinite(synth) || synth < 0 || synth > 16e6)
                return false;
            values["frequency"] = QString::number(synth, 'f', 6);
            runningHz = trigger == "INT" ? 80e6 : trigger == "SYN" ? synth : 0;
            runningHz /= qMax(1u, word("DIV").toUInt());
        } else if (s.startsWith("GATE ")) {
            gateState = parts.value(1).left(3);
            if (gateState == "INP")
                gateState = "IN";
            values["gate"] = gates.indexOf(gateState);
            values["polarity"] = parts.value(2).startsWith("NE") ? 1 : 0;
            values["load"] = parts.value(3).startsWith("HI") ? 0 : 1;
            shots = word("SHOTS");
        } else if (s.startsWith("BURST ")) {
            if (!uintValid(word("N")) || !uintValid(word("M")))
                return false;
            values["burst"] = parts.value(1) == "ON";
            values["n"] = QString::number(word("N").toUInt());
            values["m"] = QString::number(word("M").toUInt());
        } else if (s.startsWith("CLOCK ")) {
            if (!uintValid(word("TRIM")) || word("TRIM").toUInt() > 4095)
                return false;
            values["clock"] = clocks.indexOf(parts.value(1).startsWith("IN") ? "IN" : parts.value(1).left(3));
            values["trim"] = word("TRIM").toInt();
            temp = word("TEMP");
        } else if (s.contains("AUTOINSTALL ")) {
            autoSeen = true;
            automatic = word("AUTOINSTALL") == "ON" || word("AUTOINSTALL") == "1";
        } else if (s.startsWith("ERRS "))
            errors = s;
    }
    if (mask != 15 || !autoSeen || values.size() != fields.size() || values["gate"].toInt() < 0 ||
        values["clock"].toInt() < 0)
        return false;
    actual = current;
    readback = values;
    report->setPlainText(text + "\n\n" + errorText(errors));
    info->setText(QString("Shots  %1     ·     板温  %2 °C     ·     %3    %4")
                      .arg(shots, temp, errors, errorText(errors)));
    if (force || !editing) {
        loading = true;
        for (auto i = fields.begin(); i != fields.end(); ++i)
            setField(i.value(), values[i.key()]);
        for (int i = 0; i < 4; i++)
            showRow(i, actual[i]);
        loading = false;
        editing = false;
        needsFit = true;
    }
    return true;
}
void Panel::refresh(bool force) {
    if (!session.online || session.opening)
        return;
    session.send("ST", [this, force](QString s) {
        if (!decode(s, force)) {
            session.close();
            session.state = "无法解析状态，已停止发送";
            append(session.state);
            updateState();
            return;
        }
    });
    for (int i = 0; i < 4; i++)
        session.send(QString(QChar(65 + i)) + "P", [this, i](QString s) {
            if (!parsePulse(s, i, pending[i])) {
                session.close();
                session.state = "暂存值无效";
                updateState();
                return;
            }
            if (i != 3)
                return;
            ready = true;
            QStringList changes;
            for (int j = 0; j < 4; j++)
                if (!(pending[j] == actual[j]))
                    changes << QString(QChar(65 + j));
            pendingLabel->setText(
                QString("%1生效    ·    待生效 %2")
                    .arg(automatic ? "自动" : "手动", changes.isEmpty() ? "无" : changes.join(" ")));
            report->appendPlainText("\n设备暂存");
            for (int j = 0; j < 4; j++)
                report->appendPlainText(pending[j].response(j));
            auto local = settings();
            QStringList diff;
            for (auto k : readback.keys()) {
                if (local[k] == readback[k])
                    continue;
                if (k == "frequency" &&
                    qAbs(local[k].toString().toDouble() - readback[k].toString().toDouble()) < .000001)
                    continue;
                diff << k;
            }
            Channels ch;
            editing = !draft(ch) || ch != actual || !diff.isEmpty();
            if (!diff.isEmpty())
                report->appendPlainText("\n与草稿不同的全局参数  " + diff.join(", "));
            append(editing ? "回读完成，存在差异。查看通道与诊断页。" : "回读完成，参数一致。");
            preview();
            ratePreview();
        });
}
void Panel::apply(int index, QString quad) {
    Channels ch;
    if (!draft(ch)) {
        warn("请检查全部时间输入");
        return;
    }
    if (pending != actual) {
        warn("设备已有待生效设置，请先在配置管理中处理。");
        return;
    }
    Channels after = actual;
    QStringList cmds;
    if (!quad.isEmpty()) {
        bool delay = quad == "QD";
        cmds << quad + " " + timeText(delay ? ch[0].delay : ch[0].width, 1) + "n";
        for (int i = 0; i < 4; i++) {
            if (delay)
                after[i].delay = ch[i].delay = ch[0].delay;
            else
                after[i].width = ch[i].width = ch[0].width;
        }
    } else
        for (int i = 0; i < 4; i++)
            if (index < 0 || i == index) {
                after[i] = ch[i];
                cmds << ch[i].command(i);
            }
    if (runningHz > maxRate(after)) {
        warn("当前触发频率过高，请先禁止触发或降低频率");
        return;
    }
    QString message = quad.isEmpty() ? "" : "四路采用 A 通道对应时间。\n";
    for (int i = 0; i < 4; i++)
        if (!(after[i] == actual[i]))
            message += after[i].response(i) + "\n";
    if (!ask(message + (automatic ? "应用设置可能中止当前周期。确认下发？"
                                  : "设备为手动生效模式，此次仅暂存。确认下发？")))
        return;
    if (!ready || session.busy())
        return;
    for (int i = 0; i < 4; i++)
        showRow(i, ch[i]);
    editing = true;
    if (automatic)
        session.send("AU 0");
    for (auto s : cmds)
        session.send(s);
    if (automatic) {
        session.send("IN");
        session.send("AU 1");
    }
    refresh();
}
void Panel::configure(QString group) {
    bool all = group == "all", tr = all || group == "trigger", bu = all || group == "burst",
         cl = all || group == "clock";
    Channels ch;
    if (!draft(ch)) {
        warn("请检查通道参数");
        return;
    }
    uint k = divisor->text().toUInt();
    int mode = source->currentIndex();
    if (tr && (!uintValid(divisor->text()) || (mode == 4 && k < 5) ||
               (mode == 5 && !frequencyValid(freq->text())))) {
        warn("内部时钟分频至少 5。DDS 范围 0.018 至 16000000 Hz。");
        return;
    }
    if (tr && !frequencyValid(freq->text()) && freq->text() != "0.000000") {
        warn("请检查 DDS 频率");
        return;
    }
    if (tr && mode >= 4) {
        double hz = (mode == 4 ? 80e6 : freq->text().toDouble()) / qMax(1u, k);
        if ((!all && ch != actual) || pending != actual || hz > maxRate(ch)) {
            warn("请先核对通道草稿、设备暂存和频率上限");
            return;
        }
    }
    if (all && pending != actual) {
        warn("请先处理设备暂存");
        return;
    }
    if (bu && (!uintValid(n->text()) || !uintValid(m->text()) ||
               ((burst->isChecked() || gate->currentIndex() >= 3) &&
                (!n->text().toUInt() || n->text().toUInt() > m->text().toUInt())))) {
        warn("请检查 32 位 N/M，启用时需 1 ≤ N ≤ M");
        return;
    }
    QStringList cmds;
    if (tr)
        cmds << "TR OF";
    if (all) {
        cmds << "AU 0";
        for (int i = 0; i < 4; i++)
            cmds << ch[i].command(i);
        cmds << "IN";
        if (automatic)
            cmds << "AU 1";
    }
    if (cl)
        cmds << "CL " + clocks[clockMode->currentIndex()].left(2) << "CT " + QString::number(trim->value());
    if (bu)
        cmds << "BU OF" << "GA OF" << "BN " + n->text() << "BM " + m->text()
             << (polarity->currentIndex() ? "GA NE" : "GA PO") << (load->currentIndex() ? "GA TE" : "GA HI")
             << "GA " + gates[gate->currentIndex()].left(2) << (burst->isChecked() ? "BU ON" : "BU OF");
    if (tr) {
        cmds << (term->currentIndex() ? "TR HI" : "TR TE") << "TL " + QString::number(level->value(), 'f', 3)
             << "TD " + divisor->text();
        if (frequencyValid(freq->text()))
            cmds << "SY " + freq->text();
        if (mode)
            cmds << "TR " + sources[mode].left(2);
    }
    if (!ask("配置可能中断时序或启动输出。请核对目标设备与下发内容。\n" + cmds.join("  /  ")))
        return;
    if (!ready || session.busy())
        return;
    const bool start = tr && mode > 0;
    const QString enable = start ? cmds.takeLast() : QString();
    const double expected = mode == 5 ? freq->text().toDouble() : 0;
    for (auto s : cmds)
        session.send(s);
    if (start) {
        // Verify the stopped configuration before a command can start pulse generation.
        session.send("ST", [this, enable, mode, expected, ch, k, all](QString reply) {
            const bool decoded = decode(reply, false);
            const double synth = readback["frequency"].toString().toDouble();
            const bool timingOk = mode < 4 || (mode == 4 ? 80e6 : synth) / qMax(1u, k) <= maxRate(actual);
            if (decoded && trigger == "OFF" && ((!all && mode < 4) || actual == ch) && timingOk &&
                readback["divisor"].toString().toUInt() == k &&
                (mode != 5 || qAbs(synth - expected) <= .021)) {
                session.send(enable);
            } else {
                append("启用前回读与预期不符，未发送启动命令。");
                info->setText("回读不一致，未启用触发。请检查设备状态。");
            }
            refresh();
        });
    } else
        refresh();
}
bool Panel::saveFile(QString file) {
    Channels ch;
    if ((source->currentIndex() == 4 && divisor->text().toUInt() < 5) ||
        (source->currentIndex() == 5 && !frequencyValid(freq->text())) ||
        ((burst->isChecked() || gate->currentIndex() >= 3) &&
         (!n->text().toUInt() || n->text().toUInt() > m->text().toUInt())))
        return false;
    if (!draft(ch) || !uintValid(divisor->text()) || !uintValid(n->text()) || !uintValid(m->text()) ||
        (!frequencyValid(freq->text()) && freq->text() != "0.000000"))
        return false;
    QJsonArray rowsJson;
    for (auto p : ch)
        rowsJson.append(QJsonObject{
            {"delayPs", QString::number(p.delay)}, {"widthPs", QString::number(p.width)}, {"mode", p.mode}});
    QSaveFile out(file);
    auto bytes =
        QJsonDocument(QJsonObject{{"version", 1}, {"channels", rowsJson}, {"settings", settings()}}).toJson();
    return out.open(QIODevice::WriteOnly) && out.write(bytes) == bytes.size() && out.commit();
}
bool Panel::loadFile(QString file) {
    QFile in(file);
    if (!in.open(QIODevice::ReadOnly) || in.size() > 65536)
        return false;
    auto root = QJsonDocument::fromJson(in.readAll()).object();
    auto arr = root["channels"].toArray();
    auto params = root["settings"].toObject();
    if (root["version"].toInt() != 1 || arr.size() != 4 || params.size() != fields.size())
        return false;
    Channels ch;
    QStringList changes;
    for (int i = 0; i < 4; i++) {
        auto p = arr[i].toObject();
        ch[i] = {parseTime(p["delayPs"].toString(), 0), parseTime(p["widthPs"].toString(), 0),
                 p["mode"].toInt(-1)};
        if (!ch[i].valid())
            return false;
        if (!ready || !(ch[i] == actual[i]))
            changes << QString(QChar(65 + i));
    }
    for (auto it = fields.begin(); it != fields.end(); ++it) {
        auto v = params[it.key()];
        auto w = it.value();
        if (auto c = qobject_cast<QComboBox *>(w))
            if (v.toInt(-1) < 0 || v.toInt() >= c->count())
                return false;
        if (qobject_cast<QCheckBox *>(w) && !v.isBool())
            return false;
        if (qobject_cast<QLineEdit *>(w) && it.key() != "frequency" && !uintValid(v.toString()))
            return false;
        if (v != readback.value(it.key()))
            changes << it.key();
    }
    auto f = params["frequency"].toString();
    const int mode = params["source"].toInt();
    if ((mode == 4 && params["divisor"].toString().toUInt() < 5) || (mode == 5 && !frequencyValid(f)) ||
        ((params["burst"].toBool() || params["gate"].toInt() >= 3) &&
         (!params["n"].toString().toUInt() ||
          params["m"].toString().toUInt() < params["n"].toString().toUInt())))
        return false;
    if ((!frequencyValid(f) && f != "0.000000") || params["trim"].toInt(-1) < 0 ||
        params["trim"].toInt() > 4095 || params["level"].toDouble() < .25 || params["level"].toDouble() > 3.3)
        return false;
    loading = true;
    for (int i = 0; i < 4; i++)
        showRow(i, ch[i]);
    for (auto it = fields.begin(); it != fields.end(); ++it)
        setField(it.value(), params[it.key()]);
    loading = false;
    editing = true;
    report->appendPlainText("已加载本地方案，未发送。与设备差异  " + changes.join(", "));
    preview();
    ratePreview();
    tabs->setCurrentIndex(0);
    return true;
}
