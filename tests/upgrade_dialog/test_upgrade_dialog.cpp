#include "../../src/upgradedialog.h"
#include "../../src/updatenotifier.h"

#include <QApplication>
#include <QElapsedTimer>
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
#include <QPushButton>
#include <QScreen>
#include <QThread>
#include <QTimer>
#include <QWindow>
#include <cstring>
#include <iostream>

namespace {
const QString apiUrl = "https://api.github.com/repos/Calm-cloud-source/electricseeding/releases/latest";
const QString baseUrl = "https://github.com/Calm-cloud-source/electricseeding/releases/download/test/";

class FakeReply : public QNetworkReply
{
public:
    FakeReply(const QNetworkRequest &request, const QByteArray &data, bool fail, QObject *parent)
        : QNetworkReply(parent), m_data(data), m_fail(fail)
    {
        setRequest(request);
        setUrl(request.url());
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(0, this, [this] {
            if (isFinished()) return;
            if (m_fail) setError(QNetworkReply::ContentNotFoundError, "mock network error");
            if (!m_data.isEmpty()) emit readyRead();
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
    bool m_fail;
};

class FakeNetwork : public QNetworkAccessManager
{
public:
    QHash<QString, QByteArray> responses;
    QList<QNetworkRequest> requests;

protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *) override
    {
        requests.append(request);
        const QString url = request.url().toString();
        return new FakeReply(request, responses.value(url), !responses.contains(url), this);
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
             const QString &customUrl = QString(), const QString &expectedLabel = QString())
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
        ok = waitForCompletion(check) && ok;
    } else {
        download->click();
        ok = ok && network.requests.isEmpty();
        check->click();
        ok = waitForCompletion(check) && ok;
        if (status->text().contains("发现新版本")) {
            ok = ok && !download->isHidden() && download->isEnabled();
            download->click();
            ok = waitForCompletion(check) && ok;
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
    const bool ok = requests == QStringList({apiUrl, baseUrl + versioned, baseUrl + versioned + ".sig"}) &&
                    download->isHidden() && !download->isEnabled();
    if (!ok) std::cerr << "download did not use the checked release" << std::endl;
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
                    requests == QStringList({apiUrl, baseUrl + versioned, baseUrl + versioned + ".sig"});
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
    bool ok = true;
    {
        FakeNetwork network;
        addAssets(network, {legacy, legacy + ".sig", versioned, versioned + ".sig",
                            "electricseeding_1.0.4-15_amd64.deb"});
        ok &= runCase("versioned preferred", network, "下载完成",
                      {apiUrl, baseUrl + versioned, baseUrl + versioned + ".sig"}, true, {}, versioned);
    }
    {
        FakeNetwork network;
        addAssets(network, {legacy, legacy + ".sig"});
        network.responses.insert(apiUrl, release({legacy, legacy + ".sig"}, false, "v1.0.4-15"));
        ok &= runCase("legacy", network, "下载完成",
                      {apiUrl, baseUrl + legacy, baseUrl + legacy + ".sig"}, true, {}, legacy);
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
        ok &= runCase("signature download error", network, "下载失败",
                      {apiUrl, baseUrl + versioned, baseUrl + versioned + ".sig"},
                      false, {}, "尚未选择升级包");
    }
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
        ok &= runCase("custom URL", network, "下载完成", {custom, custom + ".sig"}, true, custom);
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
