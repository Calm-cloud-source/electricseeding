// 模块说明：后台检查 APP 更新并在适当时机提示用户。
#include "language.h"
#include "updatenotifier.h"
#include "upgradedialog.h"
#include "controllerotasession.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>
#include <QWindow>

namespace {
const int kInitialDelayMs = 8000;
const int kRetryDelayMs = 2 * 60 * 1000;
const int kNormalDelayMs = 30 * 60 * 1000;
const int kPromptRetryMs = 5000;

class UpdatePrompt : public QDialog
{
public:
    explicit UpdatePrompt(QWidget *parent)
        : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint) {}

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_dragging = true;
            m_dragOffset = event->globalPos() - frameGeometry().topLeft();
            event->accept();
            return;
        }
        QDialog::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (m_dragging && (event->buttons() & Qt::LeftButton)) {
            move(event->globalPos() - m_dragOffset);
            event->accept();
            return;
        }
        QDialog::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && m_dragging) {
            m_dragging = false;
            event->accept();
            return;
        }
        QDialog::mouseReleaseEvent(event);
    }

private:
    QPoint m_dragOffset;
    bool m_dragging = false;
};
}

// 初始化后台更新检测和定时器。
UpdateNotifier::UpdateNotifier(QWidget *window, const std::function<bool()> &isMachineWorking,
                               QNetworkAccessManager *network, const QString &installedVersionOverride,
                               bool startAutomatically)
    : QObject(window), m_window(window), m_isMachineWorking(isMachineWorking),
      m_network(network), m_versionOverride(installedVersionOverride)
{
    m_checkTimer.setSingleShot(true);
    connect(&m_checkTimer, &QTimer::timeout, this, &UpdateNotifier::checkNow);
    m_promptTimer.setSingleShot(true);
    connect(&m_promptTimer, &QTimer::timeout, this, &UpdateNotifier::showPendingPrompt);
    connect(&m_networkConfiguration, &QNetworkConfigurationManager::onlineStateChanged,
            this, [this](bool online) {
        if (!online || m_prompted || m_checking || !m_pendingVersion.isEmpty()) return;
        const int remaining = m_lastAttempt.isValid() ? qMax(0, 30000 - int(m_lastAttempt.elapsed())) : 0;
        const int delay = qMax(3000, remaining);
        if (!m_checkTimer.isActive() || m_checkTimer.remainingTime() > delay) scheduleCheck(delay);
    });
    if (startAutomatically) scheduleCheck(kInitialDelayMs);
}

// 安排下一次后台检查。
void UpdateNotifier::scheduleCheck(int delayMs)
{
    if (!m_prompted) m_checkTimer.start(delayMs);
}

// 创建复用的升级中心，并连接检测结果。
void UpdateNotifier::createDialog(const QString &installedVersion)
{
    if (m_dialog) return;
    m_dialog = new UpgradeDialog(m_isMachineWorking, m_window, m_network, installedVersion);
    m_dialog->setControllerUpgradeContext(m_controllerSession, m_controllerReadiness);
    connect(m_dialog, &UpgradeDialog::automaticCheckFinished, this,
            [this](const QString &version, bool error) {
        m_checking = false;
        if (m_prompted) return;
        if (version.isEmpty()) {
            scheduleCheck(error ? kRetryDelayMs : kNormalDelayMs);
            return;
        }
        m_pendingVersion = version;
        showPendingPrompt();
    });
    connect(m_dialog, &UpgradeDialog::installStarted, this, [this] {
        if (m_dialog) m_dialog->accept();
        m_window->close();
        QCoreApplication::quit();
    });
}

// 为升级中心提供控制器 OTA 会话及设备状态检查。
void UpdateNotifier::setControllerUpgradeContext(ControllerOtaSession *session,
                                                  const std::function<QString()> &readiness)
{
    m_controllerSession = session;
    m_controllerReadiness = readiness;
    if (m_dialog) m_dialog->setControllerUpgradeContext(session, readiness);
}

// 查询当前安装的 Debian 包版本。
void UpdateNotifier::queryInstalledVersion()
{
    if (m_versionQuery) return;
    QProcess *query = new QProcess(this);
    m_versionQuery = query;
    connect(query, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, query](int code, QProcess::ExitStatus status) {
        m_versionQuery.clear();
        const QString output = QString::fromUtf8(query->readAllStandardOutput()).trimmed();
        query->deleteLater();
        if (status != QProcess::NormalExit || code != 0 || !output.startsWith("installed:") ||
            output.size() <= 10) {
            scheduleCheck(kRetryDelayMs);
            return;
        }
        createDialog(output.mid(10));
        checkNow();
    });
    connect(query, &QProcess::errorOccurred, this, [this, query](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) return;
        m_versionQuery.clear();
        query->deleteLater();
        scheduleCheck(kRetryDelayMs);
    });
    QTimer::singleShot(3000, query, [query] {
        if (query->state() != QProcess::NotRunning) query->kill();
    });
    query->start("/usr/bin/dpkg-query", {"-W", "-f=${db:Status-Status}:${Version}", "electricseeding"});
}

// 满足检查条件时发起后台版本查询。
void UpdateNotifier::checkNow()
{
    if (m_prompted || m_checking) return;
    if (!m_pendingVersion.isEmpty()) {
        showPendingPrompt();
        return;
    }
    if (!m_dialog) {
        if (m_versionOverride.isEmpty()) {
            queryInstalledVersion();
            return;
        }
        createDialog(m_versionOverride);
    }
    if (m_dialog->isVisible()) {
        scheduleCheck(30000);
        return;
    }
    m_lastAttempt.restart();
    m_checking = true;
    if (!m_dialog->startAutomaticCheck()) {
        m_checking = false;
        scheduleCheck(kRetryDelayMs);
    }
}

// 有新版本时提示用户；同一次 APP 运行最多弹出一次。
void UpdateNotifier::showPendingPrompt()
{
    if (m_prompted || m_pendingVersion.isEmpty() || !m_dialog) return;
    if (!m_dialog->hasAvailableUpdate(m_pendingVersion)) {
        m_pendingVersion.clear();
        scheduleCheck(kRetryDelayMs);
        return;
    }
    if (!m_window->isVisible() || m_window->isMinimized() || QApplication::activeModalWidget()) {
        m_promptTimer.start(kPromptRetryMs);
        return;
    }
    // 本次进程一旦展示过提示，就不再自动弹出；用户自行决定是否更新。
    m_prompted = true;
    m_checkTimer.stop();
    const QString version = m_pendingVersion;
    m_pendingVersion.clear();

    // Keep the prompt modeless so the underlying controls remain available.
    QDialog *prompt = new UpdatePrompt(m_window);
    prompt->setObjectName("automaticUpdatePrompt");
    prompt->setAttribute(Qt::WA_DeleteOnClose);
    prompt->setWindowModality(Qt::NonModal);
    prompt->setFixedSize(440, 240);
    prompt->setStyleSheet(
        "QDialog#automaticUpdatePrompt { background: white; border: 2px solid #CEE0EB; border-radius: 16px; }"
        "QLabel { color: #263A4A; font-family: MiSans; font-size: 16px; }"
        "QLabel#updatePromptTitle { color: #18344B; font-size: 23px; font-weight: 600; }"
        "QPushButton { min-height: 42px; border-radius: 8px; padding: 2px 20px; font-size: 16px; }"
        "QPushButton#updatePromptLaterButton { background: #EAF3F9; color: #267AB5; border: 1px solid #CDE2F0; }"
        "QPushButton#updatePromptAcceptButton { background: #2E89C9; color: white; border: none; font-weight: 600; }"
        "QPushButton#updatePromptAcceptButton:pressed { background: #206A9E; }"
        "QPushButton#updatePromptCloseButton { min-height: 0; padding: 0; border: none; border-radius: 8px; background: #F0F5F8; color: #718594; font-size: 28px; }"
        "QPushButton#updatePromptCloseButton:hover { background: #E0EAF0; color: #18344B; }"
        "QPushButton#updatePromptCloseButton:pressed { background: #CEDFE9; }");
    QVBoxLayout *layout = new QVBoxLayout(prompt);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(10);
    QLabel *title = new QLabel(Language::text("发现新版本"), prompt);
    title->setObjectName("updatePromptTitle");
    title->setAttribute(Qt::WA_TransparentForMouseEvents);
    QHBoxLayout *heading = new QHBoxLayout;
    heading->addWidget(title);
    heading->addStretch();
    QPushButton *close = new QPushButton(QStringLiteral("×"), prompt);
    close->setObjectName("updatePromptCloseButton");
    close->setFixedSize(42, 42);
    close->setCursor(Qt::PointingHandCursor);
    close->setAccessibleName(Language::text("关闭更新提示"));
    close->setToolTip(Language::text("关闭"));
    heading->addWidget(close);
    layout->addLayout(heading);
    QLabel *message = new QLabel(Language::text("发现 APP 新版本 %1。是否现在下载更新？").arg(version), prompt);
    message->setWordWrap(true);
    message->setAttribute(Qt::WA_TransparentForMouseEvents);
    layout->addWidget(message);
    QLabel *hint = new QLabel(Language::text("安装前仍需停机并确认。"), prompt);
    hint->setStyleSheet("color: #718594; font-size: 14px;");
    hint->setAttribute(Qt::WA_TransparentForMouseEvents);
    layout->addWidget(hint);
    layout->addStretch();
    QHBoxLayout *buttons = new QHBoxLayout;
    buttons->addStretch();
    QPushButton *later = new QPushButton(Language::text("暂不更新"), prompt);
    later->setObjectName("updatePromptLaterButton");
    QPushButton *accept = new QPushButton(Language::text("现在更新"), prompt);
    accept->setObjectName("updatePromptAcceptButton");
    buttons->addWidget(later);
    buttons->addWidget(accept);
    layout->addLayout(buttons);
    connect(close, &QPushButton::clicked, prompt, &QDialog::reject);
    connect(later, &QPushButton::clicked, prompt, &QDialog::reject);
    connect(accept, &QPushButton::clicked, this, [this, prompt] {
        prompt->close();
        showUpgradeCenter(true);
    });
    QScreen *screen = m_window->windowHandle() ? m_window->windowHandle()->screen() : nullptr;
    if (!screen) screen = QGuiApplication::primaryScreen();
    const QRect screenRect = screen ? screen->geometry() : m_window->frameGeometry();
    QRect centered = prompt->rect();
    centered.moveCenter(screenRect.center());
    prompt->move(centered.topLeft());
    prompt->show();
    emit promptShown(version);
}

// 打开升级中心，可按用户选择开始下载。
void UpdateNotifier::showUpgradeCenter(bool downloadNow)
{
    if (!m_dialog) createDialog(m_versionOverride);
    if (m_dialog->isVisible()) {
        m_dialog->raise();
        m_dialog->activateWindow();
        return;
    }
    if (downloadNow && m_dialog->hasAvailableUpdate()) {
        QTimer::singleShot(0, m_dialog, [this] {
            if (m_dialog) m_dialog->downloadAvailableUpdate();
        });
    }
    m_dialog->exec();
}
