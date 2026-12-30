// 模块说明：应用单实例锁与本地激活通知，避免重复启动产生多个控制界面。
#include "applicationinstance.h"

#include <QDir>
#include <QLocalSocket>

#ifdef Q_OS_LINUX
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#endif

// 设置运行目录，供单实例锁和进程间通知使用。
ApplicationInstance::ApplicationInstance(const QString &directory)
    : m_socketPath(QDir(directory).filePath(".electricseeding-instance.socket")),
      m_lock(QDir(directory).filePath(".electricseeding-instance.lock"))
{
}

// 释放单实例资源及本进程创建的本地服务。
ApplicationInstance::~ApplicationInstance()
{
    if (m_primary) {
        m_server.close();
        QLocalServer::removeServer(m_socketPath);
    }
}

// 尝试获取单实例所有权；已有实例时通知原窗口。
ApplicationInstance::Result ApplicationInstance::acquire()
{
#ifdef Q_OS_LINUX
    if (!m_lock.open(QIODevice::ReadWrite)) return Error;
    const int flags = ::fcntl(m_lock.handle(), F_GETFD);
    if (flags < 0 || ::fcntl(m_lock.handle(), F_SETFD, flags | FD_CLOEXEC) < 0) return Error;
    if (::flock(m_lock.handle(), LOCK_EX | LOCK_NB) != 0) {
        if (errno != EWOULDBLOCK && errno != EAGAIN) return Error;
        notifyPrimary();
        return AlreadyRunning;
    }
    m_primary = true;
    QLocalServer::removeServer(m_socketPath);
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (m_server.listen(m_socketPath)) {
        QObject::connect(&m_server, &QLocalServer::newConnection, &m_server, [this] {
            while (QLocalSocket *socket = m_server.nextPendingConnection()) {
                // Only acknowledge after the main window has installed its handler.
                // The installer uses this response to confirm that the UI event loop is running.
                if (m_activate) {
                    socket->write("READY\n");
                    socket->flush();
                    m_activate();
                }
                socket->disconnectFromServer();
                socket->deleteLater();
            }
        });
    }
#endif
    return Primary;
}

// 通过本地套接字请求已有实例激活。
void ApplicationInstance::notifyPrimary()
{
    QLocalSocket socket;
    socket.connectToServer(m_socketPath);
    socket.waitForConnected(500);
}

// 设置收到激活请求时执行的界面回调。
void ApplicationInstance::setActivationHandler(const std::function<void()> &handler)
{
    m_activate = handler;
}
