// 说明：检查升级查询、下载、选择文件和安装界面的行为。
#include "../../src/upgradedialog.h"
#include "../../src/updatenotifier.h"
#include "../../src/controllerotasession.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPixmap>
#include <QProgressBar>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTimer>
#include <QTemporaryDir>
#include <QWindow>
#include <cstring>
#include <iostream>

struct UpgradeDialogTestAccess
{
    static qint64 bytes(const UpgradeDialog &dialog) { return dialog.m_downloadedBytes; }
    static bool signature(const UpgradeDialog &dialog) { return dialog.m_downloadingSignature; }
    static QString path(const UpgradeDialog &dialog) { return dialog.m_currentDownloadPath; }
    static QString selected(const UpgradeDialog &dialog) { return dialog.m_packagePath; }
    static void selectPackage(UpgradeDialog &dialog) { dialog.m_packagePath = QStringLiteral("test.deb"); }
};

namespace {
const QString apiUrl = "https://api.github.com/repos/Calm-cloud-source/electricseeding/releases/latest";
const QString baseUrl = "https://github.com/Calm-cloud-source/electricseeding/releases/download/test/";

class FakeReply : public QNetworkReply
{
public:
    FakeReply(const QNetworkRequest &request, const QByteArray &data, NetworkError failure, QObject *parent,
              bool json = false, int delayMs = 0)
        : QNetworkReply(parent), m_data(data), m_failure(failure)
    {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 200);
        setRawHeader("Content-Type", json ? "application/json" : "application/octet-stream");
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(delayMs, this, [this] {
            if (isFinished()) return;
            emit metaDataChanged();
            if (isFinished()) return;
            if (m_failure != NoError) setError(m_failure, "mock network error");
            if (!m_data.isEmpty()) {
                emit downloadProgress(m_data.size(), m_data.size());
                emit readyRead();
            }
            if (isFinished()) return;
            setFinished(true);
            emit finished();
        });
    }

    void abort() override
    {
        if (isFinished()) return;
        setError(QNetworkReply::OperationCanceledError, "mock canceled");
        setFinished(true);
        emit finished();
    }

    qint64 bytesAvailable() const override
    {
        return m_data.size() - m_position + QNetworkReply::bytesAvailable();
    }

protected:
    qint64 readData(char *buffer, qint64 maxSize) override
    {
        const qint64 size = qMin(maxSize, static_cast<qint64>(m_data.size() - m_position));
        if (size <= 0) return -1;
        std::memcpy(buffer, m_data.constData() + m_position, static_cast<size_t>(size));
        m_position += size;
        return size;
    }

private:
    QByteArray m_data;
    qint64 m_position = 0;
    NetworkError m_failure;
};

class FakeNetwork : public QNetworkAccessManager
{
public:
    QHash<QString, QByteArray> responses;
    QHash<QString, int> transientFailures;
    QHash<QString, QNetworkReply::NetworkError> permanentFailures;
    QSet<QString> jsonResponses;
    QList<QNetworkRequest> requests;
    QPointer<QNetworkReply> lastReply;
    int responseDelayMs = 0;

protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *) override
    {
        requests.append(request);
        const QString url = request.url().toString();
        if (transientFailures.value(url) > 0) {
            --transientFailures[url];
            lastReply = new FakeReply(request, "partial", QNetworkReply::TimeoutError, this, false, responseDelayMs);
            return lastReply;
        }
        const auto error = permanentFailures.contains(url) ? permanentFailures.value(url) :
            (responses.contains(url) ? QNetworkReply::NoError : QNetworkReply::ContentNotFoundError);
        lastReply = new FakeReply(request, responses.value(url), error, this, jsonResponses.contains(url),
                                  responseDelayMs);
        return lastReply;
    }
};

QByteArray release(const QStringList &assetNames, bool insecure = false, const QString &tag = QString())
{
    QJsonArray assets;
    for (const QString &name : assetNames) {
        QJsonObject asset;
        asset.insert("name", name);
        asset.insert("state", "uploaded");
        asset.insert("browser_download_url", (insecure ? "http://example.com/" : baseUrl) + name);
        assets.append(asset);
    }
    QJsonObject object;
    object.insert("assets", assets);
    if (!tag.isEmpty()) object.insert("tag_name", tag);
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

void addAssets(FakeNetwork &network, const QStringList &names)
{
    network.responses.insert(apiUrl, release(names));
    for (const QString &name : names) network.responses.insert(baseUrl + name, "test content");
}

void addApiAssets(FakeNetwork &network, const QString &name, const QString &packageApi,
                  const QString &signatureApi)
{
    addAssets(network, {name, name + ".sig"});
    QJsonObject root = QJsonDocument::fromJson(network.responses.value(apiUrl)).object();
    QJsonArray assets = root.value("assets").toArray();
    for (int i = 0; i < assets.size(); ++i) {
        QJsonObject asset = assets.at(i).toObject();
        asset.insert("url", asset.value("name").toString().endsWith(".sig") ? signatureApi : packageApi);
        assets.replace(i, asset);
    }
    root.insert("assets", assets);
    network.responses[apiUrl] = QJsonDocument(root).toJson(QJsonDocument::Compact);
    network.responses.insert(packageApi, "api-package");
    network.responses.insert(signatureApi, "api-signature");
}

bool waitForCompletion(QPushButton *button, int timeoutMs = 3000)
{
    QElapsedTimer timer;
    timer.start();
    while (!button->isEnabled() && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    return button->isEnabled();
}

bool runCase(const char *name, FakeNetwork &network, const QString &statusText,
             const QStringList &expectedRequests, bool installEnabled,
             const QString &customUrl = QString(), const QString &expectedLabel = QString(),
             int timeoutMs = 3000)
{
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    QPushButton *download = dialog.findChild<QPushButton *>("downloadUpdateButton");
    QPushButton *customDownload = dialog.findChild<QPushButton *>("downloadCustomUpdateButton");
    QPushButton *addressToggle = dialog.findChild<QPushButton *>("changeUpdateUrlButton");
    QPushButton *install = dialog.findChild<QPushButton *>("installButton");
    QLabel *status = dialog.findChild<QLabel *>("updateStatusLabel");
    QLabel *label = dialog.findChild<QLabel *>("selectedUpdateLabel");
    QLineEdit *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    if (!check || !download || !customDownload || !addressToggle || !install || !status || !label || !address)
        return false;
    bool ok = download->isHidden() && !download->isEnabled() && customDownload->isHidden();
    if (!customUrl.isEmpty()) {
        addressToggle->click();
        address->setText(customUrl);
        ok = ok && !customDownload->isHidden() && customDownload->isEnabled();
        customDownload->click();
        ok = waitForCompletion(check, timeoutMs) && ok;
    } else {
        download->click();
        ok = ok && network.requests.isEmpty();
        check->click();
        ok = waitForCompletion(check) && ok;
        if (status->text().contains("发现新版本")) {
            ok = ok && !download->isHidden() && download->isEnabled();
            download->click();
            ok = waitForCompletion(check, timeoutMs) && ok;
        } else {
            ok = ok && download->isHidden() && !download->isEnabled();
        }
    }
    QStringList actualRequests;
    for (const QNetworkRequest &request : network.requests) actualRequests.append(request.url().toString());
    ok = ok && status->text().contains(statusText) && install->isEnabled() == installEnabled &&
         actualRequests == expectedRequests && (expectedLabel.isEmpty() || label->text().contains(expectedLabel));
    if (!customUrl.isEmpty()) {
        ok = ok && !network.requests.isEmpty() && network.requests.first().url().toString() != apiUrl;
    } else if (!network.requests.isEmpty()) {
        ok = ok && network.requests.first().rawHeader("User-Agent") == "electricseeding-updater" &&
             network.requests.first().rawHeader("Accept") == "application/vnd.github+json";
    }
    if (!ok) {
        std::cerr << name << " failed; status=" << status->text().toStdString()
                  << "; requests=" << actualRequests.join(", ").toStdString() << std::endl;
    }
    return ok;
}

bool runCheckCase(const char *name, FakeNetwork &network, const QString &installedVersion,
                  const QString &statusText, const QStringList &expectedRequests,
                  const QString &customUrl = QString())
{
    UpgradeDialog dialog([] { return false; }, nullptr, &network, installedVersion);
    QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    QPushButton *download = dialog.findChild<QPushButton *>("downloadUpdateButton");
    QPushButton *install = dialog.findChild<QPushButton *>("installButton");
    QLabel *status = dialog.findChild<QLabel *>("updateStatusLabel");
    QLineEdit *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    if (!check || !download || !install || !status || !address) return false;
    const bool initiallyHidden = download->isHidden() && !download->isEnabled();
    if (!customUrl.isEmpty()) address->setText(customUrl);
    check->click();
    const bool completed = waitForCompletion(check);
    QStringList actualRequests;
    for (const QNetworkRequest &request : network.requests) actualRequests.append(request.url().toString());
    const bool newVersion = statusText.startsWith("发现新版本");
    const bool correctDownloadState = newVersion ? (!download->isHidden() && download->isEnabled())
                                                 : (download->isHidden() && !download->isEnabled());
    const bool ok = initiallyHidden && completed && correctDownloadState && !install->isEnabled() &&
                    status->text().contains(statusText) && actualRequests == expectedRequests;
    if (!ok) {
        std::cerr << name << " failed; status=" << status->text().toStdString()
                  << "; requests=" << actualRequests.join(", ").toStdString() << std::endl;
    }
    return ok;
}

bool runPreserveSelectionCase(const QString &versioned)
{
    FakeNetwork network;
    addAssets(network, {versioned, versioned + ".sig"});
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    QPushButton *download = dialog.findChild<QPushButton *>("downloadUpdateButton");
    QPushButton *install = dialog.findChild<QPushButton *>("installButton");
    QLabel *status = dialog.findChild<QLabel *>("updateStatusLabel");
    QLabel *label = dialog.findChild<QLabel *>("selectedUpdateLabel");
    if (!check || !download || !install || !status || !label) return false;
    check->click();
    if (!waitForCompletion(check) || download->isHidden()) return false;
    download->click();
    if (!waitForCompletion(check) || !install->isEnabled() || !download->isHidden()) return false;
    const QString previousLabel = label->text();
    check->click();
    const bool ok = waitForCompletion(check) && install->isEnabled() && label->text() == previousLabel &&
                    status->text().contains("发现新版本");
    if (!ok) std::cerr << "check preserves selected package failed" << std::endl;
    return ok;
}

bool chooseLocalFile(QPushButton *button, const QString &path)
{
    bool foundDialog = false;
    QTimer::singleShot(0, [path, &foundDialog] {
        QFileDialog *chooser = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (!chooser) return;
        foundDialog = true;
        if (path.isEmpty()) {
            chooser->reject();
        } else {
            chooser->selectFile(path);
            QMetaObject::invokeMethod(chooser, "accept", Qt::QueuedConnection);
        }
    });
    button->click();
    return foundDialog;
}

bool runLocalSelectionDuringCheck(const QString &versioned, bool automatic, bool comparing, bool cancelFile)
{
    QTemporaryDir directory;
    if (!directory.isValid()) return false;
    const QString package = directory.filePath("local-update.deb");
    QFile packageFile(package);
    QFile signatureFile(package + ".sig");
    if (!packageFile.open(QIODevice::WriteOnly) || !signatureFile.open(QIODevice::WriteOnly)) return false;
    packageFile.write("package");
    signatureFile.write("signature");
    packageFile.close();
    signatureFile.close();

    FakeNetwork network;
    addAssets(network, {versioned, versioned + ".sig"});
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    QPushButton *choose = dialog.findChild<QPushButton *>("selectUpdateButton");
    QPushButton *install = dialog.findChild<QPushButton *>("installButton");
    QLabel *status = dialog.findChild<QLabel *>("updateStatusLabel");
    QLabel *label = dialog.findChild<QLabel *>("selectedUpdateLabel");
    QProgressBar *progress = dialog.findChild<QProgressBar *>();
    if (!check || !choose || !install || !status || !label || !progress) return false;
    int autoCompletions = 0;
    bool autoReportedRetry = false;
    QObject::connect(&dialog, &UpgradeDialog::automaticCheckFinished,
                     [&](const QString &version, bool error) {
        ++autoCompletions;
        autoReportedRetry = version.isEmpty() && error;
    });
    if (automatic) {
        if (!dialog.startAutomaticCheck()) return false;
    } else {
        check->click();
    }
    if (!choose->isEnabled() || check->isEnabled() || progress->maximum() != 0) return false;

    bool chooserOpened = false;
    bool selectionDone = false;
    bool sawComparison = false;
    auto select = [&] {
        sawComparison = !dialog.findChildren<QProcess *>().isEmpty();
        chooserOpened = chooseLocalFile(choose, cancelFile ? QString() : package);
        selectionDone = true;
    };
    if (comparing) {
        if (!network.lastReply) return false;
        QObject::connect(network.lastReply, &QNetworkReply::finished, &dialog, select);
        QElapsedTimer deadline;
        deadline.start();
        while (!selectionDone && deadline.elapsed() < 3000) {
            QCoreApplication::processEvents();
            QThread::msleep(5);
        }
    } else {
        select();
    }
    QCoreApplication::processEvents();
    const bool cooldownStarted = !choose->isEnabled();
    const bool choiceRecovered = waitForCompletion(choose);
    bool ok = selectionDone && chooserOpened && (!comparing || sawComparison) &&
              check->isEnabled() && cooldownStarted && choiceRecovered && progress->maximum() == 100 &&
              autoCompletions == (automatic ? 1 : 0) && (!automatic || autoReportedRetry);
    if (cancelFile) {
        ok = ok && !install->isEnabled() && status->text().contains("已暂停检查更新");
    } else {
        ok = ok && install->isEnabled() && label->text() == "local-update.deb" &&
             status->text().contains("已选择安装包和签名");
    }
    // A later manual retry must work and must not discard the selected package.
    check->click();
    ok = ok && waitForCompletion(check) && status->text().contains("发现新版本") &&
         install->isEnabled() == !cancelFile && network.requests.size() == 2;
    if (!ok) std::cerr << "local selection during " << (comparing ? "version comparison" : "network check")
                       << " failed: " << status->text().toStdString() << std::endl;
    return ok;
}

bool runLocalSelectionEnabledDuringDownload()
{
    FakeNetwork network;
    const QString custom = "https://example.com/update.deb";
    network.responses.insert(custom + ".sig", "signature");
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    auto *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    auto *download = dialog.findChild<QPushButton *>("downloadCustomUpdateButton");
    auto *choose = dialog.findChild<QPushButton *>("selectUpdateButton");
    if (!address || !download || !choose) return false;
    address->setText(custom);
    download->click();
    const bool ok = choose->isEnabled() && network.requests.size() == 1;
    if (!ok) std::cerr << "local selection should be available during a package download" << std::endl;
    return ok;
}

bool runRepeatedLocalSelection()
{
    FakeNetwork network;
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    auto *choose = dialog.findChild<QPushButton *>("selectUpdateButton");
    if (!choose) return false;
    bool opened = false;
    bool disabledDuringDialog = false;
    bool stayedOnFirstDialog = false;
    bool autoCheckDeferred = false;
    bool unexpectedDialog = false;

    QTimer::singleShot(0, &dialog, [&] {
        QPointer<QFileDialog> first = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (!first) return;
        opened = true;
        disabledDuringDialog = !choose->isEnabled();
        autoCheckDeferred = !dialog.startAutomaticCheck() && network.requests.isEmpty();
        // Reject an unexpected nested chooser so a regression cannot hang the test.
        QTimer::singleShot(50, &dialog, [&, first] {
            auto *active = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
            if (active && active != first) {
                unexpectedDialog = true;
                active->reject();
            }
        });
        choose->click();
        const bool invoked = QMetaObject::invokeMethod(choose, "clicked", Qt::DirectConnection,
                                                       Q_ARG(bool, false));
        stayedOnFirstDialog = invoked && first && QApplication::activeModalWidget() == first;
        if (first) first->reject();
    });
    choose->click();
    const bool disabledAfterClose = !choose->isEnabled();
    QTimer::singleShot(20, &dialog, [&] {
        auto *active = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
        if (active) {
            unexpectedDialog = true;
            active->reject();
        }
    });
    const bool invokedAfterClose = QMetaObject::invokeMethod(choose, "clicked", Qt::DirectConnection,
                                                              Q_ARG(bool, false));
    const bool recovered = waitForCompletion(choose);
    const bool reopened = chooseLocalFile(choose, QString());
    const bool ok = opened && disabledDuringDialog && stayedOnFirstDialog && autoCheckDeferred &&
                    disabledAfterClose && invokedAfterClose && !unexpectedDialog && recovered && reopened;
    if (!ok) std::cerr << "repeated local selection guard failed" << std::endl;
    return ok;
}

bool runLocalSelectionMissingSignature()
{
    QTemporaryDir directory;
    if (!directory.isValid()) return false;
    const QString package = directory.filePath("unsigned.deb");
    QFile file(package);
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.write("package");
    file.close();
    FakeNetwork network;
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    auto *choose = dialog.findChild<QPushButton *>("selectUpdateButton");
    auto *install = dialog.findChild<QPushButton *>("installButton");
    auto *status = dialog.findChild<QLabel *>("updateStatusLabel");
    if (!choose || !install || !status) return false;
    const bool opened = chooseLocalFile(choose, package);
    const bool cooldownStarted = !choose->isEnabled();
    const bool recovered = waitForCompletion(choose);
    const bool ok = opened && cooldownStarted && recovered && !install->isEnabled() &&
                    status->text().contains("找不到同目录下的签名文件");
    if (!ok) std::cerr << "local selection missing signature failed" << std::endl;
    return ok;
}

bool runLocalSelectionCooldownDuringDownload()
{
    FakeNetwork network;
    network.responseDelayMs = 1500;
    const QString custom = "https://example.com/update.deb";
    network.responses.insert(custom + ".sig", "signature");
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    auto *choose = dialog.findChild<QPushButton *>("selectUpdateButton");
    auto *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    auto *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    auto *download = dialog.findChild<QPushButton *>("downloadCustomUpdateButton");
    if (!choose || !check || !address || !download) return false;
    if (!chooseLocalFile(choose, QString())) return false;
    address->setText(custom);
    download->click();
    QElapsedTimer elapsed;
    elapsed.start();
    while (elapsed.elapsed() < 650) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    const bool ok = choose->isEnabled() && !check->isEnabled() && network.requests.size() == 1;
    if (!ok) std::cerr << "local selection must recover after the cooldown during a download" << std::endl;
    return ok;
}

bool runRepeatedCheckCase(const QString &versioned)
{
    FakeNetwork network;
    addAssets(network, {versioned, versioned + ".sig"});
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    QPushButton *download = dialog.findChild<QPushButton *>("downloadUpdateButton");
    QLineEdit *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    QLabel *status = dialog.findChild<QLabel *>("updateStatusLabel");
    if (!check || !download || !address || !status) return false;

    check->click();
    bool ok = waitForCompletion(check) && !download->isHidden() && download->isEnabled();

    const QString same = "electricseeding_1.0.4-14_arm64.deb";
    addAssets(network, {same, same + ".sig"});
    check->click();
    ok = download->isHidden() && !download->isEnabled() && ok;
    ok = waitForCompletion(check) && status->text().contains("当前已是最新版本") &&
         download->isHidden() && !download->isEnabled() && ok;

    addAssets(network, {versioned, versioned + ".sig"});
    check->click();
    ok = waitForCompletion(check) && !download->isHidden() && download->isEnabled() && ok;
    network.responses.remove(apiUrl);
    check->click();
    ok = download->isHidden() && !download->isEnabled() && ok;
    ok = waitForCompletion(check) && status->text().contains("查询最新版本失败") &&
         download->isHidden() && !download->isEnabled() && ok;

    addAssets(network, {versioned, versioned + ".sig"});
    check->click();
    ok = waitForCompletion(check) && !download->isHidden() && download->isEnabled() && ok;
    address->setText("https://example.com/update.deb");
    ok = download->isHidden() && !download->isEnabled() && ok;
    download->click();
    ok = network.requests.size() == 5 && ok;
    if (!ok) std::cerr << "repeated check did not clear stale download state" << std::endl;
    return ok;
}

bool runCheckedAssetCase(const QString &versioned)
{
    FakeNetwork network;
    addAssets(network, {versioned, versioned + ".sig"});
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    QPushButton *download = dialog.findChild<QPushButton *>("downloadUpdateButton");
    if (!check || !download) return false;
    check->click();
    if (!waitForCompletion(check) || download->isHidden()) return false;

    const QString newer = "electricseeding_1.0.4-16_arm64.deb";
    addAssets(network, {newer, newer + ".sig"});
    download->click();
    if (!waitForCompletion(check)) return false;
    QStringList requests;
    for (const QNetworkRequest &request : network.requests) requests.append(request.url().toString());
    const bool ok = requests == QStringList({apiUrl, baseUrl + versioned + ".sig", baseUrl + versioned}) &&
                    download->isHidden() && !download->isEnabled();
    if (!ok) std::cerr << "download did not use the checked release" << std::endl;
    return ok;
}

bool runProgressCompletionCase(const QString &versioned)
{
    FakeNetwork network;
    addAssets(network, {versioned, versioned + ".sig"});
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
    auto *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    auto *download = dialog.findChild<QPushButton *>("downloadUpdateButton");
    auto *install = dialog.findChild<QPushButton *>("installButton");
    auto *bar = dialog.findChild<QProgressBar *>();
    auto *label = dialog.findChild<QLabel *>("selectedUpdateLabel");
    if (!check || !download || !install || !bar || !label) return false;
    bool saw99 = false, prematurelyComplete = false;
    QObject::connect(bar, &QProgressBar::valueChanged, [&](int value) {
        if (value == 99 && !install->isEnabled()) saw99 = true;
        if (value == 100 && !label->text().contains("已下载")) prematurelyComplete = true;
    });
    check->click();
    if (!waitForCompletion(check) || download->isHidden()) return false;
    download->click();
    const bool ok = waitForCompletion(check) && saw99 && !prematurelyComplete &&
                    bar->value() == 100 && install->isEnabled();
    if (!ok) std::cerr << "download progress completed before both files" << std::endl;
    return ok;
}

bool waitUntil(const std::function<bool()> &condition, int timeoutMs = 3000)
{
    QElapsedTimer timer;
    timer.start();
    while (!condition() && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents();
        QThread::msleep(5);
    }
    return condition();
}

class DownloadServer
{
public:
    enum Behavior { Range, IgnoreRange, NoEtag, BadRange, RangeNotSatisfiable };
    explicit DownloadServer(Behavior value = Range, int stallCount = 1)
        : behavior(value), stalledRequests(stallCount), payload(65536, '\0')
    {
        for (int i = 0; i < payload.size(); ++i) payload[i] = char(i % 251);
        listening = server.listen(QHostAddress::LocalHost, 0);
        QObject::connect(&server, &QTcpServer::newConnection, [&] {
            while (QTcpSocket *peer = server.nextPendingConnection()) {
                QObject::connect(peer, &QTcpSocket::readyRead, peer, [this, peer] {
                    if (peer->property("handled").toBool()) return;
                    QByteArray request = peer->property("request").toByteArray() + peer->readAll();
                    peer->setProperty("request", request);
                    if (!request.contains("\r\n\r\n")) return;
                    peer->setProperty("handled", true);
                    if (request.startsWith("GET /update.deb.sig ")) {
                        peer->write("HTTP/1.1 200 OK\r\nContent-Length: 9\r\nConnection: close\r\n\r\nsignature");
                        peer->disconnectFromHost();
                        return;
                    }
                    if (!request.startsWith("GET /update.deb ")) return;
                    requests.append(request);
                    const QByteArray lower = request.toLower();
                    const QRegularExpression re("\\r\\nrange: bytes=([0-9]+)-\\r\\n");
                    const auto match = re.match(QString::fromLatin1(lower));
                    const int offset = match.hasMatch() ? match.captured(1).toInt() : 0;
                    if (behavior == RangeNotSatisfiable && requests.size() == 2) {
                        peer->write("HTTP/1.1 416 Range Not Satisfiable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                        peer->disconnectFromHost();
                        return;
                    }
                    const bool partial = offset > 0 && behavior != IgnoreRange;
                    const int from = partial ? offset : 0;
                    QByteArray header = partial ? "HTTP/1.1 206 Partial Content\r\n" : "HTTP/1.1 200 OK\r\n";
                    header += "Content-Length: " + QByteArray::number(payload.size() - from) + "\r\n";
                    if (behavior != NoEtag) header += "ETag: \"test-version\"\r\n";
                    if (partial) {
                        const int reportedFrom = behavior == BadRange ? 0 : from;
                        header += "Content-Range: bytes " + QByteArray::number(reportedFrom) + '-' +
                                  QByteArray::number(payload.size() - 1) + '/' +
                                  QByteArray::number(payload.size()) + "\r\n";
                    }
                    header += "Connection: close\r\n\r\n";
                    peer->write(header);
                    if (requests.size() <= stalledRequests) {
                        peer->write(payload.mid(from, 4096));
                        peer->flush();
                    } else {
                        peer->write(payload.mid(from));
                        peer->disconnectFromHost();
                    }
                });
                QObject::connect(peer, &QTcpSocket::disconnected, peer, &QObject::deleteLater);
            }
        });
    }
    QString url() const { return QString("http://127.0.0.1:%1/update.deb").arg(server.serverPort()); }
    QTcpServer server;
    Behavior behavior;
    int stalledRequests;
    QByteArray payload;
    QList<QByteArray> requests;
    bool listening = false;
};

bool startSlowDownload(UpgradeDialog &dialog, DownloadServer &server)
{
    auto *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    auto *download = dialog.findChild<QPushButton *>("downloadCustomUpdateButton");
    if (!server.listening || !address || !download) return false;
    address->setText(server.url());
    download->click();
    return waitUntil([&] { return !UpgradeDialogTestAccess::signature(dialog) &&
                                  UpgradeDialogTestAccess::bytes(dialog) >= 4096; });
}

bool runPauseResumeHttp(DownloadServer::Behavior behavior)
{
    DownloadServer server(behavior);
    UpgradeDialog dialog([] { return false; }, nullptr, nullptr, "1.0.4-29");
    auto *pause = dialog.findChild<QPushButton *>("pauseDownloadButton");
    auto *stop = dialog.findChild<QPushButton *>("stopDownloadButton");
    auto *choose = dialog.findChild<QPushButton *>("selectUpdateButton");
    auto *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    auto *install = dialog.findChild<QPushButton *>("installButton");
    auto *status = dialog.findChild<QLabel *>("updateStatusLabel");
    if (!pause || !stop || !choose || !check || !install || !status || !startSlowDownload(dialog, server)) return false;
    dialog.show();
    QCoreApplication::processEvents();
    const QRect pauseRect(pause->mapTo(&dialog, QPoint()), pause->size());
    const QRect stopRect(stop->mapTo(&dialog, QPoint()), stop->size());
    const QRect installRect(install->mapTo(&dialog, QPoint()), install->size());
    const bool buttonsFit = dialog.rect().contains(pauseRect) && dialog.rect().contains(stopRect) &&
                            dialog.rect().contains(installRect) && !pauseRect.intersects(stopRect) &&
                            !stopRect.intersects(installRect);
    const QString partialPath = UpgradeDialogTestAccess::path(dialog);
    pause->click();
    QFile partial(partialPath);
    const bool partialOk = partial.open(QIODevice::ReadOnly) && partial.readAll() == server.payload.left(4096);
    partial.close();
    bool ok = buttonsFit && partialOk && pause->text() == "继续下载" && !pause->isHidden() && !stop->isHidden() &&
              choose->isEnabled() && !install->isEnabled() && !check->isEnabled();
    pause->click();
    ok = ok && waitUntil([&] { return check->isEnabled(); }, 7000);
    const bool expectedError = behavior == DownloadServer::BadRange;
    ok = ok && (install->isEnabled() != expectedError);
    if (expectedError) {
        ok = ok && status->text().contains("续传信息不一致") && !QFile::exists(partialPath);
    } else {
        QFile result(UpgradeDialogTestAccess::selected(dialog));
        ok = ok && result.open(QIODevice::ReadOnly) && result.readAll() == server.payload &&
             status->text().contains("下载完成");
    }
    if (server.requests.size() < 2) ok = false;
    else {
        const QByteArray resumed = server.requests.at(1).toLower();
        if (behavior == DownloadServer::NoEtag) ok = ok && !resumed.contains("\r\nrange:");
        else ok = ok && resumed.contains("\r\nrange: bytes=4096-") &&
                        resumed.contains("\r\nif-range: \"test-version\"");
        if (behavior == DownloadServer::RangeNotSatisfiable)
            ok = ok && server.requests.size() == 3 && !server.requests.at(2).toLower().contains("\r\nrange:");
    }
    if (!ok) std::cerr << "pause/resume HTTP behavior " << behavior << " failed: "
                       << status->text().toStdString() << ", requests=" << server.requests.size() << std::endl;
    return ok;
}

bool runLocalSelectionDuringDownload()
{
    QTemporaryDir local;
    if (!local.isValid()) return false;
    const QString first = local.filePath("first.deb");
    const QString second = local.filePath("second.deb");
    const QString unsignedPath = local.filePath("unsigned.deb");
    for (const QString &path : {first, first + ".sig", second, second + ".sig", unsignedPath}) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write("local data") != 10) return false;
    }
    DownloadServer server(DownloadServer::Range, 5);
    UpgradeDialog dialog([] { return false; }, nullptr, nullptr, "1.0.4-29");
    auto *pause = dialog.findChild<QPushButton *>("pauseDownloadButton");
    auto *stop = dialog.findChild<QPushButton *>("stopDownloadButton");
    auto *choose = dialog.findChild<QPushButton *>("selectUpdateButton");
    auto *install = dialog.findChild<QPushButton *>("installButton");
    auto *status = dialog.findChild<QLabel *>("updateStatusLabel");
    if (!pause || !stop || !choose || !install || !status) return false;
    bool ok = chooseLocalFile(choose, first) && waitForCompletion(choose) && install->isEnabled();
    ok = ok && startSlowDownload(dialog, server);
    const QString partialPath = UpgradeDialogTestAccess::path(dialog);
    // Canceling a chooser opened during an active download resumes it.
    ok = ok && chooseLocalFile(choose, QString()) && waitForCompletion(choose) &&
         waitUntil([&] { return server.requests.size() >= 2 && UpgradeDialogTestAccess::bytes(dialog) >= 8192; });
    ok = ok && pause->text() == "暂停下载" && !install->isEnabled();
    // A missing signature also resumes a download that was active before the chooser.
    ok = ok && chooseLocalFile(choose, unsignedPath) && waitForCompletion(choose) &&
         waitUntil([&] { return server.requests.size() >= 3 && UpgradeDialogTestAccess::bytes(dialog) >= 12288; });
    ok = ok && pause->text() == "暂停下载" && !install->isEnabled();
    // Canceling while already paused must not resume it.
    pause->click();
    const int pausedRequests = server.requests.size();
    ok = ok && chooseLocalFile(choose, QString()) && waitForCompletion(choose) &&
         pause->text() == "继续下载" && server.requests.size() == pausedRequests;
    // Invalid local choice keeps the paused download and previous selection intact.
    ok = ok && chooseLocalFile(choose, unsignedPath) && waitForCompletion(choose) &&
         pause->text() == "继续下载" && status->text().contains("找不到同目录下的签名文件");
    ok = ok && chooseLocalFile(choose, second) && waitForCompletion(choose) && install->isEnabled() &&
         UpgradeDialogTestAccess::selected(dialog) == second && stop->isHidden() &&
         !QFile::exists(partialPath) && QFile::exists(first) && QFile::exists(first + ".sig") &&
         QFile::exists(second) && QFile::exists(second + ".sig");
    if (!ok) std::cerr << "local choice during download failed: " << status->text().toStdString() << std::endl;
    return ok;
}

bool runStopPreservesLocalFile()
{
    QTemporaryDir local;
    const QString path = local.filePath("original.deb");
    for (const QString &filePath : {path, path + ".sig"}) {
        QFile file(filePath);
        if (!file.open(QIODevice::WriteOnly) || file.write("original") != 8) return false;
    }
    DownloadServer server;
    UpgradeDialog dialog([] { return false; }, nullptr, nullptr, "1.0.4-29");
    auto *choose = dialog.findChild<QPushButton *>("selectUpdateButton");
    auto *stop = dialog.findChild<QPushButton *>("stopDownloadButton");
    auto *install = dialog.findChild<QPushButton *>("installButton");
    if (!choose || !stop || !install) return false;
    bool ok = chooseLocalFile(choose, path) && waitForCompletion(choose) && startSlowDownload(dialog, server);
    const QString partialPath = UpgradeDialogTestAccess::path(dialog);
    stop->click();
    QFile original(path);
    ok = ok && install->isEnabled() && UpgradeDialogTestAccess::selected(dialog) == path &&
         !QFile::exists(partialPath) && original.open(QIODevice::ReadOnly) && original.readAll() == "original" &&
         QFile::exists(path + ".sig");
    if (!ok) std::cerr << "stopping a download did not preserve the previous local package" << std::endl;
    return ok;
}

bool runStopAndPauseDuringRetry()
{
    FakeNetwork network;
    const QString custom = "https://example.com/update.deb";
    network.transientFailures[custom + ".sig"] = 1;
    network.responses[custom + ".sig"] = "signature";
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-29");
    auto *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    auto *download = dialog.findChild<QPushButton *>("downloadCustomUpdateButton");
    auto *pause = dialog.findChild<QPushButton *>("pauseDownloadButton");
    auto *stop = dialog.findChild<QPushButton *>("stopDownloadButton");
    auto *status = dialog.findChild<QLabel *>("updateStatusLabel");
    if (!address || !download || !pause || !stop || !status) return false;
    address->setText(custom);
    download->click();
    if (!waitUntil([&] { return status->text().contains("正在重试"); })) return false;
    pause->click();
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 1200) { QCoreApplication::processEvents(); QThread::msleep(5); }
    bool ok = network.requests.size() == 1 && pause->text() == "继续下载";
    // A new operation must not be restarted by the old delayed retry either.
    stop->click();
    network.responseDelayMs = 1800;
    download->click();
    timer.restart();
    while (timer.elapsed() < 1200) { QCoreApplication::processEvents(); QThread::msleep(5); }
    ok = ok && network.requests.size() == 2;
    stop->click();
    if (!ok) std::cerr << "paused/stopped retry revived an obsolete request" << std::endl;
    return ok;
}

bool runStoppedRetryCannotRestartNewDownload()
{
    FakeNetwork network;
    const QString custom = "https://example.com/update.deb";
    network.transientFailures[custom + ".sig"] = 1;
    network.responses[custom + ".sig"] = "signature";
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-29");
    auto *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    auto *download = dialog.findChild<QPushButton *>("downloadCustomUpdateButton");
    auto *stop = dialog.findChild<QPushButton *>("stopDownloadButton");
    auto *status = dialog.findChild<QLabel *>("updateStatusLabel");
    if (!address || !download || !stop || !status) return false;
    address->setText(custom);
    download->click();
    if (!waitUntil([&] { return status->text().contains("正在重试"); })) return false;
    stop->click();
    network.responseDelayMs = 1800;
    download->click();
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 1200) { QCoreApplication::processEvents(); QThread::msleep(5); }
    const bool ok = network.requests.size() == 2;
    stop->click();
    if (!ok) std::cerr << "an old retry interfered with a new download" << std::endl;
    return ok;
}

bool runStopPreservesPreviousDownload()
{
    FakeNetwork network;
    const QString custom = "https://example.com/update.deb";
    network.responses[custom + ".sig"] = "signature";
    network.responses[custom] = "first package";
    UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-29");
    auto *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    auto *download = dialog.findChild<QPushButton *>("downloadCustomUpdateButton");
    auto *stop = dialog.findChild<QPushButton *>("stopDownloadButton");
    auto *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    auto *install = dialog.findChild<QPushButton *>("installButton");
    if (!address || !download || !stop || !check || !install) return false;
    address->setText(custom);
    download->click();
    if (!waitForCompletion(check) || !install->isEnabled()) return false;
    const QString firstPath = UpgradeDialogTestAccess::selected(dialog);
    network.responseDelayMs = 1800;
    download->click();
    stop->click();
    QFile file(firstPath);
    const bool ok = install->isEnabled() && UpgradeDialogTestAccess::selected(dialog) == firstPath &&
                    file.open(QIODevice::ReadOnly) && file.readAll() == "first package" &&
                    QFile::exists(firstPath + ".sig");
    if (!ok) std::cerr << "stopping replaced a previously downloaded package" << std::endl;
    return ok;
}

bool runRealHttpRetryCase()
{
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) return false;
    int signatures = 0, packages = 0;
    QObject::connect(&server, &QTcpServer::newConnection, [&] {
        while (QTcpSocket *peer = server.nextPendingConnection()) {
            QObject::connect(peer, &QTcpSocket::readyRead, peer, [&, peer] {
                if (peer->property("handled").toBool()) return;
                QByteArray request = peer->property("request").toByteArray() + peer->readAll();
                peer->setProperty("request", request);
                if (!request.contains("\r\n\r\n")) return;
                peer->setProperty("handled", true);
                if (request.startsWith("GET /update.deb.sig ")) {
                    ++signatures;
                    if (signatures == 1)
                        peer->write("HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                    else
                        peer->write("HTTP/1.1 200 OK\r\nContent-Length: 9\r\nConnection: close\r\n\r\nsignature");
                } else if (request.startsWith("GET /update.deb ")) {
                    ++packages;
                    if (packages == 1)
                        peer->write("HTTP/1.1 200 OK\r\nContent-Length: 15\r\nConnection: close\r\n\r\npartial");
                    else
                        peer->write("HTTP/1.1 200 OK\r\nContent-Length: 15\r\nConnection: close\r\n\r\ncorrect-package");
                } else {
                    peer->write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
                }
                peer->disconnectFromHost();
            });
            QObject::connect(peer, &QTcpSocket::disconnected, peer, &QObject::deleteLater);
        }
    });
    UpgradeDialog dialog([] { return false; }, nullptr, nullptr, "1.0.4-14");
    auto *check = dialog.findChild<QPushButton *>("checkUpdateButton");
    auto *toggle = dialog.findChild<QPushButton *>("changeUpdateUrlButton");
    auto *address = dialog.findChild<QLineEdit *>("updateUrlEdit");
    auto *download = dialog.findChild<QPushButton *>("downloadCustomUpdateButton");
    auto *install = dialog.findChild<QPushButton *>("installButton");
    auto *status = dialog.findChild<QLabel *>("updateStatusLabel");
    if (!check || !toggle || !address || !download || !install || !status) return false;
    toggle->click();
    address->setText(QString("http://127.0.0.1:%1/update.deb").arg(server.serverPort()));
    download->click();
    const bool ok = waitForCompletion(check, 9000) && signatures == 2 && packages == 2 &&
                    install->isEnabled() && status->text().contains("下载完成");
    if (!ok) std::cerr << "real HTTP retry failed: sig=" << signatures << ", package=" << packages
                       << ", status=" << status->text().toStdString() << std::endl;
    return ok;
}

bool runAutomaticLaterCase(const QString &versioned)
{
    QWidget window;
    window.resize(1280, 800);
    QPushButton control("control", &window);
    int controlClicks = 0;
    QObject::connect(&control, &QPushButton::clicked, [&] { ++controlClicks; });
    window.show();
    FakeNetwork network;
    UpdateNotifier notifier(&window, [] { return false; }, &network, "1.0.4-14", false);
    int prompts = 0;
    QObject::connect(&notifier, &UpdateNotifier::promptShown, [&](const QString &version) {
        if (version == "1.0.4-15") ++prompts;
    });

    // Offline errors are silent and can be retried after connectivity returns.
    notifier.checkNow();
    UpgradeDialog *dialog = window.findChild<UpgradeDialog *>();
    QPushButton *check = dialog ? dialog->findChild<QPushButton *>("checkUpdateButton") : nullptr;
    if (!check || !waitForCompletion(check) || prompts != 0 || network.requests.size() != 1) return false;
    addAssets(network, {versioned, versioned + ".sig"});
    notifier.checkNow();
    if (!waitForCompletion(check)) return false;
    QDialog *prompt = window.findChild<QDialog *>("automaticUpdatePrompt");
    QPushButton *later = prompt ? prompt->findChild<QPushButton *>("updatePromptLaterButton") : nullptr;
    bool ok = prompt && prompt->isVisible() && prompt->windowModality() == Qt::NonModal && later &&
              prompts == 1 && network.requests.size() == 2;
    if (!ok) return false;
    control.click();
    ok = controlClicks == 1 && ok;
    later->click();
    QCoreApplication::processEvents();
    notifier.checkNow();
    QCoreApplication::processEvents();
    ok = prompts == 1 && network.requests.size() == 2 && ok;
    if (!ok) std::cerr << "automatic later/retry/once case failed" << std::endl;
    return ok;
}

bool runAutomaticAcceptCase(const QString &versioned)
{
    QWidget window;
    window.resize(1280, 800);
    window.show();
    FakeNetwork network;
    addAssets(network, {versioned, versioned + ".sig"});
    UpdateNotifier notifier(&window, [] { return false; }, &network, "1.0.4-14", false);
    int prompts = 0;
    QObject::connect(&notifier, &UpdateNotifier::promptShown, [&](const QString &) { ++prompts; });
    notifier.checkNow();
    UpgradeDialog *dialog = window.findChild<UpgradeDialog *>();
    QPushButton *check = dialog ? dialog->findChild<QPushButton *>("checkUpdateButton") : nullptr;
    if (!check || !waitForCompletion(check)) return false;
    QDialog *prompt = window.findChild<QDialog *>("automaticUpdatePrompt");
    QPushButton *accept = prompt ? prompt->findChild<QPushButton *>("updatePromptAcceptButton") : nullptr;
    QPushButton *install = dialog->findChild<QPushButton *>("installButton");
    QLabel *status = dialog->findChild<QLabel *>("updateStatusLabel");
    if (!accept || !install || !status || prompts != 1 || network.requests.size() != 1) return false;
    bool downloaded = false;
    bool installationStarted = false;
    QObject::connect(dialog, &UpgradeDialog::installStarted, [&] { installationStarted = true; });
    QElapsedTimer timeout;
    timeout.start();
    QTimer closeWhenReady;
    QObject::connect(&closeWhenReady, &QTimer::timeout, [&] {
        if (status->text().contains("下载完成") && install->isEnabled()) {
            downloaded = true;
            dialog->close();
        } else if (timeout.elapsed() > 5000) {
            dialog->close();
        }
    });
    closeWhenReady.start(10);
    accept->click();
    closeWhenReady.stop();
    notifier.checkNow();
    QStringList requests;
    for (const QNetworkRequest &request : network.requests) requests.append(request.url().toString());
    const bool ok = downloaded && !installationStarted && prompts == 1 &&
                    requests == QStringList({apiUrl, baseUrl + versioned + ".sig", baseUrl + versioned});
    if (!ok) std::cerr << "automatic accept/download/once case failed: "
                       << status->text().toStdString() << std::endl;
    return ok;
}

bool runAutomaticPromptWindowCase(const QString &versioned)
{
    QWidget window;
    window.resize(1280, 800);
    window.show();
    FakeNetwork network;
    addAssets(network, {versioned, versioned + ".sig"});
    UpdateNotifier notifier(&window, [] { return false; }, &network, "1.0.4-14", false);
    int prompts = 0;
    QObject::connect(&notifier, &UpdateNotifier::promptShown, [&](const QString &) { ++prompts; });
    notifier.checkNow();
    UpgradeDialog *dialog = window.findChild<UpgradeDialog *>();
    QPushButton *check = dialog ? dialog->findChild<QPushButton *>("checkUpdateButton") : nullptr;
    if (!check || !waitForCompletion(check)) return false;
    QPointer<QDialog> prompt = window.findChild<QDialog *>("automaticUpdatePrompt");
    QPushButton *close = prompt ? prompt->findChild<QPushButton *>("updatePromptCloseButton") : nullptr;
    QScreen *screen = window.windowHandle() ? window.windowHandle()->screen() : nullptr;
    if (!prompt || !close || !screen || !close->isVisible()) return false;
    bool ok = prompt->geometry().center() == screen->geometry().center();

    const QPoint startPos = prompt->pos();
    const QPoint local(15, 15);
    const QPoint global = prompt->mapToGlobal(local);
    const QPoint delta(60, 45);
    QMouseEvent press(QEvent::MouseButtonPress, local, global,
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(prompt, &press);
    QMouseEvent move(QEvent::MouseMove, local + delta, global + delta,
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(prompt, &move);
    QMouseEvent release(QEvent::MouseButtonRelease, local, global + delta,
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(prompt, &release);
    ok = prompt->pos() == startPos + delta && ok;

    close->click();
    QCoreApplication::processEvents();
    notifier.checkNow();
    QCoreApplication::processEvents();
    ok = (!prompt || !prompt->isVisible()) && prompts == 1 && network.requests.size() == 1 && ok;
    if (!ok) std::cerr << "automatic prompt center/drag/close case failed" << std::endl;
    return ok;
}

bool runAutomaticNoUpdateCase(const QString &versioned)
{
    QWidget window;
    window.resize(1280, 800);
    window.show();
    FakeNetwork network;
    addAssets(network, {versioned, versioned + ".sig"});
    UpdateNotifier notifier(&window, [] { return false; }, &network, "1.0.4-15", false);
    int prompts = 0;
    QObject::connect(&notifier, &UpdateNotifier::promptShown, [&](const QString &) { ++prompts; });
    notifier.checkNow();
    UpgradeDialog *dialog = window.findChild<UpgradeDialog *>();
    QPushButton *check = dialog ? dialog->findChild<QPushButton *>("checkUpdateButton") : nullptr;
    const bool ok = check && waitForCompletion(check) && prompts == 0 && network.requests.size() == 1 &&
                    !window.findChild<QDialog *>("automaticUpdatePrompt");
    if (!ok) std::cerr << "automatic current-version case failed" << std::endl;
    return ok;
}

bool runAutomaticStartupAndLaterReleaseCase(const QString &versioned)
{
    QWidget window;
    window.resize(1280, 800);
    window.show();
    FakeNetwork network;
    const QString current = "electricseeding_1.0.4-14_arm64.deb";
    addAssets(network, {current, current + ".sig"});
    UpdateNotifier notifier(&window, [] { return false; }, &network, "1.0.4-14", true);
    int prompts = 0;
    QObject::connect(&notifier, &UpdateNotifier::promptShown, [&](const QString &) { ++prompts; });
    QElapsedTimer timeout;
    timeout.start();
    while (network.requests.isEmpty() && timeout.elapsed() < 12000) {
        QCoreApplication::processEvents();
        QThread::msleep(10);
    }
    UpgradeDialog *dialog = window.findChild<UpgradeDialog *>();
    QPushButton *check = dialog ? dialog->findChild<QPushButton *>("checkUpdateButton") : nullptr;
    if (!check || !waitForCompletion(check) || prompts != 0 || network.requests.size() != 1) {
        std::cerr << "automatic startup case failed" << std::endl;
        return false;
    }
    // A newer release published while the APP remains open can still be detected.
    addAssets(network, {versioned, versioned + ".sig"});
    notifier.checkNow();
    const bool ok = waitForCompletion(check) && prompts == 1 && network.requests.size() == 2;
    if (!ok) std::cerr << "later release case failed" << std::endl;
    return ok;
}
}

int main(int argc, char **argv)
{
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    if (app.arguments().contains("--preview-auto")) {
        QFontDatabase::addApplicationFont("resources/fonts/MiSans-Regular.ttf");
        QFontDatabase::addApplicationFont("resources/fonts/MiSans-Demibold.ttf");
        QWidget window;
        window.resize(1280, 800);
        window.show();
        FakeNetwork network;
        const QString asset = "electricseeding_1.0.4-20_arm64.deb";
        addAssets(network, {asset, asset + ".sig"});
        UpdateNotifier notifier(&window, [] { return false; }, &network, "1.0.4-19", false);
        notifier.checkNow();
        UpgradeDialog *dialog = window.findChild<UpgradeDialog *>();
        QPushButton *check = dialog ? dialog->findChild<QPushButton *>("checkUpdateButton") : nullptr;
        if (!check || !waitForCompletion(check)) return 1;
        QDialog *prompt = window.findChild<QDialog *>("automaticUpdatePrompt");
        QPushButton *later = prompt ? prompt->findChild<QPushButton *>("updatePromptLaterButton") : nullptr;
        QPushButton *accept = prompt ? prompt->findChild<QPushButton *>("updatePromptAcceptButton") : nullptr;
        if (!prompt || !later || !accept || later->geometry().intersects(accept->geometry()) ||
            !prompt->rect().contains(later->geometry()) || !prompt->rect().contains(accept->geometry())) return 1;
        return prompt->grab().save("/tmp/electricseeding-1.0.4-19-update-prompt.png") ? 0 : 1;
    }
    if (app.arguments().contains("--preview")) {
        QFontDatabase::addApplicationFont("resources/fonts/MiSans-Regular.ttf");
        QFontDatabase::addApplicationFont("resources/fonts/MiSans-Demibold.ttf");
        FakeNetwork network;
        const QString asset = "electricseeding_1.0.4-15_arm64.deb";
        addAssets(network, {asset, asset + ".sig"});
        UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-14");
        dialog.show();
        QCoreApplication::processEvents();
        QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
        QPushButton *download = dialog.findChild<QPushButton *>("downloadUpdateButton");
        QPushButton *address = dialog.findChild<QPushButton *>("changeUpdateUrlButton");
        check->click();
        if (!waitForCompletion(check)) return 1;
        const QRect checkRect(check->mapTo(&dialog, QPoint()), check->size());
        const QRect downloadRect(download->mapTo(&dialog, QPoint()), download->size());
        const QRect addressRect(address->mapTo(&dialog, QPoint()), address->size());
        if (checkRect.intersects(downloadRect) || downloadRect.intersects(addressRect) ||
            !dialog.rect().contains(checkRect) || !dialog.rect().contains(addressRect)) return 1;
        return dialog.grab().save("/tmp/electricseeding-1.0.4-16-update.png") ? 0 : 1;
    }
    if (app.arguments().contains("--live-check")) {
        const QString installed = app.arguments().size() > 2 ? app.arguments().at(2) : "1.0.4-14";
        UpgradeDialog dialog([] { return false; }, nullptr, nullptr, installed);
        QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
        QLabel *status = dialog.findChild<QLabel *>("updateStatusLabel");
        check->click();
        const bool completed = waitForCompletion(check, 70000);
        std::cout << status->text().toStdString() << std::endl;
        return completed && (status->text().startsWith("发现新版本") ||
                             status->text().startsWith("当前已是最新版本")) ? 0 : 1;
    }
    if (app.arguments().contains("--live")) {
        UpgradeDialog dialog([] { return false; }, nullptr, nullptr, "1.0.4-14");
        QPushButton *check = dialog.findChild<QPushButton *>("checkUpdateButton");
        QPushButton *download = dialog.findChild<QPushButton *>("downloadUpdateButton");
        QPushButton *install = dialog.findChild<QPushButton *>("installButton");
        QLabel *status = dialog.findChild<QLabel *>("updateStatusLabel");
        QLabel *label = dialog.findChild<QLabel *>("selectedUpdateLabel");
        check->click();
        if (!waitForCompletion(check, 70000) || download->isHidden()) return 1;
        download->click();
        const bool ok = waitForCompletion(check, 90000) && install->isEnabled();
        std::cout << status->text().toStdString() << " " << label->text().toStdString() << std::endl;
        return ok ? 0 : 1;
    }
    const QString versioned = "electricseeding_1.0.4-15_arm64.deb";
    const QString legacy = "electricseeding_latest_arm64.deb";
    const QString packageApi = "https://api.github.com/repos/Calm-cloud-source/electricseeding/releases/assets/100";
    const QString signatureApi = "https://api.github.com/repos/Calm-cloud-source/electricseeding/releases/assets/101";
    bool ok = true;
    {
        FakeNetwork network;
        ControllerOtaSession session([](quint32, const QByteArray &, ControllerOtaSession::Completion) { return true; });
        UpgradeDialog dialog([] { return false; }, nullptr, &network, "1.0.4-40");
        dialog.setControllerUpgradeContext(&session, [] { return QString(); });
        dialog.show();
        QCoreApplication::processEvents();
        QString error;
        const bool started = session.start(ControllerOtaProtocol::MainController, "x", "v1", &error);
        QDialog *base = &dialog;
        base->accept();
        base->done(QDialog::Accepted);
        base->reject();
        const bool blocked = dialog.isVisible() && !dialog.close() && dialog.isVisible();
        UpgradeDialogTestAccess::selectPackage(dialog);
        QPushButton *install = dialog.findChild<QPushButton *>("installButton");
        install->setEnabled(true);
        install->click();
        QLabel *status = dialog.findChild<QLabel *>("updateStatusLabel");
        const bool installBlocked = status && status->text().contains("升级传输进行中");
        session.stop("test complete");
        const bool closedAfter = dialog.close() && !dialog.isVisible();
        const bool passed = started && blocked && installBlocked && closedAfter;
        std::cout << (passed ? "PASS" : "FAIL") << ": active controller transfer blocks closing and APP installation" << std::endl;
        ok &= passed;
    }
    {
        FakeNetwork network;
        addApiAssets(network, versioned, packageApi, signatureApi);
        ok &= runCase("official API asset URLs are preferred", network, "下载完成",
                      {apiUrl, signatureApi, packageApi}, true, {}, versioned);
        if (network.requests.size() == 3) {
            ok &= network.requests.at(1).rawHeader("Accept") == "application/octet-stream" &&
                  network.requests.at(2).rawHeader("Accept") == "application/octet-stream" &&
                  network.requests.at(1).attribute(QNetworkRequest::RedirectPolicyAttribute).toInt() ==
                      int(QNetworkRequest::NoLessSafeRedirectPolicy);
        } else ok = false;
    }
    {
        FakeNetwork network;
        addApiAssets(network, versioned, packageApi, signatureApi);
        network.transientFailures[signatureApi] = 1;
        ok &= runCase("API connection failure falls back to official browser URL", network, "下载完成",
                      {apiUrl, signatureApi, baseUrl + versioned + ".sig", packageApi},
                      true, {}, versioned, 6000);
    }
    {
        FakeNetwork network;
        addApiAssets(network, versioned, packageApi, signatureApi);
        network.jsonResponses.insert(signatureApi);
        ok &= runCase("API JSON metadata is not mistaken for signature", network, "下载完成",
                      {apiUrl, signatureApi, baseUrl + versioned + ".sig", packageApi},
                      true, {}, versioned, 6000);
    }
    {
        FakeNetwork network;
        addApiAssets(network, versioned, packageApi, signatureApi);
        network.transientFailures[packageApi] = 1;
        ok &= runCase("package API failure falls back without redownloading signature", network, "下载完成",
                      {apiUrl, signatureApi, packageApi, baseUrl + versioned}, true, {}, versioned, 6000);
    }
    {
        FakeNetwork network;
        const QString otherHost = "https://example.com/assets/1";
        addApiAssets(network, versioned, otherHost, otherHost + ".sig");
        ok &= runCase("untrusted asset API is ignored", network, "下载完成",
                      {apiUrl, baseUrl + versioned + ".sig", baseUrl + versioned}, true, {}, versioned);
    }
    {
        FakeNetwork network;
        addAssets(network, {legacy, legacy + ".sig", versioned, versioned + ".sig",
                            "electricseeding_1.0.4-15_amd64.deb"});
        ok &= runCase("versioned preferred", network, "下载完成",
                      {apiUrl, baseUrl + versioned + ".sig", baseUrl + versioned}, true, {}, versioned);
    }
    {
        FakeNetwork network;
        addAssets(network, {legacy, legacy + ".sig"});
        network.responses.insert(apiUrl, release({legacy, legacy + ".sig"}, false, "v1.0.4-15"));
        ok &= runCase("legacy", network, "下载完成",
                      {apiUrl, baseUrl + legacy + ".sig", baseUrl + legacy}, true, {}, legacy);
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned});
        ok &= runCase("missing signature", network, "缺少对应", {apiUrl}, false);
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        network.responses.remove(baseUrl + versioned + ".sig");
        ok &= runCase("signature download error", network, "下载签名失败",
                      {apiUrl, baseUrl + versioned + ".sig"},
                      false, {}, "尚未选择升级包");
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        network.transientFailures[baseUrl + versioned + ".sig"] = 2;
        ok &= runCase("transient signature timeouts recover before package starts", network, "下载完成",
                      {apiUrl, baseUrl + versioned + ".sig", baseUrl + versioned + ".sig",
                       baseUrl + versioned + ".sig", baseUrl + versioned}, true, {}, versioned, 8000);
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        network.transientFailures[baseUrl + versioned] = 1;
        ok &= runCase("interrupted package retries and succeeds", network, "下载完成",
                      {apiUrl, baseUrl + versioned + ".sig", baseUrl + versioned,
                       baseUrl + versioned}, true, {}, versioned, 6000);
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        network.transientFailures[baseUrl + versioned + ".sig"] = 3;
        ok &= runCase("persistent timeout stops after bounded attempts", network, "下载签名失败",
                      {apiUrl, baseUrl + versioned + ".sig", baseUrl + versioned + ".sig",
                       baseUrl + versioned + ".sig"}, false, {}, "尚未选择升级包", 8000);
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        network.permanentFailures[baseUrl + versioned + ".sig"] = QNetworkReply::SslHandshakeFailedError;
        ok &= runCase("TLS failure is not bypassed or retried", network, "下载签名失败",
                      {apiUrl, baseUrl + versioned + ".sig"}, false, {}, "尚未选择升级包");
    }
    ok &= runProgressCompletionCase(versioned);
    ok &= runRealHttpRetryCase();
    ok &= runPauseResumeHttp(DownloadServer::Range);
    ok &= runPauseResumeHttp(DownloadServer::IgnoreRange);
    ok &= runPauseResumeHttp(DownloadServer::NoEtag);
    ok &= runPauseResumeHttp(DownloadServer::BadRange);
    ok &= runPauseResumeHttp(DownloadServer::RangeNotSatisfiable);
    ok &= runLocalSelectionDuringDownload();
    ok &= runStopPreservesLocalFile();
    ok &= runStopAndPauseDuringRetry();
    ok &= runStoppedRetryCannotRestartNewDownload();
    ok &= runStopPreservesPreviousDownload();
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig", "electricseeding_1.0.4-16_arm64.deb"});
        ok &= runCase("ambiguous packages", network, "多个 ARM64", {apiUrl}, false);
    }
    {
        FakeNetwork network;
        network.responses.insert(apiUrl, "not json");
        ok &= runCase("invalid json", network, "信息无效", {apiUrl}, false);
    }
    {
        FakeNetwork network;
        network.responses.insert(apiUrl, release({versioned, versioned + ".sig"}, true));
        ok &= runCase("insecure asset URL", network, "地址无效", {apiUrl}, false);
    }
    {
        FakeNetwork network;
        network.responses.insert(apiUrl, QByteArray(1024 * 1024 + 1, 'x'));
        ok &= runCase("oversized metadata", network, "信息过大", {apiUrl}, false);
    }
    {
        FakeNetwork network;
        ok &= runCase("network error", network, "查询最新版本失败", {apiUrl}, false);
    }
    {
        FakeNetwork network;
        const QString custom = "http://example.com/my-update.deb";
        network.responses.insert(custom, "package");
        network.responses.insert(custom + ".sig", "signature");
        ok &= runCase("custom URL", network, "下载完成", {custom + ".sig", custom}, true, custom);
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        ok &= runCheckCase("new version", network, "1.0.4-14", "发现新版本 1.0.4-15", {apiUrl});
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        ok &= runCheckCase("same version", network, "1.0.4-15", "当前已是最新版本（1.0.4-15）", {apiUrl});
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        ok &= runCheckCase("installed version newer", network, "1.0.4-16", "当前已是最新版本", {apiUrl});
    }
    {
        FakeNetwork network;
        const QString ten = "electricseeding_1.0.4-10_arm64.deb";
        addAssets(network, {ten, ten + ".sig"});
        ok &= runCheckCase("Debian numeric revision", network, "1.0.4-9", "发现新版本 1.0.4-10", {apiUrl});
    }
    {
        FakeNetwork network;
        const QString twentyOne = "electricseeding_1.0.4-21_arm64.deb";
        addAssets(network, {twentyOne, twentyOne + ".sig"});
        ok &= runCheckCase("test update 20 to 21", network, "1.0.4-20",
                           "发现新版本 1.0.4-21", {apiUrl});
    }
    {
        FakeNetwork network;
        const QString twentyOne = "electricseeding_1.0.4-21_arm64.deb";
        addAssets(network, {twentyOne, twentyOne + ".sig"});
        ok &= runCheckCase("test update already at 21", network, "1.0.4-21",
                           "当前已是最新版本（1.0.4-21）", {apiUrl});
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned, versioned + ".sig"});
        ok &= runCheckCase("Debian prerelease", network, "1.0.4-15~rc1", "发现新版本 1.0.4-15", {apiUrl});
    }
    {
        FakeNetwork network;
        network.responses.insert(apiUrl, release({legacy, legacy + ".sig"}, false, "v1.0.4-15"));
        ok &= runCheckCase("legacy tag", network, "1.0.4-14", "发现新版本 1.0.4-15", {apiUrl});
    }
    {
        FakeNetwork network;
        addAssets(network, {legacy, legacy + ".sig"});
        ok &= runCheckCase("legacy without tag", network, "1.0.4-14", "无法识别", {apiUrl});
    }
    {
        FakeNetwork network;
        addAssets(network, {versioned});
        ok &= runCheckCase("check missing signature", network, "1.0.4-14", "缺少对应", {apiUrl});
    }
    {
        FakeNetwork network;
        ok &= runCheckCase("check network error", network, "1.0.4-14", "查询最新版本失败", {apiUrl});
    }
    {
        FakeNetwork network;
        ok &= runCheckCase("check with custom URL", network, "1.0.4-14", "请先清空自定义地址", {},
                           "http://example.com/my-update.deb");
    }
    ok &= runPreserveSelectionCase(versioned);
    ok &= runLocalSelectionDuringCheck(versioned, true, false, false);
    ok &= runLocalSelectionDuringCheck(versioned, false, false, true);
    ok &= runLocalSelectionDuringCheck(versioned, true, true, false);
    ok &= runLocalSelectionEnabledDuringDownload();
    ok &= runRepeatedLocalSelection();
    ok &= runLocalSelectionMissingSignature();
    ok &= runLocalSelectionCooldownDuringDownload();
    ok &= runRepeatedCheckCase(versioned);
    ok &= runCheckedAssetCase(versioned);
    ok &= runAutomaticNoUpdateCase(versioned);
    ok &= runAutomaticLaterCase(versioned);
    ok &= runAutomaticAcceptCase(versioned);
    ok &= runAutomaticPromptWindowCase(versioned);
    ok &= runAutomaticStartupAndLaterReleaseCase(versioned);
    if (ok) std::cout << "All upgrade discovery tests passed." << std::endl;
    return ok ? 0 : 1;
}
