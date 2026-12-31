// 模块说明：主控、分控固件选择、检查、转换与 CAN 升级操作界面。
#include "language.h"
#include "controllerfirmwaredialog.h"
#include "controllerotasession.h"
#include "firmwareimage.h"

#include <QCloseEvent>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QVBoxLayout>

namespace {
const qint64 kMaximumHexBytes = 16 * 1024 * 1024;
}

// 创建固件升级界面，连接文件选择、传输进度和升级会话。
ControllerFirmwareDialog::ControllerFirmwareDialog(Target target, QWidget *parent,
                                                   ControllerOtaSession *session,
                                                   const std::function<QString()> &readiness)
    : QDialog(parent), m_target(target), m_session(session), m_readiness(readiness)
{
    const QString name = target == MainController ? Language::text("主控") : Language::text("分控");
    setWindowTitle(name + Language::text("固件升级"));
    setObjectName("controllerFirmwareDialog");
    // 阻止在固件传输期间操作 APP 的其他窗口。
    setWindowModality(Qt::ApplicationModal);
    setWindowFlags(windowFlags() & ~Qt::WindowMinimizeButtonHint & ~Qt::WindowMaximizeButtonHint);
    setFixedSize(QSize(800, 700));
    setStyleSheet(
        "#controllerFirmwareDialog { background: #F3F7FA; }"
        "QLabel { color: #263A4A; font-family: MiSans; font-size: 16px; }"
        "QLabel#controllerFirmwareHeading { color: #18344B; font-size: 25px; font-weight: 600; }"
        "QWidget#controllerFirmwareCard { background: white; border: 1px solid #DFE8EF; border-radius: 14px; }"
        "QPushButton { background: #EAF3F9; color: #267AB5; border: 1px solid #CDE2F0; border-radius: 8px; padding: 9px 14px; font-size: 16px; }"
        "QPushButton:pressed { background: #BBDCF0; }"
        "QPushButton:disabled { background: #F0F2F4; color: #9CAAB3; border-color: #E1E7EA; }"
        "QProgressBar { border: none; border-radius: 5px; background: #E9F0F4; height: 10px; }"
        "QProgressBar::chunk { border-radius: 5px; background: #2E89C9; }"
        "QPlainTextEdit#controllerResponseTrace { background: #142B39; color: #E4F2F8; border: 1px solid #294A5C; border-radius: 8px; padding: 8px; font-size: 14px; selection-background-color: #287BAA; }"
        "QPlainTextEdit#controllerResponseTrace QScrollBar:vertical { width: 20px; }");

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(28, 24, 28, 24);
    outer->setSpacing(14);
    QHBoxLayout *headingRow = new QHBoxLayout;
    QLabel *heading = new QLabel(name + Language::text("固件升级"), this);
    heading->setObjectName("controllerFirmwareHeading");
    headingRow->addWidget(heading);
    headingRow->addStretch();
    m_transferLockHint = new QLabel(Language::text("升级中，请等待结果"), this);
    m_transferLockHint->setObjectName("controllerTransferLockHint");
    m_transferLockHint->setStyleSheet("color: #B66C12; font-size: 14px; font-weight: 600;");
    m_transferLockHint->setVisible(false);
    headingRow->addWidget(m_transferLockHint);
    m_closeButton = new QPushButton(Language::text("关闭"), this);
    m_closeButton->setObjectName("closeControllerUpgradeButton");
    connect(m_closeButton, &QPushButton::clicked, this, &ControllerFirmwareDialog::reject);
    headingRow->addWidget(m_closeButton);
    outer->addLayout(headingRow);

    QWidget *card = new QWidget(this);
    card->setObjectName("controllerFirmwareCard");
    QVBoxLayout *layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);
    QLabel *intro = new QLabel(Language::text("请选择") + name + Language::text("专用的 HEX 固件文件。"), card);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    QHBoxLayout *fileRow = new QHBoxLayout;
    m_chooseButton = new QPushButton(Language::text("选择本地文件"), card);
    m_chooseButton->setObjectName("selectControllerHexButton");
    connect(m_chooseButton, &QPushButton::clicked, this, [this] { chooseFile(); });
    fileRow->addWidget(m_chooseButton);
    m_fileLabel = new QLabel(Language::text("尚未选择固件"), card);
    m_fileLabel->setObjectName("controllerHexFileLabel");
    m_fileLabel->setTextFormat(Qt::PlainText);
    m_fileLabel->setWordWrap(true);
    fileRow->addWidget(m_fileLabel, 1);
    layout->addLayout(fileRow);

    m_detailsLabel = new QLabel(Language::text("文件检查结果将在此显示。"), card);
    m_detailsLabel->setObjectName("controllerHexDetailsLabel");
    m_detailsLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_detailsLabel->setWordWrap(true);
    m_detailsLabel->setMinimumHeight(122);
    layout->addWidget(m_detailsLabel, 1);
    m_progress = new QProgressBar(card);
    m_progress->setObjectName("controllerFirmwareProgress");
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setTextVisible(false);
    QHBoxLayout *progressRow = new QHBoxLayout;
    progressRow->addWidget(m_progress, 1);
    m_percentLabel = new QLabel("0%", card);
    m_percentLabel->setFixedWidth(50);
    m_percentLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_percentLabel->setStyleSheet("color: #3F6D80; font-size: 14px;");
    progressRow->addWidget(m_percentLabel);
    layout->addLayout(progressRow);
    m_statusLabel = new QLabel(Language::text("请选择") + name + Language::text(" HEX 文件。"), card);
    m_statusLabel->setObjectName("controllerFirmwareStatusLabel");
    m_statusLabel->setWordWrap(true);
    layout->addWidget(m_statusLabel);
    {
        QLabel *traceHeading = new QLabel(QStringLiteral("Data reports"), card);
        traceHeading->setStyleSheet("color: #315C72; font-size: 14px; font-weight: 600;");
        layout->addWidget(traceHeading);
        m_responseTraceView = new QPlainTextEdit(card);
        m_responseTraceView->setObjectName("controllerResponseTrace");
        m_responseTraceView->setReadOnly(true);
        m_responseTraceView->setMaximumBlockCount(1200);
        m_responseTraceView->setMinimumHeight(130);
        m_responseTraceView->setPlaceholderText(QStringLiteral("Waiting for data reports..."));
        layout->addWidget(m_responseTraceView, 1);
    }
    QHBoxLayout *actions = new QHBoxLayout;
    m_exportButton = new QPushButton(Language::text("导出 BIN"), card);
    m_exportButton->setObjectName("exportControllerBinButton");
    m_exportButton->setEnabled(false);
    connect(m_exportButton, &QPushButton::clicked, this, [this] { exportBinary(); });
    actions->addWidget(m_exportButton);
    actions->addStretch();
    m_startButton = new QPushButton(Language::text("开始升级"), card);
    m_startButton->setObjectName("startControllerUpgradeButton");
    m_startButton->setEnabled(false);
    connect(m_startButton, &QPushButton::clicked, this, [this] { beginUpgrade(); });
    actions->addWidget(m_startButton);
    layout->addLayout(actions);
    outer->addWidget(card, 1);
    if (m_session) {
        if (m_responseTraceView) {
            connect(m_session, &ControllerOtaSession::responseTraceBatch, this, [this](const QString &messages) {
                appendResponseTrace(messages);
            });
        }
        connect(m_session, &ControllerOtaSession::statusChanged, this, [this](const QString &status) {
            m_statusLabel->setText(status);
            updateControls();
        });
        connect(m_session, &ControllerOtaSession::progressChanged, this, [this](int written, int total) {
            const int percent = total > 0 ? int((qint64(written) * 100) / total) : 0;
            m_progress->setValue(percent);
            m_percentLabel->setText(QString::number(percent) + "%");
        });
        connect(m_session, &ControllerOtaSession::transferFinished, this,
                [this](bool accepted, const QString &message) {
            m_transferCompleted = accepted;
            const QString acceptedMessage = m_target == MainController
                ? Language::text("传输完成；请等待并核实主控状态和实际固件版本。")
                : Language::text("主控已接收分控固件；分发和各分控升级结果请逐一核实。");
            m_statusLabel->setText(accepted ? acceptedMessage : message);
            if (m_responseTraceView)
                appendResponseTrace(accepted ? QStringLiteral("Transfer complete. Verify controller.")
                                             : QStringLiteral("Transfer stopped."));
            updateControls();
        });
    }
    if (m_session && m_session->distributionPending())
        m_statusLabel->setText(Language::text("上次分控分发状态未确认；新升级前请先核实各分控。"));
    updateControls();
}

void ControllerFirmwareDialog::appendResponseTrace(const QString &message)
{
    if (!m_responseTraceView) return;
    QScrollBar *scroll = m_responseTraceView->verticalScrollBar();
    const int previous = scroll->value();
    const bool atBottom = previous >= scroll->maximum() - 2;
    m_responseTraceView->appendPlainText(message);
    if (!atBottom) scroll->setValue(previous);
}

// 选择本地 HEX 固件并交给解析流程。
void ControllerFirmwareDialog::chooseFile()
{
    const QString path = QFileDialog::getOpenFileName(this, Language::text("选择固件文件"), QString(),
        Language::text("HEX 固件 (*.hex *.HEX);;所有文件 (*)"), nullptr,
        Language::englishFlag() ? QFileDialog::Options(QFileDialog::DontUseNativeDialog) : QFileDialog::Options());
    if (!path.isEmpty()) loadHex(path);
}

// 读取并验证 HEX，按目标生成内存中的 BIN 和固件标识。
bool ControllerFirmwareDialog::loadHex(const QString &path)
{
    if (m_session && m_session->active()) return false;
    m_transferCompleted = false;
    m_prepared = ControllerFirmware::Prepared();
    m_hexPath.clear();
    m_progress->setValue(0);
    m_percentLabel->setText("0%");
    updateControls();
    m_fileLabel->setText(QFileInfo(path).fileName());
    m_detailsLabel->setText(Language::text("文件检查未通过。"));
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > kMaximumHexBytes) {
        m_statusLabel->setText(Language::text("无法读取文件，或文件超过大小限制。"));
        return false;
    }
    const QByteArray text = file.read(kMaximumHexBytes + 1);
    if (file.error() != QFileDevice::NoError || text.size() > kMaximumHexBytes) {
        m_statusLabel->setText(Language::text("读取固件失败，或文件超过大小限制。"));
        return false;
    }
    FirmwareImage image;
    QString error;
    if (!FirmwareImage::parseIntelHex(text, &image, &error)) {
        m_statusLabel->setText(Language::text("HEX 文件检查失败：") + error);
        return false;
    }
    const int count = image.segments().size();
    QStringList lines;
    lines << Language::text("已通过 HEX 格式与记录校验：%1 字节，%2 个地址段。")
                 .arg(image.byteCount()).arg(count);
    for (int i = 0; i < qMin(count, 5); ++i) {
        const auto &segment = image.segments()[i];
        const quint64 last = quint64(segment.address) + quint64(segment.bytes.size()) - 1;
        lines << QString("0x%1 — 0x%2")
                     .arg(quint64(segment.address), 8, 16, QLatin1Char('0'))
                     .arg(last, 8, 16, QLatin1Char('0')).toUpper();
    }
    if (count > 5) lines << Language::text("其余 %1 个地址段未显示。").arg(count - 5);
    ControllerFirmware::Prepared prepared;
    const auto target = m_target == MainController ? ControllerFirmware::Main : ControllerFirmware::Sub;
    if (ControllerFirmware::prepare(target, image, &prepared, &error)) {
        m_prepared = prepared;
        m_hexPath = path;
        m_exportButton->setEnabled(true);
        lines << Language::text("转换后：%1 字节    版本标识：%2")
                     .arg(prepared.binary.size()).arg(QString::fromLatin1(prepared.version));
        m_statusLabel->setText(m_session ? Language::text("HEX 已转换，请确认固件来源及设备型号后升级。") :
                                           Language::text("HEX 已转换；当前 CAN 升级通道不可用。"));
    } else {
        m_statusLabel->setText(Language::text("暂不能转换：") + error + Language::text("；该文件不能用于升级。"));
    }
    m_detailsLabel->setText(lines.join('\n'));
    updateControls();
    return true;
}

// 将已转换的二进制数据写入指定文件。
bool ControllerFirmwareDialog::saveConvertedBinary(const QString &path, QString *error) const
{
    if (m_prepared.binary.isEmpty()) {
        if (error) *error = Language::text("当前没有可导出的 BIN");
        return false;
    }
    const QFileInfo source(m_hexPath), destination(path);
    if (destination.absoluteFilePath() == source.absoluteFilePath() ||
        (!destination.canonicalFilePath().isEmpty() && destination.canonicalFilePath() == source.canonicalFilePath())) {
        if (error) *error = Language::text("BIN 保存路径不能覆盖源 HEX 文件");
        return false;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(m_prepared.binary) != m_prepared.binary.size() || !file.commit()) {
        if (error) *error = Language::text("保存 BIN 失败：") + file.errorString();
        return false;
    }
    if (error) error->clear();
    return true;
}

// 可选地导出 BIN；正常升级不要求先手动导出。
void ControllerFirmwareDialog::exportBinary()
{
    const QFileInfo source(m_hexPath);
    const QString suggested = source.dir().filePath(source.completeBaseName() + "-converted.bin");
    const QString path = QFileDialog::getSaveFileName(this, Language::text("导出 BIN"), suggested,
        Language::text("BIN 固件 (*.bin)"), nullptr,
        Language::englishFlag() ? QFileDialog::Options(QFileDialog::DontUseNativeDialog) : QFileDialog::Options());
    if (path.isEmpty()) return;
    QString error;
    m_statusLabel->setText(saveConvertedBinary(path, &error) ? Language::text("BIN 已导出：") + QFileInfo(path).fileName() : error);
}

// 根据文件和传输状态刷新可用操作。
void ControllerFirmwareDialog::updateControls()
{
    const bool busy = m_session && m_session->active();
    m_transferLockHint->setVisible(busy);
    m_chooseButton->setEnabled(!busy);
    m_closeButton->setEnabled(!busy);
    m_exportButton->setEnabled(!busy && !m_prepared.binary.isEmpty());
    m_startButton->setEnabled(!busy && m_session &&
                              m_readiness && !m_prepared.binary.isEmpty() && !m_transferCompleted);
}

// 检查升级条件并启动对应控制器的 CAN 传输。
void ControllerFirmwareDialog::beginUpgrade()
{
    if (!m_session || m_session->active() || m_prepared.binary.isEmpty() || !m_readiness) return;
    QString reason = m_readiness();
    if (!reason.isEmpty()) { m_statusLabel->setText(reason); return; }
    if (m_session->distributionPending()) {
        QMessageBox pending(QMessageBox::Warning, Language::text("确认分控分发状态"),
            Language::text("上次分控固件已发送结束指令，主控可能仍在向分控分发。\n\n"
            "请先逐一核实分发已停止；确认之前不要开始新的主控或分控升级。"),
            QMessageBox::NoButton, this);
        QPushButton *checked = pending.addButton(Language::text("已核实，继续"), QMessageBox::AcceptRole);
        QPushButton *cancelPending = pending.addButton(Language::text("取消"), QMessageBox::RejectRole);
        pending.setDefaultButton(cancelPending);
        pending.exec();
        if (pending.clickedButton() != checked || !m_session) return;
        QString error;
        if (!m_session->confirmDistributionStopped(&error)) {
            m_statusLabel->setText(error);
            return;
        }
        reason = m_readiness();
        if (!reason.isEmpty()) { m_statusLabel->setText(reason); return; }
    }
    const QString name = m_target == MainController ? Language::text("主控") : Language::text("分控");
    const QString delivery = m_target == SubControllers
        ? Language::text("\n主控接收后会向分控分发，完成情况需逐一核实。") : QString();
    QMessageBox question(QMessageBox::Question, Language::text("确认") + name + Language::text("升级"),
        Language::text("请确认固件适用于 FSE100 %1，车辆已停稳、所有电机停止，且供电稳定。\n\n"
                "版本标识：%2\n升级期间请保持设备供电和 CAN 连接。%3")
            .arg(name, QString::fromLatin1(m_prepared.version), delivery),
        QMessageBox::NoButton, this);
    QPushButton *confirm = question.addButton(Language::text("确认升级"), QMessageBox::AcceptRole);
    QPushButton *cancel = question.addButton(Language::text("取消"), QMessageBox::RejectRole);
    question.setDefaultButton(cancel);
    question.exec();
    if (question.clickedButton() != confirm) return;
    if (!m_session || m_session->active()) return;
    reason = m_readiness();
    if (!reason.isEmpty()) { m_statusLabel->setText(reason); return; }
    QString error;
    const auto target = m_target == MainController ? ControllerOtaProtocol::MainController
                                                    : ControllerOtaProtocol::SubControllers;
    if (m_responseTraceView) m_responseTraceView->clear();
    if (!m_session->start(target, m_prepared.binary,
                          m_prepared.version, &error)) m_statusLabel->setText(error);
    updateControls();
}

// 拦截 accept()/done() 等可能绕过关闭按钮的退出方式。
void ControllerFirmwareDialog::done(int result)
{
    if (m_session && m_session->active()) {
        m_statusLabel->setText(Language::text("升级传输进行中，请等待结果。"));
        return;
    }
    QDialog::done(result);
}

// 处理关闭请求，避免界面关闭时忽略正在进行的传输。
void ControllerFirmwareDialog::reject()
{
    if (m_session && m_session->active()) {
        m_statusLabel->setText(Language::text("升级传输进行中，请等待结果。"));
        return;
    }
    QDialog::reject();
}

// 传输过程中阻止关闭窗口，等待升级会话结束。
void ControllerFirmwareDialog::closeEvent(QCloseEvent *event)
{
    if (m_session && m_session->active()) {
        m_statusLabel->setText(Language::text("升级传输进行中，请等待结果。"));
        event->ignore();
        return;
    }
    QDialog::closeEvent(event);
}
