// 模块说明：APP 升级检查、下载、本地文件选择与安装请求界面。
#include "language.h"
#include "upgradedialog.h"
#include "controllerfirmwaredialog.h"
#include "controllerotasession.h"

#include <QCloseEvent>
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
const int kDownloadConnectTimeoutMs = 20000;
const int kDownloadIdleTimeoutMs = 60000;
const int kMaximumDownloadRetries = 2;

bool officialReleaseAssetApi(const QUrl &url)
{
    static const QRegularExpression path(
        QStringLiteral("^/repos/Calm-cloud-source/electricseeding/releases/assets/[0-9]+$"));
    return url.isValid() && url.scheme() == "https" && url.host() == "api.github.com" &&
           url.userInfo().isEmpty() && (url.port() == -1 || url.port() == 443) &&
           !url.hasQuery() && !url.hasFragment() && path.match(url.path()).hasMatch();
}

bool retryableDownloadError(QNetworkReply::NetworkError error, int httpStatus)
{
    if (httpStatus == 408 || httpStatus == 429 || (httpStatus >= 500 && httpStatus <= 599))
        return true;
    switch (error) {
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::RemoteHostClosedError:
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::TimeoutError:
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::ProxyConnectionClosedError:
    case QNetworkReply::ProxyNotFoundError:
    case QNetworkReply::ProxyTimeoutError:
        return true;
    default:
        return false;
    }
}
}

// 创建 APP 和控制器升级入口，连接网络、文件与安装操作。
UpgradeDialog::UpgradeDialog(const std::function<bool()> &isMachineWorking, QWidget *parent,
                             QNetworkAccessManager *networkManager, const QString &installedVersionOverride)
    : QDialog(parent), m_isMachineWorking(isMachineWorking),
      m_network(networkManager ? networkManager : &m_ownedNetwork)
{
    setWindowTitle(Language::text("升级中心"));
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
    QLabel *heading = new QLabel(Language::text("升级中心"), this);
    heading->setObjectName("heading");
    headingRow->addWidget(heading);
    headingRow->addStretch();
    QPushButton *closeButton = new QPushButton(Language::text("关闭"), this);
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
    QLabel *appTitle = new QLabel(Language::text("APP 升级"), appCard);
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
    versionRow->addWidget(new QLabel(Language::text("当前版本：") + version, appCard));
    appLayout->addLayout(versionRow);
    QLabel *hint = new QLabel(Language::text("联网检查更新，也可选择本地升级包。"), appCard);
    hint->setWordWrap(true);
    hint->setStyleSheet("color: #718594; font-size: 14px;");
    appLayout->addWidget(hint);
    QHBoxLayout *urlRow = new QHBoxLayout;
    m_checkButton = new QPushButton(Language::text("检查更新"), appCard);
    m_checkButton->setObjectName("checkUpdateButton");
    connect(m_checkButton, &QPushButton::clicked, this, &UpgradeDialog::checkForUpdates);
    urlRow->addWidget(m_checkButton);
    m_downloadButton = new QPushButton(Language::text("下载更新"), appCard);
    m_downloadButton->setObjectName("downloadUpdateButton");
    connect(m_downloadButton, &QPushButton::clicked, this, &UpgradeDialog::downloadPackage);
    m_downloadButton->setVisible(false);
    m_downloadButton->setEnabled(false);
    urlRow->addWidget(m_downloadButton);
    urlRow->addStretch();
    m_addressButton = new QPushButton(Language::text("更改下载地址"), appCard);
    m_addressButton->setObjectName("changeUpdateUrlButton");
    m_addressButton->setCheckable(true);
    urlRow->addWidget(m_addressButton);
    appLayout->addLayout(urlRow);
    QHBoxLayout *customUrlRow = new QHBoxLayout;
    m_urlEdit = new QLineEdit(appCard);
    m_urlEdit->setObjectName("updateUrlEdit");
    m_urlEdit->setPlaceholderText(Language::text("留空自动查找，或输入以 .deb 结尾的下载地址"));
    m_urlEdit->setVisible(false);
    customUrlRow->addWidget(m_urlEdit, 1);
    m_customDownloadButton = new QPushButton(Language::text("下载指定地址"), appCard);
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
        showStatus(hasAddress ? Language::text("已输入地址，可点击“下载指定地址”。")
                              : Language::text("已恢复默认更新源，请点击“检查更新”。"));
    });
    connect(m_addressButton, &QPushButton::toggled, this, [this](bool visible) {
        m_urlEdit->setVisible(visible);
        m_customDownloadButton->setVisible(visible && !m_urlEdit->text().trimmed().isEmpty());
        m_addressButton->setText(visible ? Language::text("收起下载地址") : Language::text("更改下载地址"));
    });
    QHBoxLayout *fileRow = new QHBoxLayout;
    m_chooseButton = new QPushButton(Language::text("选择本地文件"), appCard);
    m_chooseButton->setObjectName("selectUpdateButton");
    connect(m_chooseButton, &QPushButton::clicked, this, &UpgradeDialog::chooseFile);
    fileRow->addWidget(m_chooseButton);
    m_packageLabel = new QLabel(Language::text("尚未选择升级包"), appCard);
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
    m_statusLabel = new QLabel(Language::text("安装前将校验升级包的签名和版本。"), appCard);
    m_statusLabel->setObjectName("updateStatusLabel");
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setMinimumHeight(38);
    appLayout->addWidget(m_statusLabel);
    QHBoxLayout *installRow = new QHBoxLayout;
    m_pauseDownloadButton = new QPushButton(Language::text("暂停下载"), appCard);
    m_pauseDownloadButton->setObjectName("pauseDownloadButton");
    m_pauseDownloadButton->setVisible(false);
    connect(m_pauseDownloadButton, &QPushButton::clicked, this, [this] {
        if (m_downloadState == DownloadActive) pauseDownload();
        else if (m_downloadState == DownloadPaused) resumeDownload();
    });
    installRow->addWidget(m_pauseDownloadButton);
    m_stopDownloadButton = new QPushButton(Language::text("停止下载"), appCard);
    m_stopDownloadButton->setObjectName("stopDownloadButton");
    m_stopDownloadButton->setVisible(false);
    connect(m_stopDownloadButton, &QPushButton::clicked, this, &UpgradeDialog::stopDownload);
    installRow->addWidget(m_stopDownloadButton);
    installRow->addStretch();
    m_installButton = new QPushButton(Language::text("校验并安装"), appCard);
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
    QLabel *controllerTitle = new QLabel(Language::text("控制器固件升级"), controllerCard);
    controllerTitle->setObjectName("section");
    controllerLayout->addWidget(controllerTitle);
    QHBoxLayout *controllerRow = new QHBoxLayout;
    m_masterUpgradeButton = new QPushButton(Language::text("主控固件"), controllerCard);
    m_masterUpgradeButton->setObjectName("masterUpgradeButton");
    connect(m_masterUpgradeButton, &QPushButton::clicked, this, [this] {
        if (m_busy || (m_controllerSession && m_controllerSession->active())) return;
        ControllerFirmwareDialog dialog(ControllerFirmwareDialog::MainController, this,
                                        m_controllerSession, m_controllerReadiness);
        dialog.exec();
    });
    m_slaveUpgradeButton = new QPushButton(Language::text("分控固件"), controllerCard);
    m_slaveUpgradeButton->setObjectName("slaveUpgradeButton");
    connect(m_slaveUpgradeButton, &QPushButton::clicked, this, [this] {
        if (m_busy || (m_controllerSession && m_controllerSession->active())) return;
        ControllerFirmwareDialog dialog(ControllerFirmwareDialog::SubControllers, this,
                                        m_controllerSession, m_controllerReadiness);
        dialog.exec();
    });
    controllerRow->addWidget(m_masterUpgradeButton);
    controllerRow->addWidget(m_slaveUpgradeButton);
    controllerLayout->addLayout(controllerRow);
    outer->addWidget(controllerCard);
    outer->addStretch();

    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        if (m_reply) {
            m_downloadError = Language::text("下载超时，请检查网络");
            m_downloadTimedOut = true;
            m_reply->abort();
        } else if (m_socket.state() != QLocalSocket::UnconnectedState) {
            m_socket.abort();
            setBusy(false);
            showStatus(Language::text("升级服务响应超时，请稍后重试。"), true);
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
        if (!m_busy || m_reply || m_checkingRelease || m_downloadState != DownloadIdle) return;
        m_timeout.stop();
        setBusy(false);
        showStatus(Language::text("无法连接升级服务，请先安装支持升级的 APP 安装包。"), true);
    });
    loadLastStatus();
}

// 注入控制器升级会话及升级前状态检查。
void UpgradeDialog::setControllerUpgradeContext(ControllerOtaSession *session,
                                                  const std::function<QString()> &readiness)
{
    m_controllerSession = session;
    m_controllerReadiness = readiness;
}

// 子级控制器传输未结束时，升级中心也不能被关闭。
void UpgradeDialog::done(int result)
{
    if (m_controllerSession && m_controllerSession->active()) return;
    QDialog::done(result);
}

void UpgradeDialog::closeEvent(QCloseEvent *event)
{
    if (m_controllerSession && m_controllerSession->active()) {
        event->ignore();
        return;
    }
    QDialog::closeEvent(event);
}

// 显示普通状态或错误提示。
void UpgradeDialog::showStatus(const QString &message, bool error)
{
    m_statusLabel->setText(message);
    m_statusLabel->setStyleSheet(error ? "color: #C84949; font-size: 14px;"
                                       : "color: #3F6D80; font-size: 14px;");
}

// 根据当前任务刷新界面控件的可操作状态。
void UpgradeDialog::setBusy(bool busy)
{
    m_busy = busy;
    // Choosing a local file temporarily pauses an in-flight download.
    m_chooseButton->setEnabled(!m_choosingLocalFile &&
                               (!busy || m_checkingRelease || m_downloadState != DownloadIdle));
    m_checkButton->setEnabled(!busy);
    m_downloadButton->setEnabled(!busy && !m_availablePackageUrl.isEmpty());
    m_customDownloadButton->setEnabled(!busy && !m_urlEdit->text().trimmed().isEmpty());
    m_addressButton->setEnabled(!busy);
    m_urlEdit->setEnabled(!busy);
    m_installButton->setEnabled(!busy && !m_packagePath.isEmpty());
    const bool downloading = m_downloadState != DownloadIdle;
    m_pauseDownloadButton->setVisible(downloading);
    m_stopDownloadButton->setVisible(downloading);
    m_pauseDownloadButton->setEnabled(downloading && !m_choosingLocalFile);
    m_stopDownloadButton->setEnabled(downloading && !m_choosingLocalFile);
    m_pauseDownloadButton->setText(m_downloadState == DownloadPaused ? Language::text("继续下载") : Language::text("暂停下载"));
    m_masterUpgradeButton->setEnabled(!busy);
    m_slaveUpgradeButton->setEnabled(!busy);
}

// 读取安装服务保存的上次升级结果。
void UpgradeDialog::loadLastStatus()
{
    QFile file(kStatusFile);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 16384) return;
    const QJsonObject state = QJsonDocument::fromJson(file.readAll()).object();
    const QString phase = state.value("state").toString();
    const QString version = state.value("version").toString();
    if (phase == "installed") {
        showStatus(Language::text("上次升级：%1（%2）").arg(Language::serviceMessage(state.value("message").toString()), version));
    } else if (phase == "failed") {
        showStatus(Language::text("上次升级失败：%1").arg(Language::serviceMessage(state.value("message").toString())), true);
    } else if (phase == "installing") {
        showStatus(Language::text("上次安装正在进行或被中断，请稍后检查安装状态。"), true);
    }
}

// 选择本地升级包，同时协调已有下载，避免重复弹出文件窗口。
void UpgradeDialog::chooseFile()
{
    if (m_choosingLocalFile || (m_busy && !m_checkingRelease && m_downloadState == DownloadIdle)) return;
    const bool resumeAfterChoice = m_downloadState == DownloadActive;
    m_choosingLocalFile = true;
    if (resumeAfterChoice) pauseDownload();
    setBusy(m_busy);
    if (m_checkingRelease) cancelReleaseLookup();
    const QString path = QFileDialog::getOpenFileName(this, Language::text("选择 APP 升级包"), QDir::homePath(),
        Language::text("Debian 安装包 (*.deb)"), nullptr,
        Language::englishFlag() ? QFileDialog::Options(QFileDialog::DontUseNativeDialog) : QFileDialog::Options());
    // Ignore delayed touch/click events from the tap that opened or dismissed
    // the native file chooser. Other upgrade controls are not blocked.
    QTimer::singleShot(400, this, [this] {
        m_choosingLocalFile = false;
        setBusy(m_busy);
    });
    if (path.isEmpty()) {
        if (resumeAfterChoice && m_downloadState == DownloadPaused) resumeDownload();
        return;
    }
    const QString signature = path + ".sig";
    if (isTemporaryDownload(path) || isTemporaryDownload(signature)) {
        if (resumeAfterChoice && m_downloadState == DownloadPaused) resumeDownload();
        showStatus(Language::text("请选择本地或 U 盘里的完整安装包，不能选择下载中的临时文件。"), true);
        return;
    }
    if (!QFileInfo(signature).isFile()) {
        if (resumeAfterChoice && m_downloadState == DownloadPaused) resumeDownload();
        showStatus(Language::text("找不到同目录下的签名文件：安装包名.deb.sig"), true);
        return;
    }
    if (m_downloadState != DownloadIdle) stopDownload();
    m_packagePath = QFileInfo(path).absoluteFilePath();
    m_signaturePath = QFileInfo(signature).absoluteFilePath();
    m_packageLabel->setText(QFileInfo(path).fileName());
    m_progress->setValue(0);
    setBusy(m_busy);
    showStatus(Language::text("已选择安装包和签名，点击“校验并安装”。"));
}

// 手动检查发布版本，结束后反馈结果。
void UpgradeDialog::checkForUpdates()
{
    clearAvailableUpdate();
    if (!m_urlEdit->text().trimmed().isEmpty()) {
        showStatus(Language::text("检查更新使用默认更新源，请先清空自定义地址。"), true);
        return;
    }
    if (m_installedVersion.isEmpty()) {
        showStatus(Language::text("无法读取当前安装版本，无法检查更新。"), true);
        return;
    }
    m_checkingRelease = true;
    setBusy(true);
    startReleaseLookup();
}

// 在条件允许时启动后台版本检查。
bool UpgradeDialog::startAutomaticCheck()
{
    if (m_busy || m_choosingLocalFile || m_installedVersion.isEmpty()) return false;
    // Manual addresses were scoped to a single opening of the upgrade center.
    if (!m_urlEdit->text().trimmed().isEmpty()) m_urlEdit->clear();
    if (m_addressButton->isChecked()) m_addressButton->setChecked(false);
    m_automaticCheck = true;
    checkForUpdates();
    return true;
}

// 判断已查询到的版本是否满足下载条件。
bool UpgradeDialog::hasAvailableUpdate(const QString &version) const
{
    return !m_availablePackageUrl.isEmpty() &&
           (version.isEmpty() || version == m_availableVersion);
}

// 开始下载已确认可用的新版本。
void UpgradeDialog::downloadAvailableUpdate()
{
    if (!m_busy) downloadPackage();
}

// 从已查询的发布信息启动下载。
void UpgradeDialog::downloadPackage()
{
    if (m_availablePackageUrl.isEmpty()) return;
    startPackageDownload(m_availablePackageUrl, m_availableSignatureUrl, m_availableAssetName,
                         m_availablePackageFallbackUrl, m_availableSignatureFallbackUrl);
}

// 根据用户输入的地址启动下载。
void UpgradeDialog::downloadCustomPackage()
{
    const QString customAddress = m_urlEdit->text().trimmed();
    const QUrl url(customAddress);
    if (!url.isValid() || (url.scheme() != "https" && url.scheme() != "http") ||
        url.host().isEmpty() || !url.path().endsWith(".deb", Qt::CaseInsensitive)) {
        showStatus(Language::text("请输入以 .deb 结尾的 HTTP 或 HTTPS 下载地址。"), true);
        return;
    }
    QUrl signatureUrl = url;
    signatureUrl.setPath(url.path() + ".sig");
    signatureUrl.setFragment(QString());
    startPackageDownload(url, signatureUrl, QString());
}

// 准备临时文件和下载状态，先取得签名再下载安装包。
void UpgradeDialog::startPackageDownload(const QUrl &url, const QUrl &signatureUrl,
                                         const QString &assetName, const QUrl &packageFallback,
                                         const QUrl &signatureFallback)
{
    if (!m_tempDirectory.isValid()) {
        showStatus(Language::text("无法创建临时下载目录。"), true);
        return;
    }
    if (m_busy) return;
    m_previousPackagePath = m_packagePath;
    m_previousSignaturePath = m_signaturePath;
    m_previousPackageLabel = m_packageLabel->text();
    m_packagePath.clear();
    m_signaturePath.clear();
    ++m_downloadGeneration;
    m_downloadPackagePath = m_tempDirectory.filePath(QString("update-%1.deb").arg(m_downloadGeneration));
    m_downloadSignaturePath = m_downloadPackagePath + ".sig";
    m_downloadState = DownloadActive;
    m_assetName = assetName;
    m_downloadPackageUrl = url;
    m_downloadPackageFallbackUrl = packageFallback;
    m_downloadSignatureFallbackUrl = signatureFallback;
    m_packageLabel->setText(assetName.isEmpty() ? Language::text("正在下载升级包…")
                                               : Language::text("正在下载：") + assetName);
    setBusy(true);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_downloadRetries = 0;
    m_downloadFallbackTried = false;
    // Fetch the small detached signature first; a stalled signature must not
    // make users wait for the large package only to discover a failure at 100%.
    startDownload(signatureUrl, m_downloadSignaturePath, true);
}

// 清除上次查询得到的可下载版本信息。
void UpgradeDialog::clearAvailableUpdate()
{
    m_availablePackageUrl = QUrl();
    m_availableSignatureUrl = QUrl();
    m_availablePackageFallbackUrl = QUrl();
    m_availableSignatureFallbackUrl = QUrl();
    m_availableAssetName.clear();
    m_availableVersion.clear();
    m_downloadButton->setVisible(false);
    m_downloadButton->setEnabled(false);
}

// 请求发布信息并启动查询超时处理。
void UpgradeDialog::startReleaseLookup()
{
    m_releaseMetadata.clear();
    m_downloadError.clear();
    m_downloadTimedOut = false;
    m_progress->setRange(0, 0);
    showStatus(Language::text("正在查询最新版本，也可选择本地升级包。"));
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

// 取消当前发布查询，释放网络请求。
void UpgradeDialog::cancelReleaseLookup()
{
    if (!m_checkingRelease) return;
    m_timeout.stop();
    if (m_reply) {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        disconnect(reply, nullptr, this, nullptr);
        reply->abort();
        reply->deleteLater();
    }
    if (m_versionComparison) {
        QProcess *comparison = m_versionComparison;
        m_versionComparison.clear();
        disconnect(comparison, nullptr, this, nullptr);
        if (comparison->state() == QProcess::NotRunning) {
            comparison->deleteLater();
        } else {
            connect(comparison, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    comparison, &QObject::deleteLater);
            connect(comparison, &QProcess::errorOccurred, comparison, [comparison](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) comparison->deleteLater();
            });
            connect(comparison, &QProcess::started, comparison, [comparison] { comparison->kill(); });
            comparison->kill();
        }
    }
    m_releaseMetadata.clear();
    clearAvailableUpdate();
    const bool automatic = m_automaticCheck;
    m_automaticCheck = false;
    finishReleaseCheck(Language::text("已暂停检查更新，可选择本地升级包。"));
    if (automatic) emit automaticCheckFinished(QString(), true);
}

// 结束版本查询并通知界面或后台检测器。
void UpgradeDialog::finishReleaseCheck(const QString &message, bool error)
{
    m_checkingRelease = false;
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    setBusy(false);
    showStatus(message, error);
    if (m_automaticCheck) {
        m_automaticCheck = false;
        emit automaticCheckFinished(m_availableVersion, error);
    }
}

// 分段读取发布元数据并限制数据大小。
void UpgradeDialog::readReleaseMetadata()
{
    if (!m_reply) return;
    m_releaseMetadata += m_reply->readAll();
    if (m_releaseMetadata.size() > kMaxReleaseMetadataBytes) {
        m_downloadError = Language::text("发布版本信息过大。");
        m_reply->abort();
        return;
    }
    m_timeout.start(60000);
}

// 解析发布资产，校验下载地址并比较 Debian 版本。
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
        finishReleaseCheck(Language::text("查询最新版本失败：") + failure, true);
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(m_releaseMetadata, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject() ||
        !document.object().value("assets").isArray()) {
        finishReleaseCheck(Language::text("最新发布版本信息无效，请稍后重试。"), true);
        return;
    }
    const QRegularExpression versionedAsset(
        QStringLiteral("^electricseeding_([0-9][A-Za-z0-9.+~:-]*)_arm64\\.deb$"));
    QHash<QString, QUrl> assets;
    QHash<QString, QUrl> apiAssets;
    QStringList versionedNames;
    for (const QJsonValue &value : document.object().value("assets").toArray()) {
        const QJsonObject asset = value.toObject();
        if (asset.value("state").toString() != "uploaded") continue;
        const QString name = asset.value("name").toString();
        assets.insert(name, QUrl(asset.value("browser_download_url").toString()));
        const QUrl apiUrl(asset.value("url").toString());
        if (officialReleaseAssetApi(apiUrl)) apiAssets.insert(name, apiUrl);
        if (versionedAsset.match(name).hasMatch()) versionedNames.append(name);
    }

    QString error;
    QString selectedName;
    if (versionedNames.size() > 1) {
        error = Language::text("最新发布中有多个 ARM64 升级包，请只保留一个版本的安装包。");
    } else if (versionedNames.size() == 1) {
        selectedName = versionedNames.first();
    } else if (assets.contains(QString::fromLatin1(kLegacyAssetName))) {
        selectedName = QString::fromLatin1(kLegacyAssetName);
    } else {
        error = Language::text("最新发布中没有找到 ARM64 升级包。");
    }
    const QUrl packageBrowserUrl = assets.value(selectedName);
    const QUrl signatureBrowserUrl = assets.value(selectedName + ".sig");
    if (error.isEmpty() && !assets.contains(selectedName + ".sig")) {
        error = Language::text("最新发布缺少对应的 .deb.sig 签名文件。");
    }
    if (error.isEmpty() &&
        (!packageBrowserUrl.isValid() || packageBrowserUrl.scheme() != "https" || packageBrowserUrl.host().isEmpty() ||
         !signatureBrowserUrl.isValid() || signatureBrowserUrl.scheme() != "https" || signatureBrowserUrl.host().isEmpty())) {
        error = Language::text("最新发布中的下载地址无效。");
    }
    if (!error.isEmpty()) {
        finishReleaseCheck(error, true);
        return;
    }
    const QUrl packageUrl = apiAssets.value(selectedName, packageBrowserUrl);
    const QUrl signatureUrl = apiAssets.value(selectedName + ".sig", signatureBrowserUrl);
    const QUrl packageFallback = packageUrl == packageBrowserUrl ? QUrl() : packageBrowserUrl;
    const QUrl signatureFallback = signatureUrl == signatureBrowserUrl ? QUrl() : signatureBrowserUrl;

    QString latestVersion = versionedAsset.match(selectedName).captured(1);
    if (latestVersion.isEmpty()) {
        latestVersion = document.object().value("tag_name").toString();
        if (latestVersion.startsWith('v', Qt::CaseInsensitive)) latestVersion.remove(0, 1);
    }
    const QRegularExpression validVersion(QStringLiteral("^[0-9][A-Za-z0-9.+~:-]*$"));
    if (latestVersion.size() > 128 || !validVersion.match(latestVersion).hasMatch()) {
        finishReleaseCheck(Language::text("无法识别最新发布的版本号，请检查发布标签和文件名。"), true);
        return;
    }
    // Do not block the control UI while comparing Debian package versions.
    QProcess *comparison = new QProcess(this);
    m_versionComparison = comparison;
    connect(comparison, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, comparison, latestVersion, packageUrl, signatureUrl, packageFallback, signatureFallback, selectedName]
            (int exitCode, QProcess::ExitStatus exitStatus) {
        m_versionComparison.clear();
        comparison->deleteLater();
        if (exitStatus != QProcess::NormalExit || (exitCode != 0 && exitCode != 1)) {
            finishReleaseCheck(Language::text("无法比较版本，请检查系统的软件包管理器。"), true);
        } else if (exitCode == 0) {
            m_availablePackageUrl = packageUrl;
            m_availableSignatureUrl = signatureUrl;
            m_availablePackageFallbackUrl = packageFallback;
            m_availableSignatureFallbackUrl = signatureFallback;
            m_availableAssetName = selectedName;
            m_availableVersion = latestVersion;
            m_downloadButton->setVisible(true);
            finishReleaseCheck(Language::text("发现新版本 %1，可点击“下载更新”。").arg(latestVersion));
        } else {
            finishReleaseCheck(Language::text("当前已是最新版本（%1）。").arg(m_installedVersion));
        }
    });
    connect(comparison, &QProcess::errorOccurred, this, [this, comparison](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            m_versionComparison.clear();
            comparison->deleteLater();
            finishReleaseCheck(Language::text("无法比较版本，请检查系统的软件包管理器。"), true);
        }
    });
    QTimer::singleShot(1500, comparison, [comparison] {
        if (comparison->state() != QProcess::NotRunning) comparison->kill();
    });
    comparison->start("/usr/bin/dpkg", {"--compare-versions", latestVersion, "gt", m_installedVersion});
}

// 创建文件下载请求；支持签名、安装包和恢复下载。
void UpgradeDialog::startDownload(const QUrl &url, const QString &path, bool signature, bool resume)
{
    m_currentDownloadUrl = url;
    m_currentDownloadPath = path;
    m_downloadingSignature = signature;
    const qint64 existingBytes = QFileInfo(path).size();
    const qint64 limit = signature ? kMaxSignatureBytes : kMaxPackageBytes;
    const bool canResume = resume && existingBytes > 0 && existingBytes <= limit && !m_resumeValidator.isEmpty();
    m_requestOffset = canResume ? existingBytes : 0;
    m_downloadedBytes = m_requestOffset;
    if (!canResume) m_resumeValidator.clear();
    m_responseChecked = false;
    m_expectedDownloadBytes = -1;
    m_downloadError.clear();
    m_downloadTimedOut = false;
    m_downloadApiMetadata = false;
    m_downloadElapsed.start();
    m_downloadFile.setFileName(path);
    const QIODevice::OpenMode mode = QIODevice::WriteOnly | (canResume ? QIODevice::Append : QIODevice::Truncate);
    if (!m_downloadFile.open(mode)) {
        m_downloadState = DownloadIdle;
        discardDownloadFiles();
        restorePreviousSelection();
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        setBusy(false);
        showStatus(Language::text("无法保存下载文件，请检查存储空间。"), true);
        return;
    }
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setRawHeader("User-Agent", "electricseeding-updater");
    request.setRawHeader("Accept-Encoding", "identity");
    if (canResume) {
        request.setRawHeader("Range", QByteArray("bytes=") + QByteArray::number(m_requestOffset) + '-');
        request.setRawHeader("If-Range", m_resumeValidator);
    }
    if (officialReleaseAssetApi(url)) {
        request.setRawHeader("Accept", "application/octet-stream");
        request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    }
    m_reply = m_network->get(request);
    m_reply->setReadBufferSize(512 * 1024);
    QNetworkReply *currentReply = m_reply;
    const bool assetApi = officialReleaseAssetApi(url);
    connect(currentReply, &QNetworkReply::metaDataChanged, this, [this, currentReply, assetApi] {
        if (m_reply != currentReply) return;
        const int status = currentReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status >= 200 && status < 300) {
            const QByteArray type = currentReply->rawHeader("Content-Type").toLower();
            if (assetApi && type.startsWith("application/json")) {
                m_downloadApiMetadata = true;
                m_downloadError = Language::text("下载接口返回了发布信息而不是文件");
                currentReply->abort();
                return;
            }
            if (prepareDownloadResponse()) m_timeout.start(kDownloadIdleTimeoutMs);
        }
    });
    connect(m_reply, &QNetworkReply::readyRead, this, &UpgradeDialog::readDownload);
    connect(m_reply, &QNetworkReply::finished, this, &UpgradeDialog::finishDownload);
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this, currentReply](qint64 received, qint64 total) {
        if (m_reply != currentReply || m_downloadingSignature || !m_responseChecked) return;
        if (total > 0) {
            const qint64 completed = m_requestOffset + received;
            const qint64 fullSize = m_requestOffset + total;
            m_progress->setRange(0, 100);
            // Full means both downloads completed, not merely the last byte reported.
            m_progress->setValue(static_cast<int>(qMin<qint64>(99, completed * 100 / fullSize)));
            const qint64 elapsed = m_downloadElapsed.elapsed();
            if (received > 0 && elapsed >= 500) {
                const double rate = double(received) * 1000.0 / double(elapsed) / 1024.0;
                showStatus(Language::text("正在下载升级包：%1 / %2 MB，平均 %3 KB/s")
                           .arg(completed / 1048576.0, 0, 'f', 1)
                           .arg(fullSize / 1048576.0, 0, 'f', 1)
                           .arg(rate, 0, 'f', 0));
            }
        } else {
            m_progress->setRange(0, 0);
        }
    });
    m_timeout.start(kDownloadConnectTimeoutMs);
    if (canResume) showStatus(signature ? Language::text("正在继续下载签名文件…") : Language::text("正在继续下载升级包…"));
    else if (resume && existingBytes > 0)
        showStatus(Language::text("服务器未提供可靠的续传标识，正在重新下载当前文件。"));
    else showStatus(signature ? Language::text("正在下载签名文件…") : Language::text("正在下载升级包…"));
}

// 检查 HTTP 状态及续传条件，避免将不匹配的数据拼接到旧文件。
// 续传必须匹配响应范围和校验标识；服务端不支持时从头下载。
bool UpgradeDialog::prepareDownloadResponse()
{
    if (!m_reply || m_responseChecked) return m_reply && m_responseChecked;
    const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 200 && status != 206) return false;
    const QByteArray etag = m_reply->rawHeader("ETag").trimmed();
    const bool strongEtag = etag.size() >= 2 && etag.startsWith('"') && etag.endsWith('"');
    const qint64 limit = m_downloadingSignature ? kMaxSignatureBytes : kMaxPackageBytes;
    auto reject = [this](const QString &reason) {
        m_downloadError = reason;
        m_reply->abort();
        return false;
    };
    if (status == 206) {
        static const QRegularExpression contentRange(QStringLiteral("^bytes ([0-9]+)-([0-9]+)/([0-9]+)$"));
        const auto match = contentRange.match(QString::fromLatin1(m_reply->rawHeader("Content-Range")));
        bool startOk = false, endOk = false, totalOk = false;
        const qint64 start = match.captured(1).toLongLong(&startOk);
        const qint64 end = match.captured(2).toLongLong(&endOk);
        const qint64 total = match.captured(3).toLongLong(&totalOk);
        if (m_requestOffset <= 0 || !match.hasMatch() || !startOk || !endOk || !totalOk ||
            start != m_requestOffset || end < start || total <= end || end != total - 1 || total > limit ||
            !strongEtag || etag != m_resumeValidator)
            return reject(Language::text("服务器返回的续传信息不一致，请重新下载。"));
        const QByteArray length = m_reply->rawHeader("Content-Length");
        if (!length.isEmpty()) {
            bool ok = false;
            const qint64 count = length.toLongLong(&ok);
            if (!ok || count != end - start + 1)
                return reject(Language::text("服务器返回的续传长度不一致，请重新下载。"));
        }
        m_expectedDownloadBytes = total;
    } else {
        if (m_requestOffset > 0) {
            // Some servers ignore Range/If-Range. Never append their full response.
            if (!m_downloadFile.resize(0) || !m_downloadFile.seek(0))
                return reject(Language::text("无法重新保存下载文件，请检查存储空间。"));
            m_requestOffset = 0;
            m_downloadedBytes = 0;
            m_progress->setRange(0, 100);
            m_progress->setValue(0);
            showStatus(Language::text("服务器不支持续传，正在重新下载当前文件。"));
        }
        m_resumeValidator = strongEtag ? etag : QByteArray();
        const QByteArray length = m_reply->rawHeader("Content-Length");
        if (!length.isEmpty()) {
            bool ok = false;
            const qint64 count = length.toLongLong(&ok);
            if (!ok || count < 0 || count > limit)
                return reject(Language::text("下载文件超过大小限制或长度无效。"));
            m_expectedDownloadBytes = count;
        }
    }
    m_responseChecked = true;
    return true;
}

// 将收到的网络数据写入临时文件并处理写入错误。
void UpgradeDialog::readDownload()
{
    if (!m_reply || !prepareDownloadResponse()) return;
    const QByteArray bytes = m_reply->readAll();
    if (bytes.isEmpty()) return;
    const qint64 limit = m_downloadingSignature ? kMaxSignatureBytes : kMaxPackageBytes;
    if (bytes.size() > limit - m_downloadedBytes ||
        (m_expectedDownloadBytes >= 0 && bytes.size() > m_expectedDownloadBytes - m_downloadedBytes)) {
        m_downloadError = Language::text("下载文件超过大小限制或服务器声明的长度。");
        m_reply->abort();
        return;
    }
    if (m_downloadFile.write(bytes) != bytes.size()) {
        m_downloadError = Language::text("写入下载文件失败，请检查存储空间。");
        m_reply->abort();
        return;
    }
    m_downloadedBytes += bytes.size();
    m_timeout.start(kDownloadIdleTimeoutMs);
}

// 处理下载完成、错误、重试和备用地址，以及签名到安装包的阶段切换。
void UpgradeDialog::finishDownload()
{
    if (!m_reply) return;
    if (m_downloadError.isEmpty() && m_reply->bytesAvailable() > 0) readDownload();
    if (!m_reply) return;
    m_timeout.stop();
    if (m_downloadFile.isOpen() && !m_downloadFile.flush() && m_downloadError.isEmpty())
        m_downloadError = Language::text("写入下载文件失败，请检查存储空间。");
    m_downloadFile.close();
    QNetworkReply *finished = m_reply;
    m_reply = nullptr;
    const int httpStatus = finished->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto networkError = finished->error();
    QString failure = m_downloadError.isEmpty() && networkError != QNetworkReply::NoError
        ? finished->errorString() : m_downloadError;
    finished->deleteLater();
    if (httpStatus == 416 && m_requestOffset > 0) {
        m_resumeValidator.clear();
        showStatus(Language::text("服务器无法继续传输，正在重新下载当前文件。"));
        startDownload(m_currentDownloadUrl, m_currentDownloadPath, m_downloadingSignature);
        return;
    }
    const bool incomplete = failure.isEmpty() && m_expectedDownloadBytes >= 0 &&
                            m_downloadedBytes != m_expectedDownloadBytes;
    if (incomplete) failure = Language::text("下载文件不完整");
    if (failure.isEmpty() && (!m_responseChecked || (httpStatus != 200 && httpStatus != 206)))
        failure = Language::text("服务器返回无效响应（HTTP %1）").arg(httpStatus);
    if (!failure.isEmpty() || m_downloadedBytes == 0) {
        const QUrl fallback = m_downloadingSignature ? m_downloadSignatureFallbackUrl
                                                      : m_downloadPackageFallbackUrl;
        const bool switchToFallback = !m_downloadFallbackTried && !fallback.isEmpty() &&
            (m_downloadError.isEmpty() || m_downloadTimedOut || m_downloadApiMetadata) &&
            m_downloadRetries < kMaximumDownloadRetries;
        const bool retryable = incomplete || m_downloadTimedOut ||
            (m_downloadError.isEmpty() && (retryableDownloadError(networkError, httpStatus) ||
                                           (networkError == QNetworkReply::NoError && m_downloadedBytes == 0)));
        if (switchToFallback || (retryable && m_downloadRetries < kMaximumDownloadRetries)) {
            ++m_downloadRetries;
            const int attempt = m_downloadRetries;
            const QUrl url = switchToFallback ? fallback : m_currentDownloadUrl;
            const QString path = m_currentDownloadPath;
            const bool signature = m_downloadingSignature;
            if (switchToFallback) m_downloadFallbackTried = true;
            // Automatic retry starts the current file afresh. Remember the new URL
            // so a pause during the retry delay cannot revive the old request.
            m_currentDownloadUrl = url;
            m_resumeValidator.clear();
            QFile::remove(path);
            if (!signature) m_progress->setValue(0);
            showStatus(QString(switchToFallback ? Language::text("下载%1中断，正在切换备用地址（%2/%3）…")
                                                : Language::text("下载%1中断，正在重试（%2/%3）…"))
                           .arg(signature ? Language::text("签名") : Language::text("升级包")).arg(attempt).arg(kMaximumDownloadRetries));
            const quint64 generation = m_downloadGeneration;
            QTimer::singleShot(attempt * 1000, this, [this, url, path, signature, attempt, generation] {
                if (m_downloadState == DownloadActive && generation == m_downloadGeneration &&
                    !m_reply && m_downloadRetries == attempt)
                    startDownload(url, path, signature);
            });
            return;
        }
        const QString phase = m_downloadingSignature ? Language::text("签名") : Language::text("升级包");
        m_downloadState = DownloadIdle;
        ++m_downloadGeneration;
        discardDownloadFiles();
        restorePreviousSelection();
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        setBusy(false);
        showStatus(Language::text("下载") + phase + Language::text("失败：") +
                   (failure.isEmpty() ? Language::text("文件为空") : failure), true);
        return;
    }
    if (m_downloadingSignature) {
        m_downloadRetries = 0;
        m_downloadFallbackTried = false;
        m_resumeValidator.clear();
        startDownload(m_downloadPackageUrl, m_downloadPackagePath, false);
        return;
    }
    m_packagePath = m_downloadPackagePath;
    m_signaturePath = m_downloadSignaturePath;
    m_previousPackagePath.clear();
    m_previousSignaturePath.clear();
    m_previousPackageLabel.clear();
    m_downloadState = DownloadIdle;
    ++m_downloadGeneration;
    m_packageLabel->setText(m_assetName.isEmpty() ? Language::text("已下载升级包和签名")
                                                : Language::text("已下载：") + m_assetName);
    m_progress->setRange(0, 100);
    m_progress->setValue(100);
    clearAvailableUpdate();
    setBusy(false);
    showStatus(Language::text("下载完成，点击“校验并安装”。"));
}

// 暂停当前下载并保留可恢复的数据。
void UpgradeDialog::pauseDownload()
{
    if (m_downloadState != DownloadActive) return;
    ++m_downloadGeneration;
    m_timeout.stop();
    if (m_reply) {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        disconnect(reply, nullptr, this, nullptr);
        reply->abort();
        reply->deleteLater();
    }
    if (m_downloadFile.isOpen() && !m_downloadFile.flush()) {
        stopDownload();
        showStatus(Language::text("保存下载进度失败，请检查存储空间。"), true);
        return;
    }
    m_downloadFile.close();
    m_downloadState = DownloadPaused;
    if (m_progress->maximum() == 0) {
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
    }
    setBusy(true);
    showStatus(Language::text("下载已暂停，可继续下载、停止下载或选择本地文件。"));
}

// 使用保存的下载信息恢复下载。
void UpgradeDialog::resumeDownload()
{
    if (m_downloadState != DownloadPaused) return;
    m_downloadState = DownloadActive;
    ++m_downloadGeneration;
    setBusy(true);
    startDownload(m_currentDownloadUrl, m_currentDownloadPath, m_downloadingSignature, true);
}

// 停止下载并清理此次下载状态。
void UpgradeDialog::stopDownload()
{
    if (m_downloadState == DownloadIdle) return;
    ++m_downloadGeneration;
    m_timeout.stop();
    if (m_reply) {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        disconnect(reply, nullptr, this, nullptr);
        reply->abort();
        reply->deleteLater();
    }
    m_downloadFile.close();
    m_downloadState = DownloadIdle;
    discardDownloadFiles();
    restorePreviousSelection();
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    setBusy(false);
    showStatus(Language::text("下载已停止，可选择本地文件或重新下载。"));
}

// 清除本次下载的临时文件。
void UpgradeDialog::discardDownloadFiles()
{
    // Only delete the paths created for this download; never the selected local file.
    if (!m_downloadPackagePath.isEmpty()) QFile::remove(m_downloadPackagePath);
    if (!m_downloadSignaturePath.isEmpty()) QFile::remove(m_downloadSignaturePath);
    m_downloadPackagePath.clear();
    m_downloadSignaturePath.clear();
    m_resumeValidator.clear();
}

// 下载取消或失败后恢复之前选择的本地文件。
void UpgradeDialog::restorePreviousSelection()
{
    m_packagePath = m_previousPackagePath;
    m_signaturePath = m_previousSignaturePath;
    m_packageLabel->setText(m_packagePath.isEmpty() ? Language::text("尚未选择升级包")
                                                    : m_previousPackageLabel);
    m_previousPackagePath.clear();
    m_previousSignaturePath.clear();
    m_previousPackageLabel.clear();
}

// 判断文件是否属于下载流程的临时文件。
bool UpgradeDialog::isTemporaryDownload(const QString &path) const
{
    if (path.isEmpty() || !m_tempDirectory.isValid()) return false;
    const QString base = QDir(m_tempDirectory.path()).canonicalPath();
    const QFileInfo info(path);
    const QString actual = info.canonicalFilePath().isEmpty() ? info.absoluteFilePath() : info.canonicalFilePath();
    return !base.isEmpty() && actual.startsWith(base + QDir::separator());
}

// 检查机器状态并向特权安装服务提交升级请求。
// 界面提交路径和安全状态；签名、版本及架构由特权安装服务核验。
void UpgradeDialog::beginInstall()
{
    if (m_busy || m_packagePath.isEmpty()) return;
    if (m_controllerSession && m_controllerSession->active()) {
        showStatus(Language::text("升级传输进行中，请等待结果。"), true);
        return;
    }
    if (m_isMachineWorking && m_isMachineWorking()) {
        showStatus(Language::text("设备仍在作业或行驶，请停机后再升级。"), true);
        return;
    }
    const auto answer = QMessageBox::question(this, Language::text("确认 APP 升级"),
        Language::text("升级会关闭 APP 并暂时中断控制器通信，安装后将尝试重新打开。"
        "请确认设备已安全停机、供电稳定，安装期间不要断电。\n\n确定继续吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes) return;
    if (m_controllerSession && m_controllerSession->active()) {
        showStatus(Language::text("升级传输进行中，请等待结果。"), true);
        return;
    }
    m_serviceBuffer.clear();
    setBusy(true);
    showStatus(Language::text("正在验证升级包，请稍候…"));
    m_socket.abort();
    m_socket.connectToServer(kUpdateSocket);
    m_timeout.start(120000);
}

// 读取安装服务应答，并在请求被接受后处理 APP 退出。
void UpgradeDialog::handleServiceReply()
{
    m_serviceBuffer += m_socket.readAll();
    if (m_serviceBuffer.size() > 16384) {
        m_socket.abort();
        m_timeout.stop();
        setBusy(false);
        showStatus(Language::text("升级服务返回的数据无效。"), true);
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
        showStatus(Language::text("升级服务返回的数据无效。"), true);
        return;
    }
    const QJsonObject data = response.object();
    if (!data.value("ok").toBool()) {
        m_socket.disconnectFromServer();
        setBusy(false);
        showStatus(Language::serviceMessage(data.value("message").toString(Language::text("升级包校验失败。"))), true);
        return;
    }
    showStatus(Language::text("校验通过，正在关闭 APP 并安装，请勿断电。"));
    m_socket.disconnectFromServer();
    emit installStarted();
}
