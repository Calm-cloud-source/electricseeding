#include "applicationinstance.h"

#include <QDir>
#include <QLocalSocket>

#ifdef Q_OS_LINUX
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#endif

ApplicationInstance::ApplicationInstance(const QString &directory)
    : m_socketPath(QDir(directory).filePath(".electricseeding-instance.socket")),
      m_lock(QDir(directory).filePath(".electricseeding-instance.lock"))
{
}

ApplicationInstance::~ApplicationInstance()
{
    if (m_primary) {
        m_server.close();
        QLocalServer::removeServer(m_socketPath);
    }
}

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

void ApplicationInstance::notifyPrimary()
{
    QLocalSocket socket;
    socket.connectToServer(m_socketPath);
    socket.waitForConnected(500);
}

void ApplicationInstance::setActivationHandler(const std::function<void()> &handler)
{
    m_activate = handler;
}
