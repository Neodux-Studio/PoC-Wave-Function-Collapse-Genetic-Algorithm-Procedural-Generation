#include <QApplication>
#include "WfcExplorer.hpp"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("WFC + GA Procedural Generator — PoC");

    WfcExplorer explorer;
    explorer.setWindowTitle("WFC + GA Procedural Generator — PoC");
    explorer.resize(1400, 860);
    explorer.show();

    return app.exec();
}
