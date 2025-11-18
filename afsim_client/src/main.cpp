#include <QtWidgets/QApplication>

#include "afsim_client/MainWindow.hpp"
#include <QTextCodec>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QTextCodec::setCodecForLocale(QTextCodec::codecForName("UTF-8"));
    afsim::MainWindow window;
    window.show();

    return app.exec();
}
