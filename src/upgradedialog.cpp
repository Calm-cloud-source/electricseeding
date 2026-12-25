#include "upgradedialog.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHash>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProcessEnvironment>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

namespace {
const qint64 kMaxPackageBytes = 256LL * 1024 * 1024;
const qint64 kMaxSignatureBytes = 16 * 1024;
const qint64 kMaxReleaseMetadataBytes = 1024 * 1024;
const char kUpdateSocket[] = "/run/electricseeding-ota.sock";
const char kStatusFile[] = "/var/lib/electricseeding-ota/status.json";
const char kLatestReleaseApiUrl[] =
    "https://api.github.com/repos/Calm-cloud-source/electricseeding/releases/latest";
const char kLegacyAssetName[] = "electricseeding_latest_arm64.deb";
}

UpgradeDialog::UpgradeDialog(const std::function<bool()> &isMachineWorking, QWidget *parent,
                             QNetworkAccessManager *networkManager, const QString &installedVersionOverride)
    : QDialog(parent), m_isMachineWorking(isMachineWorking),
      m_network(networkManager ? networkManager : &m_ownedNetwork)
{
    setWindowTitle("升级中心");
    setObjectName("upgradeDialog");
    setFixedSize(760, 640);
    setStyleSheet(
        "#upgradeDialog { background: #F3F7FA; }"
        "QLabel { color: #263A4A; font-family: MiSans; font-size: 16px; }"
        "QLabel#heading { color: #18344B; font-size: 25px; font-weight: 600; }"
        "QLabel#section { font-size: 19px; font-weight: 600; }"
        "QWidget#updateCard { background: white; border: 1px solid #DFE8EF; border-radius: 14px; }"
        "QLineEdit { background: #F5F8FA; border: 1px solid #D4E1E9; border-radius: 8px; padding: 8px; font-size: 15px; }"
        "QPushButton { background: #EAF3F9; color: #267AB5; border: 1px solid #CDE2F0; border-radius: 8px; padding: 9px 14px; font-size: 16px; }"
        "QPushButton:hover { background: #D8ECF8; }"
        "QPushButton:pressed { background: #BBDCF0; }"
        "QPushButton:disabled { background: #F0F2F4; color: #9CAAB3; border-color: #E1E7EA; }"
        "QPushButton#downloadUpdateButton { background: #2E89C9; color: white; border: none; font-weight: 600; }"
        "QPushButton#downloadUpdateButton:pressed { background: #206A9E; }"
        "QPushButton#downloadUpdateButton:disabled { background: #DCE5EA; color: #93A4AE; }"
        "QPushButton#installButton { background: #2E89C9; color: white; border: none; font-weight: 600; }"
        "QPushButton#installButton:pressed { background: #206A9E; }"
        "QPushButton#installButton:disabled { background: #DCE5EA; color: #93A4AE; }"
        "QProgressBar { border: none; border-radius: 5px; background: #E9F0F4; height: 10px; text-align: center; }"
        "QProgressBar::chunk { border-radius: 5px; background: #2E89C9; }");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 24);
    outer->setSpacing(14);
    QHBoxLayout *headingRow = new QHBoxLayout;
    QLabel *heading = new QLabel("升级中心", this);
    heading->setObjectName("heading");
    headingRow->addWidget(heading);
    headingRow->addStretch();
    QPushButton *closeButton = new QPushButton("关闭", this);
    closeButton->setObjectName("closeUpgradeCenterButton");
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    headingRow->addWidget(closeButton);
    outer->addLayout(headingRow);

    QWidget *appCard = new QWidget(this);
    appCard->setObjectName("updateCard");
    QVBoxLayout *appLayout = new QVBoxLayout(appCard);
    appLayout->setContentsMargins(20, 16, 20, 16);
    appLayout->setSpacing(10);
    QHBoxLayout *versionRow = new QHBoxLayout;
    QLabel *appTitle = new QLabel("APP 升级", appCard);
    appTitle->setObjectName("section");
    versionRow->addWidget(appTitle);
    versionRow->addStretch();
    m_installedVersion = installedVersionOverride;
    if (m_installedVersion.isEmpty()) {
        QProcess versionQuery;
        versionQuery.start("/usr/bin/dpkg-query", {"-W", "-f=${db:Status-Status}:${Version}", "electricseeding"});
        if (versionQuery.waitForFinished(1500) && versionQuery.exitStatus() == QProcess::NormalExit &&
            versionQuery.exitCode() == 0) {
            const QString installed = QString::fromUtf8(versionQuery.readAllStandardOutput()).trimmed();
            if (installed.startsWith("installed:")) m_installedVersion = installed.mid(10);
        }
    }
    const QString version = m_installedVersion.isEmpty() ? QStringLiteral(APP_VERSION) : m_installedVersion;
    versionRow->addWidget(new QLabel("当前版本：" + version, appCard));
    appLayout->addLayout(versionRow);
    QLabel *hint = new QLabel("联网检查更新，也可选择本地升级包。", appCard);
    hint->setWordWrap(true);
    hint->setStyleSheet("color: #718594; font-size: 14px;");
    appLayout->addWidget(hint);
    QHBoxLayout *urlRow = new QHBoxLayout;
    m_checkButton = new QPushButton("检查更新", appCard);
    m_checkButton->setObjectName("checkUpdateButton");
    connect(m_checkButton, &QPushButton::clicked, this, &UpgradeDialog::checkForUpdates);
    urlRow->addWidget(m_checkButton);
    m_downloadButton = new QPushButton("下载更新", appCard);
    m_downloadButton->setObjectName("downloadUpdateButton");
    connect(m_downloadButton, &QPushButton::clicked, this, &UpgradeDialog::downloadPackage);
    m_downloadButton->setVisible(false);
    m_downloadButton->setEnabled(false);
    urlRow->addWidget(m_downloadButton);
    urlRow->addStretch();
    m_addressButton = new QPushButton("更改下载地址", appCard);
    m_addressButton->setObjectName("changeUpdateUrlButton");
    m_addressButton->setCheckable(true);
    urlRow->addWidget(m_addressButton);
    appLayout->addLayout(urlRow);
    QHBoxLayout *customUrlRow = new QHBoxLayout;
    m_urlEdit = new QLineEdit(appCard);
    m_urlEdit->setObjectName("updateUrlEdit");
    m_urlEdit->setPlaceholderText("留空自动查找，或输入以 .deb 结尾的下载地址");
    m_urlEdit->setVisible(false);
    customUrlRow->addWidget(m_urlEdit, 1);
    m_customDownloadButton = new QPushButton("下载指定地址", appCard);
    m_customDownloadButton->setObjectName("downloadCustomUpdateButton");
    m_customDownloadButton->setVisible(false);
    m_customDownloadButton->setEnabled(false);
    connect(m_customDownloadButton, &QPushButton::clicked, this, &UpgradeDialog::downloadCustomPackage);
    customUrlRow->addWidget(m_customDownloadButton);
    appLayout->addLayout(customUrlRow);
    connect(m_urlEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        const bool hasAddress = !text.trimmed().isEmpty();
        clearAvailableUpdate();
        m_customDownloadButton->setVisible(m_addressButton->isChecked() && hasAddress);
        m_customDownloadButton->setEnabled(!m_busy && hasAddress);
        showStatus(hasAddress ? "已输入地址，可点击“下载指定地址”。"
                              : "已恢复默认更新源，请点击“检查更新”。");
    });
    connect(m_addressButton, &QPushButton::toggled, this, [this](bool visible) {
        m_urlEdit->setVisible(visible);
        m_customDownloadButton->setVisible(visible && !m_urlEdit->text().trimmed().isEmpty());
        m_addressButton->setText(visible ? "收起下载地址" : "更改下载地址");
    });
    QHBoxLayout *fileRow = new QHBoxLayout;
    m_chooseButton = new QPushButton("选择本地文件", appCard);
    m_chooseButton->setObjectName("selectUpdateButton");
    connect(m_chooseButton, &QPushButton::clicked, this, &UpgradeDialog::chooseFile);
    fileRow->addWidget(m_chooseButton);
    m_packageLabel = new QLabel("尚未选择升级包", appCard);
    m_packageLabel->setObjectName("selectedUpdateLabel");
    m_packageLabel->setWordWrap(true);
    m_packageLabel->setStyleSheet("color: #718594; font-size: 14px;");
    fileRow->addWidget(m_packageLabel, 1);
    appLayout->addLayout(fileRow);
    m_progress = new QProgressBar(appCard);
    m_progress->setTextVisible(false);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    appLayout->addWidget(m_progress);
    m_statusLabel = new QLabel("安装前将校验升级包的签名和版本。", appCard);
    m_statusLabel->setObjectName("updateStatusLabel");
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setMinimumHeight(38);
    appLayout->addWidget(m_statusLabel);
    QHBoxLayout *installRow = new QHBoxLayout;
    installRow->addStretch();
    m_installButton = new QPushButton("校验并安装", appCard);
    m_installButton->setObjectName("installButton");
    m_installButton->setMinimumWidth(150);
    m_installButton->setEnabled(false);
    connect(m_installButton, &QPushButton::clicked, this, &UpgradeDialog::beginInstall);
    installRow->addWidget(m_installButton);
    appLayout->addLayout(installRow);
    outer->addWidget(appCard);

    QWidget *controllerCard = new QWidget(this);
    controllerCard->setObjectName("updateCard");
    QVBoxLayout *controllerLayout = new QVBoxLayout(controllerCard);
    controllerLayout->setContentsMargins(20, 14, 20, 14);
    QLabel *controllerTitle = new QLabel("控制器固件升级", controllerCard);
    controllerTitle->setObjectName("section");
    controllerLayout->addWidget(controllerTitle);
    QHBoxLayout *controllerRow = new QHBoxLayout;
    QPushButton *master = new QPushButton("主控升级 · 暂未开放", controllerCard);
    master->setObjectName("masterUpgradePlaceholder");
    master->setEnabled(false);
    QPushButton *slave = new QPushButton("分控升级 · 暂未开放", controllerCard);
    slave->setObjectName("slaveUpgradePlaceholder");
    slave->setEnabled(false);
    controllerRow->addWidget(master);
    controllerRow->addWidget(slave);
    controllerLayout->addLayout(controllerRow);
    outer->addWidget(controllerCard);
    outer->addStretch();

    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        if (m_reply) {
            m_downloadError = "下载超时，请检查网络";
            m_reply->abort();
        } else if (m_socket.state() != QLocalSocket::UnconnectedState) {
            m_socket.abort();
            setBusy(false);
            showStatus("升级服务响应超时，请稍后重试。", true);
        }
    });
    connect(&m_socket, &QLocalSocket::connected, this, [this] {
        QJsonObject request;
        request.insert("action", "install");
        request.insert("package", m_packagePath);
        request.insert("signature", m_signaturePath);
        const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        request.insert("display", env.value("DISPLAY"));
        request.insert("xauthority", env.value("XAUTHORITY"));
        request.insert("runtime_dir", env.value("XDG_RUNTIME_DIR"));
        request.insert("session_bus", env.value("DBUS_SESSION_BUS_ADDRESS"));
        m_socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
        m_socket.flush();
    });
    connect(&m_socket, &QLocalSocket::readyRead, this, &UpgradeDialog::handleServiceReply);
    connect(&m_socket, &QLocalSocket::errorOccurred,
            this, [this](QLocalSocket::LocalSocketError) {
        if (!m_busy || m_reply) return;
        m_timeout.stop();
        setBusy(false);
        showStatus("无法连接升级服务，请先安装支持升级的 APP 安装包。", true);
    });
    loadLastStatus();
}

void UpgradeDialog::showStatus(const QString &message, bool error)
{
    m_statusLabel->setText(message);
    m_statusLabel->setStyleSheet(error ? "color: #C84949; font-size: 14px;"
                                       : "color: #3F6D80; font-size: 14px;");
}

void UpgradeDialog::setBusy(bool busy)
{
    m_busy = busy;
    m_chooseButton->setEnabled(!busy);
    m_checkButton->setEnabled(!busy);
    m_downloadButton->setEnabled(!busy && !m_availablePackageUrl.isEmpty());
    m_customDownloadButton->setEnabled(!busy && !m_urlEdit->text().trimmed().isEmpty());
    m_addressButton->setEnabled(!busy);
    m_urlEdit->setEnabled(!busy);
    m_installButton->setEnabled(!busy && !m_packagePath.isEmpty());
}

void UpgradeDialog::loadLastStatus()
{
    QFile file(kStatusFile);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 16384) return;
    const QJsonObject state = QJsonDocument::fromJson(file.readAll()).object();
    const QString phase = state.value("state").toString();
    const QString version = state.value("version").toString();
    if (phase == "installed") {
        showStatus(QString("上次升级：%1（%2）").arg(state.value("message").toString(), version));
    } else if (phase == "failed") {
        showStatus(QString("上次升级失败：%1").arg(state.value("message").toString()), true);
    } else if (phase == "installing") {
        showStatus("上次安装正在进行或被中断，请稍后检查安装状态。", true);
    }
}

void UpgradeDialog::chooseFile()
{
    const QString path = QFileDialog::getOpenFileName(this, "选择 APP 升级包", QDir::homePath(),
                                                      "Debian 安装包 (*.deb)");
    if (path.isEmpty()) return;
    const QString signature = path + ".sig";
    if (!QFileInfo::exists(signature)) {
        m_packagePath.clear();
        m_signaturePath.clear();
        m_packageLabel->setText("尚未选择升级包");
        setBusy(false);
        showStatus("找不到同目录下的签名文件：安装包名.deb.sig", true);
        return;
    }
    m_packagePath = QFileInfo(path).absoluteFilePath();
    m_signaturePath = QFileInfo(signature).absoluteFilePath();
    m_packageLabel->setText(QFileInfo(path).fileName());
    m_progress->setValue(0);
    setBusy(false);
    showStatus("已选择安装包和签名，点击“校验并安装”。");
}

void UpgradeDialog::checkForUpdates()
{
    clearAvailableUpdate();
    if (!m_urlEdit->text().trimmed().isEmpty()) {
        showStatus("检查更新使用默认更新源，请先清空自定义地址。", true);
        return;
    }
    if (m_installedVersion.isEmpty()) {
        showStatus("无法读取当前安装版本，无法检查更新。", true);
        return;
    }
    setBusy(true);
    startReleaseLookup();
}

bool UpgradeDialog::startAutomaticCheck()
{
    if (m_busy || m_installedVersion.isEmpty()) return false;
    // Manual addresses were scoped to a single opening of the upgrade center.
    if (!m_urlEdit->text().trimmed().isEmpty()) m_urlEdit->clear();
    if (m_addressButton->isChecked()) m_addressButton->setChecked(false);
    m_automaticCheck = true;
    checkForUpdates();
    return true;
}

bool UpgradeDialog::hasAvailableUpdate(const QString &version) const
{
    return !m_availablePackageUrl.isEmpty() &&
           (version.isEmpty() || version == m_availableVersion);
}

void UpgradeDialog::downloadAvailableUpdate()
{
    if (!m_busy) downloadPackage();
}

void UpgradeDialog::downloadPackage()
{
    if (m_availablePackageUrl.isEmpty()) return;
    startPackageDownload(m_availablePackageUrl, m_availableSignatureUrl, m_availableAssetName);
}

void UpgradeDialog::downloadCustomPackage()
{
    const QString customAddress = m_urlEdit->text().trimmed();
    const QUrl url(customAddress);
    if (!url.isValid() || (url.scheme() != "https" && url.scheme() != "http") ||
        url.host().isEmpty() || !url.path().endsWith(".deb", Qt::CaseInsensitive)) {
        showStatus("请输入以 .deb 结尾的 HTTP 或 HTTPS 下载地址。", true);
        return;
    }
    QUrl signatureUrl = url;
    signatureUrl.setPath(url.path() + ".sig");
    signatureUrl.setFragment(QString());
    startPackageDownload(url, signatureUrl, QString());
}

void UpgradeDialog::startPackageDownload(const QUrl &url, const QUrl &signatureUrl,
                                         const QString &assetName)
{
    if (!m_tempDirectory.isValid()) {
        showStatus("无法创建临时下载目录。", true);
        return;
    }
    m_packagePath.clear();
    m_signaturePath.clear();
    m_assetName = assetName;
    m_signatureUrl = signatureUrl;
    m_packageLabel->setText(assetName.isEmpty() ? QStringLiteral("正在下载升级包…")
                                               : QStringLiteral("正在下载：") + assetName);
    setBusy(true);
    startDownload(url, m_tempDirectory.filePath("update.deb"), false);
}

void UpgradeDialog::clearAvailableUpdate()
{
    m_availablePackageUrl = QUrl();
    m_availableSignatureUrl = QUrl();
    m_availableAssetName.clear();
    m_availableVersion.clear();
    m_downloadButton->setVisible(false);
    m_downloadButton->setEnabled(false);
}

void UpgradeDialog::startReleaseLookup()
{
    m_releaseMetadata.clear();
    m_downloadError.clear();
    m_progress->setRange(0, 0);
    showStatus("正在查询 GitHub 最新发布版本…");
    QNetworkRequest request{QUrl(QString::fromLatin1(kLatestReleaseApiUrl))};
    request.setRawHeader("User-Agent", "electricseeding-updater");
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    m_reply = m_network->get(request);
    m_reply->setReadBufferSize(64 * 1024);
    connect(m_reply, &QNetworkReply::readyRead, this, &UpgradeDialog::readReleaseMetadata);
    connect(m_reply, &QNetworkReply::finished, this, &UpgradeDialog::finishReleaseLookup);
    m_timeout.start(60000);
}

void UpgradeDialog::finishReleaseCheck(const QString &message, bool error)
{
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    setBusy(false);
    showStatus(message, error);
    if (m_automaticCheck) {
        m_automaticCheck = false;
        emit automaticCheckFinished(m_availableVersion, error);
    }
}

void UpgradeDialog::readReleaseMetadata()
{
    if (!m_reply) return;
    m_releaseMetadata += m_reply->readAll();
    if (m_releaseMetadata.size() > kMaxReleaseMetadataBytes) {
        m_downloadError = "发布版本信息过大。";
        m_reply->abort();
        return;
    }
    m_timeout.start(60000);
}

void UpgradeDialog::finishReleaseLookup()
{
    if (!m_reply) return;
    if (m_downloadError.isEmpty() && m_reply->bytesAvailable() > 0) readReleaseMetadata();
    if (!m_reply) return;
    m_timeout.stop();
    QNetworkReply *finished = m_reply;
    m_reply = nullptr;
    const QString failure = m_downloadError.isEmpty() && finished->error() != QNetworkReply::NoError
        ? finished->errorString() : m_downloadError;
    finished->deleteLater();
    if (!failure.isEmpty()) {
        finishReleaseCheck("查询最新版本失败：" + failure, true);
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(m_releaseMetadata, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject() ||
        !document.object().value("assets").isArray()) {
        finishReleaseCheck("最新发布版本信息无效，请稍后重试。", true);
        return;
    }
    const QRegularExpression versionedAsset(
        QStringLiteral("^electricseeding_([0-9][A-Za-z0-9.+~:-]*)_arm64\\.deb$"));
    QHash<QString, QUrl> assets;
    QStringList versionedNames;
    for (const QJsonValue &value : document.object().value("assets").toArray()) {
        const QJsonObject asset = value.toObject();
        if (asset.value("state").toString() != "uploaded") continue;
        const QString name = asset.value("name").toString();
        assets.insert(name, QUrl(asset.value("browser_download_url").toString()));
        if (versionedAsset.match(name).hasMatch()) versionedNames.append(name);
    }

    QString error;
    QString selectedName;
    if (versionedNames.size() > 1) {
        error = "最新发布中有多个 ARM64 升级包，请只保留一个版本的安装包。";
    } else if (versionedNames.size() == 1) {
        selectedName = versionedNames.first();
    } else if (assets.contains(QString::fromLatin1(kLegacyAssetName))) {
        selectedName = QString::fromLatin1(kLegacyAssetName);
    } else {
        error = "最新发布中没有找到 ARM64 升级包。";
    }
    const QUrl packageUrl = assets.value(selectedName);
    const QUrl signatureUrl = assets.value(selectedName + ".sig");
    if (error.isEmpty() && !assets.contains(selectedName + ".sig")) {
        error = "最新发布缺少对应的 .deb.sig 签名文件。";
    }
    if (error.isEmpty() &&
        (!packageUrl.isValid() || packageUrl.scheme() != "https" || packageUrl.host().isEmpty() ||
         !signatureUrl.isValid() || signatureUrl.scheme() != "https" || signatureUrl.host().isEmpty())) {
        error = "最新发布中的下载地址无效。";
    }
    if (!error.isEmpty()) {
        finishReleaseCheck(error, true);
        return;
    }

    QString latestVersion = versionedAsset.match(selectedName).captured(1);
    if (latestVersion.isEmpty()) {
        latestVersion = document.object().value("tag_name").toString();
        if (latestVersion.startsWith('v', Qt::CaseInsensitive)) latestVersion.remove(0, 1);
    }
    const QRegularExpression validVersion(QStringLiteral("^[0-9][A-Za-z0-9.+~:-]*$"));
    if (latestVersion.size() > 128 || !validVersion.match(latestVersion).hasMatch()) {
        finishReleaseCheck("无法识别最新发布的版本号，请检查发布标签和文件名。", true);
        return;
    }
    // Do not block the control UI while comparing Debian package versions.
    QProcess *comparison = new QProcess(this);
    connect(comparison, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, comparison, latestVersion, packageUrl, signatureUrl, selectedName]
            (int exitCode, QProcess::ExitStatus exitStatus) {
        comparison->deleteLater();
        if (exitStatus != QProcess::NormalExit || (exitCode != 0 && exitCode != 1)) {
            finishReleaseCheck("无法比较版本，请检查系统的软件包管理器。", true);
        } else if (exitCode == 0) {
            m_availablePackageUrl = packageUrl;
            m_availableSignatureUrl = signatureUrl;
            m_availableAssetName = selectedName;
            m_availableVersion = latestVersion;
            m_downloadButton->setVisible(true);
            finishReleaseCheck(QString("发现新版本 %1，可点击“下载更新”。").arg(latestVersion));
        } else {
            finishReleaseCheck(QString("当前已是最新版本（%1）。").arg(m_installedVersion));
        }
    });
    connect(comparison, &QProcess::errorOccurred, this, [this, comparison](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            comparison->deleteLater();
            finishReleaseCheck("无法比较版本，请检查系统的软件包管理器。", true);
        }
    });
    QTimer::singleShot(1500, comparison, [comparison] {
        if (comparison->state() != QProcess::NotRunning) comparison->kill();
    });
    comparison->start("/usr/bin/dpkg", {"--compare-versions", latestVersion, "gt", m_installedVersion});
}

void UpgradeDialog::startDownload(const QUrl &url, const QString &path, bool signature)
{
    m_downloadingSignature = signature;
    m_downloadedBytes = 0;
    m_downloadError.clear();
    m_downloadFile.setFileName(path);
    if (!m_downloadFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        m_packageLabel->setText("尚未选择升级包");
        setBusy(false);
        showStatus("无法保存下载文件，请检查存储空间。", true);
        return;
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    m_reply = m_network->get(request);
    m_reply->setReadBufferSize(512 * 1024);
    connect(m_reply, &QNetworkReply::readyRead, this, &UpgradeDialog::readDownload);
    connect(m_reply, &QNetworkReply::finished, this, &UpgradeDialog::finishDownload);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (m_downloadingSignature) return;
        if (total > 0) {
            m_progress->setRange(0, 100);
            m_progress->setValue(static_cast<int>(qMin<qint64>(100, received * 100 / total)));
        } else {
            m_progress->setRange(0, 0);
        }
    });
    m_timeout.start(60000);
    showStatus(signature ? "正在下载签名文件…" : "正在下载升级包…");
}

void UpgradeDialog::readDownload()
{
    if (!m_reply) return;
    const QByteArray bytes = m_reply->readAll();
    m_downloadedBytes += bytes.size();
    const qint64 limit = m_downloadingSignature ? kMaxSignatureBytes : kMaxPackageBytes;
    if (m_downloadedBytes > limit) {
        m_downloadError = "下载文件超过大小限制。";
        m_reply->abort();
        return;
    }
    if (m_downloadFile.write(bytes) != bytes.size()) {
        m_downloadError = "写入下载文件失败，请检查存储空间。";
        m_reply->abort();
        return;
    }
    m_timeout.start(60000);
}

void UpgradeDialog::finishDownload()
{
    if (!m_reply) return;
    if (m_downloadError.isEmpty() && m_reply->bytesAvailable() > 0) readDownload();
    if (!m_reply) return;
    m_timeout.stop();
    m_downloadFile.close();
    QNetworkReply *finished = m_reply;
    m_reply = nullptr;
    const QString failure = m_downloadError.isEmpty() && finished->error() != QNetworkReply::NoError
        ? finished->errorString() : m_downloadError;
    finished->deleteLater();
    if (!failure.isEmpty() || m_downloadedBytes == 0) {
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        m_packageLabel->setText("尚未选择升级包");
        setBusy(false);
        showStatus("下载失败：" + (failure.isEmpty() ? QStringLiteral("文件为空") : failure), true);
        return;
    }
    if (!m_downloadingSignature) {
        startDownload(m_signatureUrl, m_tempDirectory.filePath("update.deb.sig"), true);
        return;
    }
    m_packagePath = m_tempDirectory.filePath("update.deb");
    m_signaturePath = m_tempDirectory.filePath("update.deb.sig");
    m_packageLabel->setText(m_assetName.isEmpty() ? QStringLiteral("已下载升级包和签名")
                                                : QStringLiteral("已下载：") + m_assetName);
    m_progress->setRange(0, 100);
    m_progress->setValue(100);
    clearAvailableUpdate();
    setBusy(false);
    showStatus("下载完成，点击“校验并安装”。");
}

void UpgradeDialog::beginInstall()
{
    if (m_busy || m_packagePath.isEmpty()) return;
    if (m_isMachineWorking && m_isMachineWorking()) {
        showStatus("设备仍在作业或行驶，请停机后再升级。", true);
        return;
    }
    const auto answer = QMessageBox::question(this, "确认 APP 升级",
        "升级会关闭 APP 并暂时中断控制器通信，安装后将尝试重新打开。"
        "请确认设备已安全停机、供电稳定，安装期间不要断电。\n\n确定继续吗？",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;
    m_serviceBuffer.clear();
    setBusy(true);
    showStatus("正在验证升级包，请稍候…");
    m_socket.abort();
    m_socket.connectToServer(kUpdateSocket);
    m_timeout.start(120000);
}

void UpgradeDialog::handleServiceReply()
{
    m_serviceBuffer += m_socket.readAll();
    if (m_serviceBuffer.size() > 16384) {
        m_socket.abort();
        m_timeout.stop();
        setBusy(false);
        showStatus("升级服务返回的数据无效。", true);
        return;
    }
    const int end = m_serviceBuffer.indexOf('\n');
    if (end < 0) return;
    m_timeout.stop();
    QJsonParseError error;
    const QJsonDocument response = QJsonDocument::fromJson(m_serviceBuffer.left(end), &error);
    if (error.error != QJsonParseError::NoError || !response.isObject()) {
        m_socket.disconnectFromServer();
        setBusy(false);
        showStatus("升级服务返回的数据无效。", true);
        return;
    }
    const QJsonObject data = response.object();
    if (!data.value("ok").toBool()) {
        m_socket.disconnectFromServer();
        setBusy(false);
        showStatus(data.value("message").toString("升级包校验失败。"), true);
        return;
    }
    showStatus("校验通过，正在关闭 APP 并安装，请勿断电。");
    m_socket.disconnectFromServer();
    emit installStarted();
}
