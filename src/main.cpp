#include "window.h"
int main(int argc, char **argv) {
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication app(argc, argv);
    app.setOrganizationName("T560Controller");
    app.setApplicationName("T560Controller");
    app.setApplicationVersion("1.0.0");
    bool smoke = app.arguments().contains("--smoke");
    Window w(smoke || app.arguments().contains("--demo"));
    if (smoke)
        w.setAttribute(Qt::WA_DontShowOnScreen);
    w.show();
    if (smoke)
        QTimer::singleShot(850, &w, [&] {
            auto &s = w.panel(0)->session;
            app.exit(s.online && !s.busy() && !s.opening ? 0 : 2);
        });
    return app.exec();
}
