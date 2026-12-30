// 说明：为启动流程测试提供单实例辅助程序。
#include "applicationinstance.h"
#include <QCoreApplication>
#include <QTextStream>
#include <QTimer>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().size() != 2) return 2;
    ApplicationInstance instance(app.arguments().at(1));
    const auto result = instance.acquire();
    if (result == ApplicationInstance::AlreadyRunning) return 42;
    if (result != ApplicationInstance::Primary) return 3;
    instance.setActivationHandler([&app] {
        QTextStream(stdout) << "ACTIVATED\n" << flush;
        app.quit();
    });
    QTextStream(stdout) << "PRIMARY\n" << flush;
    QTimer::singleShot(15000, &app, &QCoreApplication::quit);
    return app.exec();
}
