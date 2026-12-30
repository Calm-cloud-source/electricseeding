// 模块说明：后台检查 APP 更新并在适当时机提示用户。
#ifndef UPDATENOTIFIER_H
#define UPDATENOTIFIER_H

#include <QElapsedTimer>
#include <QNetworkConfigurationManager>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <functional>

class QNetworkAccessManager;
class QProcess;
class QWidget;
class UpgradeDialog;
class ControllerOtaSession;

class UpdateNotifier : public QObject
{
    Q_OBJECT
public:
    explicit UpdateNotifier(QWidget *window, const std::function<bool()> &isMachineWorking,
                            QNetworkAccessManager *network = nullptr,
                            const QString &installedVersionOverride = QString(),
                            bool startAutomatically = true);
    void checkNow();
    void showUpgradeCenter(bool downloadNow = false);
    void setControllerUpgradeContext(ControllerOtaSession *session,
                                     const std::function<QString()> &readiness);

signals:
    void promptShown(const QString &version);

private:
    void createDialog(const QString &installedVersion = QString());
    void queryInstalledVersion();
    void scheduleCheck(int delayMs);
    void showPendingPrompt();

    QWidget *m_window;
    std::function<bool()> m_isMachineWorking;
    QNetworkAccessManager *m_network;
    QString m_versionOverride;
    QPointer<UpgradeDialog> m_dialog;
    QPointer<ControllerOtaSession> m_controllerSession;
    std::function<QString()> m_controllerReadiness;
    QPointer<QProcess> m_versionQuery;
    QTimer m_checkTimer;
    QTimer m_promptTimer;
    QElapsedTimer m_lastAttempt;
    QNetworkConfigurationManager m_networkConfiguration;
    QString m_pendingVersion;
    bool m_checking = false;
    bool m_prompted = false;
};

#endif
