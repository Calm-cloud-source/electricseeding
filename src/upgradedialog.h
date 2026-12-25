#ifndef UPGRADEDIALOG_H
#define UPGRADEDIALOG_H

#include <QByteArray>
#include <QDialog>
#include <QFile>
#include <QLocalSocket>
#include <QNetworkAccessManager>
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

signals:
    void installStarted();
    void automaticCheckFinished(const QString &availableVersion, bool error);

private:
    void chooseFile();
    void checkForUpdates();
    void downloadPackage();
    void downloadCustomPackage();
    void startPackageDownload(const QUrl &url, const QUrl &signatureUrl, const QString &assetName);
    void clearAvailableUpdate();
    void startReleaseLookup();
    void readReleaseMetadata();
    void finishReleaseLookup();
    void finishReleaseCheck(const QString &message, bool error = false);
    void startDownload(const QUrl &url, const QString &path, bool signature);
    void readDownload();
    void finishDownload();
    void beginInstall();
    void handleServiceReply();
    void showStatus(const QString &message, bool error = false);
    void setBusy(bool busy);
    void loadLastStatus();

    std::function<bool()> m_isMachineWorking;
    QNetworkAccessManager m_ownedNetwork;
    QNetworkAccessManager *m_network;
    QNetworkReply *m_reply = nullptr;
    QFile m_downloadFile;
    QTemporaryDir m_tempDirectory;
    QUrl m_signatureUrl;
    QUrl m_availablePackageUrl;
    QUrl m_availableSignatureUrl;
    QByteArray m_releaseMetadata;
    QString m_assetName;
    QString m_availableAssetName;
    QString m_availableVersion;
    QString m_installedVersion;
    bool m_automaticCheck = false;
    bool m_downloadingSignature = false;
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
    QPushButton *m_addressButton = nullptr;
    QPushButton *m_installButton = nullptr;
    bool m_busy = false;
};

#endif
