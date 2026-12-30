// 模块说明：安装期间显示等待窗口，避免用户误以为应用已经卡死。
#include "language.h"
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLockFile>
#include <QProgressBar>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>

#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace {
QString updateLockPath()
{
#ifdef ELECTRICSEEDING_STARTUP_TEST
    const QString testPath = qEnvironmentVariable("ELECTRICSEEDING_TEST_UPDATE_LOCK");
    if (!testPath.isEmpty()) return testPath;
#endif
    return QStringLiteral("/var/lib/electricseeding-ota/update.lock");
}

QString waiterLockPath()
{
#ifdef ELECTRICSEEDING_STARTUP_TEST
    const QString testPath = qEnvironmentVariable("ELECTRICSEEDING_TEST_WAITER_LOCK");
    if (!testPath.isEmpty()) return testPath;
#endif
    return QStringLiteral("/var/lib/electricseeding/.update-waiter.lock");
}

QString statusPath()
{
#ifdef ELECTRICSEEDING_STARTUP_TEST
    const QString testPath = qEnvironmentVariable("ELECTRICSEEDING_TEST_STATUS");
    if (!testPath.isEmpty()) return testPath;
#endif
    return QStringLiteral("/var/lib/electricseeding-ota/status.json");
}

QJsonObject updateStatus()
{
    QFile file(statusPath());
    if (!file.open(QIODevice::ReadOnly) || file.size() > 16384) return QJsonObject();
    return QJsonDocument::fromJson(file.readAll()).object();
}

bool updateInProgress()
{
    const QByteArray path = QFile::encodeName(updateLockPath());
    const int fd = ::open(path.constData(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    const int result = ::flock(fd, LOCK_SH | LOCK_NB);
    const int error = errno;
    ::close(fd);
    return result != 0 && (error == EWOULDBLOCK || error == EAGAIN);
}
}

// 只有检测到升级锁时显示等待窗口，安装解锁后再检查 APP 启动结果。
int main(int argc, char *argv[])
{
    if (!updateInProgress()) return 0;
    QApplication app(argc, argv);
    Language::initialize();
    QLockFile waiterLock(waiterLockPath());
    waiterLock.setStaleLockTime(0);
    if (!waiterLock.tryLock(0) || !updateInProgress()) return 0;

    QDialog window(nullptr, Qt::Dialog | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    window.setObjectName("updateWaiter");
    window.setFixedSize(520, 235);
    window.setStyleSheet(
        "QDialog#updateWaiter { background: white; border: 2px solid #CDE1EC; border-radius: 16px; }"
        "QLabel { color: #263A4A; font-family: MiSans; font-size: 18px; }"
        "QLabel#title { color: #18344B; font-size: 24px; font-weight: 600; }"
        "QLabel#hint { color: #718594; font-size: 15px; }"
        "QProgressBar { border: none; border-radius: 5px; background: #E9F0F4; height: 10px; }"
        "QProgressBar::chunk { border-radius: 5px; background: #2E89C9; }");
    QVBoxLayout *layout = new QVBoxLayout(&window);
    layout->setContentsMargins(30, 25, 30, 25);
    layout->setSpacing(12);
    QLabel *title = new QLabel(Language::text("正在安装更新"), &window);
    title->setObjectName("title");
    layout->addWidget(title);
    QLabel *description = new QLabel(Language::text("请稍候，安装结束后 APP 将自动打开。"), &window);
    description->setWordWrap(true);
    layout->addWidget(description);
    QProgressBar *progress = new QProgressBar(&window);
    progress->setRange(0, 0);
    progress->setTextVisible(false);
    layout->addWidget(progress);
    QLabel *hint = new QLabel(Language::text("请勿断电，无需重复打开 APP。"), &window);
    hint->setObjectName("hint");
    layout->addWidget(hint);
    QPushButton *openButton = new QPushButton(Language::text("打开 APP"), &window);
    openButton->setStyleSheet("background: #2E89C9; color: white; border: none;"
                              "border-radius: 8px; padding: 10px; font-size: 16px;");
    openButton->hide();
    QObject::connect(openButton, &QPushButton::clicked, &window, [&window, hint] {
        if (QProcess::startDetached("/usr/lib/electricseeding/electricseeding-launch", {}))
            window.close();
        else
            hint->setText(Language::text("启动失败，请从桌面图标打开 APP。"));
    });
    layout->addWidget(openButton);
    layout->addStretch();
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        QRect position = window.frameGeometry();
        position.moveCenter(screen->availableGeometry().center());
        window.move(position.topLeft());
    }
    QElapsedTimer afterUnlock;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &window, [&] {
        if (updateInProgress()) return;
        if (!afterUnlock.isValid()) afterUnlock.start();
        const QJsonObject status = updateStatus();
        const QString startup = status.value("startup").toString();
        if (startup == "pending" && afterUnlock.elapsed() < 240000) {
            title->setText(status.value("state").toString() == "failed" ? Language::text("升级未完成") : Language::text("安装完成"));
            description->setText(Language::text("正在打开 APP，请稍候。"));
            hint->setText(Language::text("请勿重复打开 APP。"));
            return;
        }
        if (startup == "failed" || startup == "pending") {
            title->setText(status.value("state").toString() == "failed" ? Language::text("升级未完成") : Language::text("安装完成"));
            description->setText(Language::text("APP 未能自动打开，请点击下方按钮。"));
            hint->setText(Language::text("也可以使用桌面图标打开 APP。"));
            progress->hide();
            openButton->show();
            timer.stop();
            return;
        }
        window.close();
    });
    timer.start(300);
    window.show();
    return app.exec();
}
