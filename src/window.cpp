#include "window.h"
#include "ui_device_bar.h"
#include <QSerialPortInfo>

namespace {
class DeviceDialog : public QDialog {
  public:
    Endpoint endpoint;
    DeviceDialog(Endpoint e, QWidget *parent) : QDialog(parent), endpoint(e) {
        setWindowTitle("设备与通信设置");
        setMinimumWidth(450);
        auto form = new QFormLayout(this);
        auto name = new QLineEdit(e.name);
        auto type = new QComboBox;
        type->addItems({"模拟设备", "RS-232 串口", "TCP/IP 网口"});
        const QStringList types{"SIM", "COM", "TCP"};
        type->setCurrentIndex(qMax(0, types.indexOf(e.type)));
        form->addRow("设备名称", name);
        form->addRow("连接方式", type);
        auto pages = new QStackedWidget;
        pages->addWidget(new QLabel("独立模拟设备，不访问外部接口。"));
        auto serial = new QWidget;
        auto sf = new QFormLayout(serial);
        auto com = new QComboBox;
        com->setEditable(true);
        auto rescan = new QPushButton("刷新");
        auto scan = [com] {
            auto old = com->currentText();
            com->clear();
            for (const auto &p : QSerialPortInfo::availablePorts())
                com->addItem(p.portName());
            if (!old.isEmpty())
                com->setCurrentText(old);
        };
        scan();
        if (!e.portName.isEmpty())
            com->setCurrentText(e.portName);
        connect(rescan, &QPushButton::clicked, this, scan);
        auto h = new QHBoxLayout;
        h->addWidget(com);
        h->addWidget(rescan);
        sf->addRow("端口", h);
        auto baud = new QSpinBox;
        baud->setRange(300, 3000000);
        baud->setValue(e.baud);
        sf->addRow("波特率", baud);
        auto bits = new QComboBox;
        bits->addItems({"7", "8"});
        bits->setCurrentIndex(e.bits == 7 ? 0 : 1);
        sf->addRow("数据位", bits);
        auto stop = new QComboBox;
        stop->addItems({"1", "2"});
        stop->setCurrentIndex(e.stop - 1);
        sf->addRow("停止位", stop);
        auto parity = new QComboBox;
        parity->addItems({"无", "偶", "奇"});
        parity->setCurrentIndex(e.parity ? e.parity - 1 : 0);
        sf->addRow("校验", parity);
        pages->addWidget(serial);
        auto tcp = new QWidget;
        auto tf = new QFormLayout(tcp);
        auto host = new QLineEdit(e.host);
        host->setPlaceholderText("IP 地址或主机名");
        auto port = new QSpinBox;
        port->setRange(1, 65535);
        port->setValue(e.port);
        tf->addRow("主机", host);
        tf->addRow("端口", port);
        pages->addWidget(tcp);
        pages->setCurrentIndex(type->currentIndex());
        connect(type, qOverload<int>(&QComboBox::currentIndexChanged), pages,
                &QStackedWidget::setCurrentIndex);
        form->addRow(pages);
        auto timeout = new QSpinBox;
        timeout->setRange(500, 30000);
        timeout->setValue(e.timeout);
        form->addRow("超时 (ms)", timeout);
        auto startup = new QCheckBox("启动时连接");
        startup->setChecked(e.startup);
        auto retry = new QCheckBox("断线后每 4 秒重连，只读取设备状态");
        retry->setChecked(e.reconnect);
        form->addRow(startup);
        form->addRow(retry);
        auto actions = new QDialogButtonBox;
        auto test = actions->addButton("测试连接", QDialogButtonBox::ActionRole);
        actions->addButton("确定", QDialogButtonBox::AcceptRole);
        actions->addButton("取消", QDialogButtonBox::RejectRole);
        form->addRow(actions);
        auto collect = [=] {
            endpoint.name = name->text().trimmed();
            endpoint.type = types[type->currentIndex()];
            endpoint.portName = com->currentText().trimmed().toUpper();
            endpoint.host = host->text().trimmed();
            endpoint.port = port->value();
            endpoint.baud = baud->value();
            endpoint.bits = bits->currentText().toInt();
            endpoint.parity = parity->currentIndex() ? parity->currentIndex() + 1 : 0;
            endpoint.stop = stop->currentIndex() + 1;
            endpoint.startup = startup->isChecked();
            endpoint.reconnect = retry->isChecked();
            endpoint.timeout = timeout->value();
            if (endpoint.name.isEmpty() || (endpoint.type == "TCP" && endpoint.host.isEmpty()) ||
                (endpoint.type == "COM" &&
                 !QRegularExpression("^COM[1-9][0-9]*$").match(endpoint.portName).hasMatch())) {
                QMessageBox::warning(this, "参数不完整", "请检查名称、主机或 COM 端口");
                return false;
            }
            return true;
        };
        connect(test, &QPushButton::clicked, this, [this, collect] {
            if (collect())
                done(2);
        });
        connect(actions, &QDialogButtonBox::accepted, this, [this, collect] {
            if (collect())
                accept();
        });
        connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }
};
} // namespace
Window::Window(bool demo) : isolated(demo) {
    setWindowTitle("T560 Controller    /    数字延时脉冲发生器");
    const QSize screen = QGuiApplication::primaryScreen()->availableGeometry().size();
    resize(QSize(1340, 850).boundedTo(screen - QSize(32, 64)));
    auto central = new QWidget;
    setCentralWidget(central);
    auto root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    auto strip = new QFrame;
    strip->setObjectName("strip");
    Ui::DeviceBar toolbar;
    toolbar.setupUi(strip);
    count = toolbar.onlineCount;
    auto tool = [this](QHBoxLayout *h, QString text, std::function<void()> fn) {
        auto b = new QPushButton(text);
        h->addWidget(b);
        connect(b, &QPushButton::clicked, this, [fn] { fn(); });
    };
    auto split = new QSplitter;
    auto side = new QWidget;
    side->setMinimumWidth(217);
    connect(toolbar.toggleList, &QPushButton::clicked, this,
            [side] { side->setVisible(!side->isVisible()); });
    connect(toolbar.openAll, &QPushButton::clicked, this, [this] {
        for (int i = 0; i < stack->count(); i++)
            panel(i)->session.open();
    });
    connect(toolbar.closeAll, &QPushButton::clicked, this, [this] {
        for (int i = 0; i < stack->count(); i++)
            panel(i)->session.close();
    });
    root->addWidget(strip);
    root->addWidget(split, 1);
    auto nav = new QVBoxLayout(side);
    auto label = new QLabel("设备管理");
    label->setProperty("heading", true);
    nav->addWidget(label);
    nav->addWidget(list = new QListWidget, 1);
    auto tools = new QHBoxLayout;
    nav->addLayout(tools);
    tool(tools, "添加", [this] { edit(-1); });
    tool(tools, "编辑", [this] {
        if (list->currentRow() >= 0)
            edit(list->currentRow());
    });
    tool(tools, "删除", [this] { remove(); });
    split->addWidget(side);
    stack = new QStackedWidget;
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(stack);
    split->addWidget(scroll);
    split->setStretchFactor(1, 1);
    split->setSizes({235, 1100});
    connect(list, &QListWidget::currentRowChanged, stack, &QStackedWidget::setCurrentIndex);
    connect(list, &QListWidget::itemDoubleClicked, this, [this] {
        if (auto p = panel(list->currentRow()))
            p->toggle();
    });
    setStyleSheet(R"(
        QWidget {font: 14px "Microsoft YaHei UI";color:#183652;}
        QMainWindow, QStackedWidget, QScrollArea {background:#eff4f8;}
        QFrame#strip {background:#112c45;}
        #strip QLabel {color:#deecfb;}
        #strip QLabel#brand {font-size:21px;font-weight:bold;color:white;padding-left:12px;}
        #strip QPushButton {background:#264760;color:white;border-color:#486981;}
        #strip QPushButton:hover {background:#345c7a;}
        QLabel[heading="true"] {font-weight:bold;font-size:18px;color:#14385a;}
        QPushButton,QComboBox,QSpinBox,QDoubleSpinBox,QLineEdit {background:white;border:1px solid #c2d1df;border-radius:4px;padding:5px 7px;min-height:20px;}
        QLineEdit:focus,QComboBox:focus {border-color:#1476dc;}
        QPushButton:hover {background:#e5f2ff;border-color:#4c9bde;}
        QPushButton#primary:enabled {color:white;background:#1163ce;}
        QPushButton#stop {color:#ad342d;background:#fff3f1;}
        QWidget:disabled {color:#8b9eae;}
        QPushButton:disabled,QLineEdit:disabled {background:#edf2f5;}
        QListWidget {background:white;border:0;border-radius:6px;}
        QListWidget::item {padding:12px 8px;border-bottom:1px solid #e5edf4;}
        QListWidget::item:selected {background:#dceeff;color:#064fa6;border-left:3px solid #1669cf;}
        QTabWidget::pane {border:1px solid #d6e3ee;background:white;}
        QTabBar::tab {background:#eff4f8;padding:10px 11px;color:#516b80;}
        QTabBar::tab:selected {background:white;color:#095bc1;border-bottom:3px solid #1367d7;}
        QTabWidget > QStackedWidget {background:white;}
        QPlainTextEdit {background:#10283e;color:#beeada;font:15px Consolas,"Microsoft YaHei UI";padding:10px;border:0;}
    )");
    if (!demo) {
        QSettings s;
        auto devices = s.value("devices").toList();
        for (auto d : devices)
            addDevice(Endpoint::load(d.toMap()));
    }
    if (!stack->count()) {
        Endpoint e;
        e.name = "模拟设备 01";
        e.startup = true;
        addDevice(e);
    }
    list->setCurrentRow(0);
}
Panel *Window::panel(int index) const {
    return static_cast<Panel *>(stack->widget(index));
}
bool Window::addDevice(Endpoint e) {
    for (int i = 0; i < stack->count(); i++) {
        auto d = panel(i)->session.device;
        if (d.key() == e.key() || d.id == e.id)
            return false;
    }
    auto p = new Panel(e);
    stack->addWidget(p);
    list->addItem("");
    p->notify = [this] { updateList(); };
    list->setCurrentRow(stack->count() - 1);
    if (e.startup)
        p->session.open();
    updateList();
    return true;
}
void Window::updateList() {
    int online = 0;
    for (int i = 0; i < stack->count(); i++) {
        auto &s = panel(i)->session;
        bool ok = s.online && !s.opening;
        if (ok)
            ++online;
        auto item = list->item(i);
        if (!item)
            continue;
        item->setText((ok ? "●  " : "○  ") + s.device.name + "\n    " + s.device.address());
        item->setToolTip(s.state);
        item->setForeground(QColor(ok ? "#00796c" : "#5b7084"));
    }
    count->setText(QString("在线 %1 / %2   ").arg(online).arg(stack->count()));
}
void Window::edit(int index) {
    auto p = index >= 0 ? panel(index) : nullptr;
    if (p && (p->session.online || p->session.opening || p->session.state.contains("重连"))) {
        QMessageBox::information(this, "编辑", "请先断开该设备");
        return;
    }
    Endpoint e;
    if (p)
        e = p->session.device;
    else
        e.name = QString("T560-%1").arg(stack->count() + 1, 2, 10, QChar('0'));
    DeviceDialog dlg(e, this);
    while (int result = dlg.exec()) {
        auto d = dlg.endpoint;
        bool duplicate = false;
        for (int i = 0; i < stack->count(); i++)
            if (index != i && panel(i)->session.device.key() == d.key())
                duplicate = true;
        if (duplicate) {
            QMessageBox::warning(this, "重复接口", "该串口或网络端点已分配给其他设备。");
            continue;
        }
        if (result == 2) {
            Session probe(nullptr);
            probe.device = d;
            probe.device.reconnect = false;
            QProgressDialog progress("只读识别设备…", "取消", 0, 0, this);
            probe.changed = [&] {
                if (!probe.opening && probe.state != "未连接")
                    progress.accept();
            };
            probe.open();
            if (probe.opening)
                progress.exec();
            probe.changed = {};
            QMessageBox::information(this, "连接测试", probe.opening ? "已取消" : probe.state);
            probe.close();
            continue;
        }
        if (p) {
            if (p->dirty() &&
                QMessageBox::question(this, "编辑", "重新建立设备页面将丢弃草稿，继续？") != QMessageBox::Yes)
                return;
            p->notify = {};
            stack->removeWidget(p);
            delete p;
            delete list->takeItem(index);
        }
        addDevice(d);
        save();
        break;
    }
}
void Window::remove() {
    auto i = list->currentRow();
    auto p = panel(i);
    if (!p || QMessageBox::question(this, "移除设备", "删除设备及草稿？断开连接不会停止硬件输出。",
                                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    p->notify = {};
    p->session.close();
    stack->removeWidget(p);
    delete p;
    delete list->takeItem(i);
    updateList();
    save();
}
void Window::save() {
    if (isolated)
        return;
    QVariantList all;
    for (int i = 0; i < stack->count(); i++)
        all << panel(i)->session.device.save();
    QSettings().setValue("devices", all);
}
void Window::closeEvent(QCloseEvent *ev) {
    bool dirty = false;
    for (int i = 0; i < stack->count(); i++)
        dirty |= panel(i)->dirty() || panel(i)->session.busy();
    if (!isolated && dirty &&
        QMessageBox::question(this, "退出", "有未同步的编辑或命令，确定退出？关闭程序不会停止设备。") !=
            QMessageBox::Yes) {
        ev->ignore();
        return;
    }
    save();
    for (int i = 0; i < stack->count(); i++)
        panel(i)->session.close();
    ev->accept();
}
