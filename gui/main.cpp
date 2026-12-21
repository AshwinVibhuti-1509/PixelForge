#include "Studio.hpp"
#include <cstdio>
#include <QApplication>
#include <QIcon>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("PixelForge Studio");
    app.setWindowIcon(QIcon(QStringLiteral(":/forge/B1-colour-256.png")));
    app.setApplicationVersion(FORGE_VERSION);
    if (app.arguments().contains("--version")) { std::puts(FORGE_VERSION); return 0; }
    Studio window;
    window.show();
    const auto args = app.arguments();
    if (args.size() == 2)
        window.openPath(args[1]);
    return app.exec();
}
