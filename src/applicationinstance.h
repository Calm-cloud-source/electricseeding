// 模块说明：应用单实例锁与本地激活通知，避免重复启动产生多个控制界面。
#ifndef APPLICATIONINSTANCE_H
#define APPLICATIONINSTANCE_H

#include <QFile>
#include <QLocalServer>
#include <QString>
#include <functional>

// The lock remains held until the primary process exits, even if it crashes.
class ApplicationInstance
{
public:
    enum Result { Primary, AlreadyRunning, Error };

    explicit ApplicationInstance(const QString &directory);
    ~ApplicationInstance();
    Result acquire();
    void setActivationHandler(const std::function<void()> &handler);

private:
    void notifyPrimary();

    QString m_socketPath;
    QFile m_lock;
    QLocalServer m_server;
    std::function<void()> m_activate;
    bool m_primary = false;
};

#endif
