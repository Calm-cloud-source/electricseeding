// 模块说明：APP 升级检查、下载、本地文件选择与安装请求界面。
#ifndef UPGRADEDIALOG_H
#define UPGRADEDIALOG_H

#include <QByteArray>
#include <QDialog>
#include <QElapsedTimer>
#include <QFile>
#include <QLocalSocket>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <functional>

class QLabel;
class QLineEdit;
class QNetworkReply;
class QProgressBar;
class QPushButton;
class QProcess;
class QCloseEvent;
class ControllerOtaSession;

class UpgradeDialog : public QDialog
{
    Q_OBJECT
public:
    explicit UpgradeDialog(const std::function<bool()> &isMachineWorking, QWidget *parent = nullptr,
                           QNetworkAccessManager *networkManager = nullptr,
                           const QString &installedVersionOverride = QString());
    bool startAutomaticCheck();
    bool hasAvailableUpdate(const QString &version = QString()) const;
    void downloadAvailableUpdate();
    void setControllerUpgradeContext(ControllerOtaSession *session,
                                     const std::function<QString()> &readiness);

signals:
    void installStarted();
    void automaticCheckFinished(const QString &availableVersion, bool error);

private:
    enum DownloadState { DownloadIdle, DownloadActive, DownloadPaused };
    void chooseFile();
    void checkForUpdates();
    void downloadPackage();
    void downloadCustomPackage();
    void startPackageDownload(const QUrl &url, const QUrl &signatureUrl, const QString &assetName,
                              const QUrl &packageFallback = QUrl(), const QUrl &signatureFallback = QUrl());
    void clearAvailableUpdate();
    void startReleaseLookup();
    void cancelReleaseLookup();
    void readReleaseMetadata();
    void finishReleaseLookup();
    void finishReleaseCheck(const QString &message, bool error = false);
    void startDownload(const QUrl &url, const QString &path, bool signature, bool resume = false);
    bool prepareDownloadResponse();
    void readDownload();
    void finishDownload();
    void pauseDownload();
    void resumeDownload();
    void stopDownload();
    void discardDownloadFiles();
    void restorePreviousSelection();
    bool isTemporaryDownload(const QString &path) const;
    void beginInstall();
    void handleServiceReply();
    void showStatus(const QString &message, bool error = false);
    void setBusy(bool busy);
    void loadLastStatus();
    void done(int result) override;
    void closeEvent(QCloseEvent *event) override;

    std::function<bool()> m_isMachineWorking;
    QNetworkAccessManager m_ownedNetwork;
    QNetworkAccessManager *m_network;
    QNetworkReply *m_reply = nullptr;
    QPointer<QProcess> m_versionComparison;
    QFile m_downloadFile;
    QTemporaryDir m_tempDirectory;
    QUrl m_downloadPackageUrl;
    QUrl m_downloadPackageFallbackUrl;
    QUrl m_downloadSignatureFallbackUrl;
    QUrl m_currentDownloadUrl;
    QString m_currentDownloadPath;
    QUrl m_availablePackageUrl;
    QUrl m_availableSignatureUrl;
    QUrl m_availablePackageFallbackUrl;
    QUrl m_availableSignatureFallbackUrl;
    QByteArray m_releaseMetadata;
    QString m_assetName;
    QString m_previousPackagePath;
    QString m_previousSignaturePath;
    QString m_previousPackageLabel;
    QString m_downloadPackagePath;
    QString m_downloadSignaturePath;
    QString m_availableAssetName;
    QString m_availableVersion;
    QString m_installedVersion;
    bool m_automaticCheck = false;
    bool m_checkingRelease = false;
    bool m_choosingLocalFile = false;
    DownloadState m_downloadState = DownloadIdle;
    quint64 m_downloadGeneration = 0;
    bool m_responseChecked = false;
    QByteArray m_resumeValidator;
    qint64 m_requestOffset = 0;
    qint64 m_expectedDownloadBytes = -1;
    bool m_downloadingSignature = false;
    bool m_downloadTimedOut = false;
    bool m_downloadApiMetadata = false;
    bool m_downloadFallbackTried = false;
    int m_downloadRetries = 0;
    QElapsedTimer m_downloadElapsed;
    qint64 m_downloadedBytes = 0;
    QString m_downloadError;
    QString m_packagePath;
    QString m_signaturePath;
    QLocalSocket m_socket;
    QByteArray m_serviceBuffer;
    QTimer m_timeout;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_packageLabel = nullptr;
    QLineEdit *m_urlEdit = nullptr;
    QProgressBar *m_progress = nullptr;
    QPushButton *m_chooseButton = nullptr;
    QPushButton *m_checkButton = nullptr;
    QPushButton *m_downloadButton = nullptr;
    QPushButton *m_customDownloadButton = nullptr;
    QPushButton *m_pauseDownloadButton = nullptr;
    QPushButton *m_stopDownloadButton = nullptr;
    QPushButton *m_addressButton = nullptr;
    QPushButton *m_installButton = nullptr;
    QPushButton *m_masterUpgradeButton = nullptr;
    QPushButton *m_slaveUpgradeButton = nullptr;
    QPointer<ControllerOtaSession> m_controllerSession;
    std::function<QString()> m_controllerReadiness;
    bool m_busy = false;

#ifdef ELECTRICSEEDING_UPGRADE_TEST
    friend struct UpgradeDialogTestAccess;
#endif
};

#endif
