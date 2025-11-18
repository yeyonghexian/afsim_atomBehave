#include <QtWidgets/QApplication>

#include "afsim_client/MainWindow.hpp"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    afsim::MainWindow window;
    window.show();

    return app.exec();
}
