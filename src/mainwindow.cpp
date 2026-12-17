#include "mainwindow.h"

#include "profile.h"
#include "democontrolpanel.h"
#include "faultdetailpage.h"
#include "infodetailpage.h"
#include "maincontentwidget.h"
#include "parameterpage.h"
#include "plantspacingdetailpage.h"
#include "seedfilldetailpage.h"
#include "settingsdetailpage.h"
#include "sidebar.h"
#include "sidedetailpanel.h"
#include "speeddetailpage.h"
#include "titlebar.h"

#include <QAbstractAnimation>
#include <QApplication>
#include <QColor>
#include <QCloseEvent>
#include <QDialog>
#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QMetaObject>
#include <QMouseEvent>
#include <QPainter>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QTouchEvent>
#include <QVBoxLayout>
#include <QWidget>
#include <QtEndian>

#include <spdlog/spdlog.h>

namespace {

// 保存结果弹窗自行绘制圆角边框，统一各设置页的提示样式。
class SaveResultDialog : public QDialog
{
public:
    explicit SaveResultDialog(QWidget *parent)
        : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint)
    {
        setAttribute(Qt::WA_TranslucentBackground);
        setFixedWidth(280);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor(0, 0, 0, 38), 1.0));
        painter.setBrush(Qt::white);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12.0, 12.0);
    }
};

void showSaveResult(QWidget *parent, const QString &title, const QString &message)
{
    SaveResultDialog dialog(parent);
    dialog.setWindowTitle(title);
    QVBoxLayout *contentLayout = new QVBoxLayout(&dialog);
    contentLayout->setContentsMargins(20, 20, 20, 20);
    contentLayout->setSpacing(16);
    QLabel *messageLabel = new QLabel(message, &dialog);
    messageLabel->setAlignment(Qt::AlignCenter);
    messageLabel->setWordWrap(true);
    messageLabel->setMinimumHeight(32);
    messageLabel->setStyleSheet(
        "background: transparent; border: none; color: #111111;"
        "font-family: MiSans; font-size: 20px; font-weight: 450;");
    contentLayout->addWidget(messageLabel);
    QPushButton *confirmButton = new QPushButton("确定", &dialog);
    confirmButton->setFixedSize(104, 44);
    confirmButton->setDefault(true);
    confirmButton->setCursor(Qt::PointingHandCursor);
    confirmButton->setStyleSheet(
        "QPushButton { background-color: #2E89C9; color: white; border: none;"
        "border-radius: 8px; font-family: MiSans; font-size: 18px; font-weight: 450; }"
        "QPushButton:hover { background-color: #267AB5; }"
        "QPushButton:pressed { background-color: #206A9E; }");
    contentLayout->addWidget(confirmButton, 0, Qt::AlignHCenter);
    QObject::connect(confirmButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

double rowSpacingMeters(double widthMeters, int rowCount)
{
    // 行距(米) = 宽幅(米) / 行数。
    if (rowCount <= 1) {
        return widthMeters;
    }
    return widthMeters / rowCount;
}

constexpr double kSquareMetersPerMu = 2000.0 / 3.0;

double theoreticalSeedsPerMu(double rowSpacing, double plantSpacing)
{
    // 理论粒数(粒/亩) = 666.6667(平方米/亩) / [行距(米) * 株距(米)]。
    if (rowSpacing <= 0.0 || plantSpacing <= 0.0) {
        return 0.0;
    }
    return kSquareMetersPerMu / (rowSpacing * plantSpacing);
}

// 参数页及其面板各有一组偏移位置，用作入场和退场动画的端点。
const QRect kHomeContentGeometry(96, 48, 1184, 752);
const QRect kParameterPageGeometry(0, 48, 1280, 752);
const QRect kParameterPageOffsetGeometry(0, 56, 1280, 752);
const QRect kParameterPanelGeometry(904, 0, 376, 752);
const QRect kParameterPanelOffsetGeometry(924, 0, 376, 752);

// INI 使用比较符号，轨迹组件用 0、1、2 分别表示大于、小于、等于。
int comparisonFromText(const QString &operation)
{
    if (operation == "<") {
        return 1;
    }
    if (operation == "=") {
        return 2;
    }
    return 0;
}

QString textFromComparison(int comparison)
{
    if (comparison == 1) {
        return "<";
    }
    if (comparison == 2) {
        return "=";
    }
    return ">";
}

QVector<TrajectoryColorRule> defaultTrajectoryRules()
{
    QVector<TrajectoryColorRule> rules;
    rules.append(TrajectoryColorRule(QColor("#00C817"), 1, 2));
    rules.append(TrajectoryColorRule(QColor("#FCB529"), 1, 0));
    rules.append(TrajectoryColorRule(QColor("#EB292F"), 1, 1));
    return rules;
}

QVector<TrajectoryColorRule> loadTrajectoryRules(Profile *profile)
{
    if (profile == nullptr) {
        return defaultTrajectoryRules();
    }

    QVector<TrajectoryColorRule> rules;

    // Format:
    // [rule]
    // count = 3
    // 0 = #00C817,=,1
    // 1 = #FCB529,>,1
    // 2 = #EB292F,<,1
    // 按配置顺序加载有效条目。配置缺失或所有条目无效时，使用内置规则。
    const int ruleCount = qBound(0, profile->get_int("rule", "count", 0), 64);
    for (int index = 0; index < ruleCount; ++index) {
        const std::string key = std::to_string(index);
        const QString encoded = QString::fromStdString(
            profile->get_string("rule", key, ""));
        const QStringList parts = encoded.split(',', Qt::SkipEmptyParts);
        if (parts.size() < 3) {
            continue;
        }

        const QColor color(parts[0].trimmed());
        if (!color.isValid()) {
            continue;
        }

        const QString operation = parts[1].trimmed();
        bool valueOk = false;
        const int value = parts[2].trimmed().toInt(&valueOk);
        if (!valueOk) {
            continue;
        }
        rules.append(TrajectoryColorRule(color, value, comparisonFromText(operation)));
    }

    if (rules.isEmpty()) {
        return defaultTrajectoryRules();
    }

    // Migrate the former percentage defaults; preserve user-defined rules and their order.
    if (rules.size() == 3 && rules[0].value == 93 && rules[1].value == 85
        && rules[2].value == 0 && rules[0].comparison == 0
        && rules[1].comparison == 0 && rules[2].comparison == 0
        && rules[0].color == QColor("#00C817") && rules[1].color == QColor("#FCB529")
        && rules[2].color == QColor("#EB292F")) {
        return defaultTrajectoryRules();
    }
    return rules;
}

// 停机轨迹使用固定灰色，沿用原有的配置加载接口。
QColor loadShutdownColor(Profile *profile)
{
    Q_UNUSED(profile);
    return QColor("#9DA2A8");
}

void saveTrajectoryRules(Profile *profile,
                        const QVector<TrajectoryColorRule> &rules,
                        const QColor &shutdownColor)
{
    if (profile == nullptr) {
        return;
    }

    // Remove old keys from [trajectory].
    const std::vector<std::string> trajectoryKeys = profile->get_keys("trajectory");
    for (std::size_t i = 0; i < trajectoryKeys.size(); ++i) {
        const std::string &key = trajectoryKeys[i];
        if (key == "ruleCount" || key == "shutdownColor" || key.find("rule") == 0) {
            profile->remove_key("trajectory", key);
        }
    }

    // Rewrite [rule] section in count + indexed entry format.
    profile->remove_section("rule");
    profile->set_int("rule", "count", rules.size());
    for (int index = 0; index < rules.size(); ++index) {
        const TrajectoryColorRule &rule = rules[index];
        const std::string id = std::to_string(index);
        const QString encoded = rule.color.name(QColor::HexRgb).toUpper()
                                + ","
                                + textFromComparison(rule.comparison)
                                + ","
                                + QString::number(rule.value);
        profile->set_string(
            "rule", id, encoded.toStdString());
    }
    Q_UNUSED(shutdownColor);
}

QPropertyAnimation *makeGeometryAnimation(QWidget *target,
                                          const QRect &start,
                                          const QRect &end,
                                          int duration,
                                          QObject *parent)
{
    QPropertyAnimation *animation = new QPropertyAnimation(target, "geometry", parent);
    animation->setDuration(duration);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    animation->setStartValue(start);
    animation->setEndValue(end);
    return animation;
}

QPropertyAnimation *makeOpacityAnimation(QWidget *target,
                                         qreal start,
                                         qreal end,
                                         int duration,
                                         QObject *parent)
{
    QGraphicsOpacityEffect *effect = qobject_cast<QGraphicsOpacityEffect *>(target->graphicsEffect());
    if (effect == nullptr) {
        effect = new QGraphicsOpacityEffect(target);
        target->setGraphicsEffect(effect);
    }
    effect->setEnabled(true);
    effect->setOpacity(start);

    QPropertyAnimation *animation = new QPropertyAnimation(effect, "opacity", parent);
    animation->setDuration(duration);
    animation->setEasingCurve(QEasingCurve::OutCubic);
    animation->setStartValue(start);
    animation->setEndValue(end);
    return animation;
}

qreal currentOpacity(QWidget *target, qreal fallback)
{
    QGraphicsOpacityEffect *effect = qobject_cast<QGraphicsOpacityEffect *>(target->graphicsEffect());
    return effect != nullptr && effect->isEnabled() ? effect->opacity() : fallback;
}

void resetOpacity(QWidget *target)
{
    QGraphicsOpacityEffect *effect = qobject_cast<QGraphicsOpacityEffect *>(target->graphicsEffect());
    if (effect == nullptr) {
        return;
    }

    // 动画结束后恢复正常绘制，后续切换仍可复用该透明度效果。
    effect->setOpacity(1.0);
    effect->setEnabled(false);
}

} // namespace

MainWindow::MainWindow(Profile *profile,
                        const QString &configFilePath,
                        QWidget *parent, const char *canInterface)
    : QMainWindow(parent),
    m_profile(profile),
    m_configFilePath(configFilePath),
    m_titleBar(nullptr),
    m_sidebar(nullptr),
    m_content(nullptr),
    m_infoPage(nullptr),
    m_faultPage(nullptr),
    m_seedFillPage(nullptr),
    m_plantSpacingPage(nullptr),
    m_speedPage(nullptr),
    m_sideDetailPanel(nullptr),
    m_parameterPage(nullptr),
    m_detailPageIndexes(8, -1),
    m_pageAnimation(nullptr),
    m_panelAnimation(nullptr),
    m_controllerSpeedKmh(-1.0),
    m_appliedWidthCm(480),
    m_appliedRowCount(8),
    m_appliedSpacingTenthsCm(200),
    m_appliedHolesPerRotation(24)
{
    setWindowTitle("electricseeding");
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    setFixedSize(1280, 800);

    QWidget *central = new QWidget(this);
    central->setFixedSize(1280, 800);
    setCentralWidget(central);

    m_titleBar = new TitleBar(central);
    m_sidebar = new Sidebar(central);
    m_content = new MainContentWidget(central);
    m_sideDetailPanel = new SideDetailPanel(central);
    m_parameterPage = new ParameterPage(central);
    // 读取本地播种参数作为启动值，并将配置中的数值限制在界面和协议支持的范围内。
    if (m_profile != nullptr) {
        m_parameterPage->setParameters(
            qBound(1, m_profile->get_int("seeding", "widthCm", 480), 9999),
            qBound(1, m_profile->get_int("seeding", "rowCount", 8), 18),
            qBound(1, m_profile->get_int("seeding", "spacingTenthsCm", 200), 65535),
            qBound(1, m_profile->get_int("seeding", "holesPerRotation", 24), 65535));
        // 系数缓存保存上次设置值。0x7F 表示本地没有记录。
        for (int row = 1; row <= 18; ++row) {
            const int percent = m_profile->get_int("coeff",
                QString("row%1").arg(row).toStdString(), 0x7F);
            if (percent >= -20 && percent <= 20) m_rowSeedingCoefficients[row - 1] = percent;
        }
    }

    // 记录侧栏按钮对应的详情页索引。参数页由主窗口单独管理。
    m_infoPage = new InfoDetailPage;
    m_detailPageIndexes[0] = m_sideDetailPanel->addPage(m_infoPage);
    m_seedFillPage = new SeedFillDetailPage;
    connect(m_content, &MainContentWidget::motorVisibilityChanged,
            m_seedFillPage, &SeedFillDetailPage::setMotorVisible);
    m_detailPageIndexes[2] = m_sideDetailPanel->addPage(m_seedFillPage);
    m_autoChargeNotice = new QLabel("补种完成，充种中…", this);
    m_autoChargeNotice->setAlignment(Qt::AlignCenter);
    m_autoChargeNotice->setStyleSheet(
        "background: white; color: #2E89C9; border: 1px solid #D6DFE5;"
        "border-radius: 12px; padding: 20px 28px; font-family: MiSans; font-size: 20px;");
    m_autoChargeNotice->adjustSize();
    m_autoChargeNotice->move((width() - m_autoChargeNotice->width()) / 2,
                             (height() - m_autoChargeNotice->height()) / 2);
    m_autoChargeNotice->hide();
    m_plantSpacingPage = new PlantSpacingDetailPage;
    m_detailPageIndexes[3] = m_sideDetailPanel->addPage(m_plantSpacingPage);
    m_speedPage = new SpeedDetailPage;
    m_detailPageIndexes[4] = m_sideDetailPanel->addPage(m_speedPage);
    connect(m_speedPage, &SpeedDetailPage::sourcesChangeRequested, this, [this](quint8 mask) {
        if (m_speedSourceSequence >= 0) return; // 等当前请求结束再接受下一次修改。
        // Data2为测速源位图：bit0地轮、bit1雷达、bit2 RTK，其余字节保留。
        const uint8_t payload[6] = {mask, 0, 0, 0, 0, 0};
        const int sequence = m_can.post_cmd(0x183, 0x26, payload);
        if (sequence < 0) {
            showSaveResult(this, "测速源", "CAN通道未打开，指令未发送");
            return;
        }
        m_speedSourceSequence = sequence;
        m_pendingSpeedSources = mask;
    });
    // 整机故障走主控复位指令，电机故障按所选行的位图下发复位。
    m_faultPage = new FaultDetailPage;
    connect(m_faultPage, &FaultDetailPage::machineFaultResetRequested, this, [this] {
        const uint8_t payload[6] = {};
        m_can.post_cmd(0x081, 0x14, payload);
    });
    connect(m_faultPage, &FaultDetailPage::motorFaultResetRequested, this, [this](quint32 mask) {
        sendMotorAction(mask, 4);
    });
    m_detailPageIndexes[5] = m_sideDetailPanel->addPage(m_faultPage);
    SettingsDetailPage *settingsDetailPage = new SettingsDetailPage;
    m_detailPageIndexes[6] = m_sideDetailPanel->addPage(settingsDetailPage);

    // 参数页的株距和行距编辑值同步到详情页，作业参数由 applyParameters 统一更新。
    const auto syncPlantSpacing = [this]() {
        m_plantSpacingPage->setParameters(m_parameterPage->plantSpacingTenthsCm(), m_parameterPage->rowSpacingCm());
    };
    connect(m_parameterPage, &ParameterPage::plantSpacingChanged, this, syncPlantSpacing);
    connect(m_parameterPage, &ParameterPage::rowSpacingChanged, this, syncPlantSpacing);
    syncPlantSpacing();
    applyParameters(m_parameterPage->widthCm(), m_parameterPage->rowCount(),
                    m_parameterPage->plantSpacingTenthsCm(), m_parameterPage->holesPerRotation());
    connect(m_parameterPage, &ParameterPage::saveRequested, this, [this]() {
        saveParameters(m_parameterPage->widthCm(), m_parameterPage->rowCount(),
                       m_parameterPage->plantSpacingTenthsCm(), m_parameterPage->holesPerRotation());
    });
    connect(m_plantSpacingPage, &PlantSpacingDetailPage::spacingChangeRequested, this,
            [this](int spacing) {
        // 快捷调整只替换株距，其余字段沿用已经应用的参数。
        saveParameters(m_appliedWidthCm, m_appliedRowCount, spacing, m_appliedHolesPerRotation);
    });

    settingsDetailPage->setRules(loadTrajectoryRules(m_profile), loadShutdownColor(m_profile));

    // 编辑颜色规则时立即预览，点击保存才把规则写入本地配置。
    const auto applyTrajectoryColorRules = [this, settingsDetailPage]() {
        m_content->setTrajectoryColorRules(
            settingsDetailPage->rules(), settingsDetailPage->shutdownColor());
    };
    connect(settingsDetailPage, &SettingsDetailPage::rulesChanged,
            this, applyTrajectoryColorRules);
    connect(settingsDetailPage, &SettingsDetailPage::saveRequested,
            this, [this, settingsDetailPage]() {
        if (m_profile == nullptr) {
            showSaveResult(this, "保存失败", "配置不可用");
            return;
        }
        saveTrajectoryRules(m_profile,
                            settingsDetailPage->rules(),
                            settingsDetailPage->shutdownColor());
        if (m_profile->save(m_configFilePath.toStdString())) {
            showSaveResult(this, "轨迹颜色", "保存成功");
        } else {
            showSaveResult(this, "保存失败", "无法写入配置");
        }
    });
    connect(settingsDetailPage, &SettingsDetailPage::returnRequested,
            this, &MainWindow::hideSideDetailPage);
    applyTrajectoryColorRules();

    connect(m_titleBar->closeButton(), &QToolButton::clicked, this, &MainWindow::close);
    connect(m_titleBar->minimizeButton(), &QToolButton::clicked, this, &MainWindow::showMinimized);
    connect(m_titleBar->backHomeButton(), &QToolButton::clicked, this, &MainWindow::restoreHomePage);

    // 再次点击当前详情按钮会收起面板。第 8 个按钮打开独立的参数页。
    for (int i = 0; i < 8; ++i) {
        QToolButton *button = m_sidebar->buttonAt(i);
        if (button == nullptr) {
            continue;
        }

        connect(button, &QToolButton::clicked, this, [this, i]() {
            if (i == 7) {
                showParameterPage();
                return;
            }

            const int pageIndex = m_detailPageIndexes.value(i, -1);
            if (pageIndex < 0) {
                return;
            }

            if (m_sideDetailPanel->isVisible() && m_sideDetailPanel->activeButtonId() == i) {
                hideSideDetailPage();
                return;
            }

            showSideDetailPage(i, pageIndex);
        });
    }

    updateSettingsAccess();
    restoreHomePage();
    m_infoPage->setPressureValue("--");
    m_infoPage->setSpeedValue("--");
    m_infoPage->setAreaValue("0.000");
    m_infoPage->setDurationValue("0.000");
    m_infoPage->setSeededAmountValue("--");

    DemoControlPanel *motionPanel = m_content->demoControlPanel();

    connect(motionPanel, &DemoControlPanel::permissionChangeRequested, this,
            &MainWindow::setControllerPermission);

    connect(motionPanel, &DemoControlPanel::emergencyStopRequested, this, [this] {
        const uint8_t payload[6] = {};
        m_can.post_cmd(0x081, 0x00, payload);
        spdlog::info("Emergency stop requested");
    });

    connect(motionPanel, &DemoControlPanel::implementRaisedChanged, this, [this](bool raised) {
        const uint8_t payload[6] = {};
        // 新协议整机控制：0x12抬播、0x13落播，参数全0，不另发电机启停。
        m_can.post_cmd(0x081, raised ? 0x12 : 0x13, payload);
        spdlog::info("Headland implement request: {}", raised ? "raise" : "lower");
    });

    connect(m_content, &MainContentWidget::motorActionRequested, this,
            [this](int motorIndex, quint8 action) {
        if (motorIndex < 0 || motorIndex >= m_appliedRowCount) return;
        sendMotorAction(1u << motorIndex, action);
    });
    connect(m_content, &MainContentWidget::motorCoefficientSettingsRequested, this,
            [this](int motorIndex) { showMotorCoefficientEditor(motorIndex + 1); });

    connect(m_content, &MainContentWidget::seedingControlRequested, this, [this](bool start) {
        // 整机开始／停止播种，Data2~7全0，由主控处理全部电机。
        const uint8_t payload[6] = {};
        m_can.post_cmd(0x081, start ? 0x10 : 0x11, payload);
    });

    connect(m_seedFillPage, &SeedFillDetailPage::seedActionRequested, this,
            &MainWindow::sendMotorAction);
    // 通信层回调通过 Qt 队列切回界面线程。值捕获保留帧数据，供稍后解码。
    m_can.set_receive_callback([this](uint32_t id, const std::array<uint8_t, 8> &data) {
        QMetaObject::invokeMethod(this, [this, id, data] { handleCanFrame(id, data); },
                                  Qt::QueuedConnection);
    });
    m_can.set_heartbeat_timeout_callback([this] {
        QMetaObject::invokeMethod(this, [this] {
            m_controllerHeartbeatLost = true;
            // 失联时暂停画面和作业统计，不假定实际车辆停车，也不发送控制指令。
            updateWorkStatistics();
            m_controllerSeeding = false;
            m_controllerSpeedKmh = -1.0;
            m_content->setControllerMotion(0.0, false);
            m_content->invalidateMotorReports();
            m_infoPage->setSpeedValue("--");
            m_infoPage->setPressureValue("--");
            m_infoPage->setMachineState(-1);
            m_speedPage->setEffectiveSources(0);
            m_content->demoControlPanel()->setPermissionLevel(-1);
            m_seedFillPage->resetFeedback(); // 只清空该页反馈缓存，等待新上报。
            updateSettingsAccess();
        }, Qt::QueuedConnection);
    });
    m_can.set_error_callback([this](uint8_t sequence, uint8_t cmd, CanDevice::CommandError error) {
        QMetaObject::invokeMethod(this, [this, sequence, cmd, error] {
            // 按命令和序号匹配当前请求，避免旧请求的错误影响后来提交的设置。
            const bool sendFailed = error == CanDevice::CommandError::SendFailed;
            if (cmd == 0x23 && m_coefficientSequence == sequence) {
                finishRowSeedingCoefficient(sendFailed ? -1 : -2);
                return;
            }
            if (cmd == 0x04 && m_permissionSequence == sequence) {
                m_permissionSequence = -1;
                showSaveResult(this, "权限设置", sendFailed ? "指令发送失败，请重新选择" : "主控应答超时，请重新选择");
                return;
            }
            if (cmd == 0x01 && m_versionQuerySequence == sequence) {
                m_versionQuerySequence = -1;
                spdlog::warn("Controller version query {}", sendFailed ? "send failed" : "timed out");
                return;
            }
            if (cmd == 0x26 && m_speedSourceSequence == sequence) {
                m_speedSourceSequence = -1;
                if (sendFailed) {
                    showSaveResult(this, "测速源", "指令发送失败，请重新选择");
                    return;
                }
                handleSpeedSourceResult(-1);
                return;
            }
            if (cmd == 0x20 && m_parameterQuerySequence == sequence) {
                m_parameterQuerySequence = -1;
                spdlog::warn("Global parameter query {}; keeping local parameters", sendFailed ? "send failed" : "timed out");
                return;
            }
            if (cmd != 0x21 || m_parameterSaveSequence != sequence) return;
            m_parameterSaveSequence = -1;
            showSaveResult(this, "保存失败", sendFailed ? "指令发送失败，请重新保存" : "主控应答超时，请重新保存");
        }, Qt::QueuedConnection);
    });
    if (m_can.open(canInterface)) {
        queryControllerInfo();
        // 先查询第1行一次，仅用于日志核对；Data2为行号1~18。
        const uint8_t motorPayload[6] = {1, 0, 0, 0, 0, 0};
        m_can.post_cmd(0x184, 0x30, motorPayload);
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // 将鼠标和触摸坐标统一换算到编辑器内，外部按下时收起编辑器。
    if (m_coefficientEditor && m_coefficientEditor->isVisible()) {
        QPoint position;
        bool pressed = false;
        if (event->type() == QEvent::MouseButtonPress) {
            position = static_cast<QMouseEvent *>(event)->globalPos();
            pressed = true;
        } else if (event->type() == QEvent::TouchBegin) {
            const auto *touch = static_cast<QTouchEvent *>(event);
            if (!touch->touchPoints().isEmpty()) {
                position = touch->touchPoints().first().screenPos().toPoint();
                pressed = true;
            }
        }
        if (pressed && !m_coefficientEditor->rect().contains(m_coefficientEditor->mapFromGlobal(position)))
            m_coefficientEditor->close();
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // 退出时清除待处理序号，让已经排入界面线程的应答失去匹配对象。
    m_speedSourceSequence = -1;
    m_parameterSaveSequence = -1;
    m_parameterQuerySequence = -1;
    m_versionQuerySequence = -1;
    m_permissionSequence = -1;
    m_coefficientSequence = -1;
    // 退出前停止播种，由上层决定发送什么业务指令。
    const uint8_t payload[6] = {};
    m_can.post_cmd(0x081, 0x11, payload);
    m_can.close();
    QMainWindow::closeEvent(event);
}

void MainWindow::restoreHomePage()
{
    stopPageAnimation();
    stopPanelAnimation();

    m_sidebar->show();
    m_content->show();
    m_content->setGeometry(kHomeContentGeometry);
    m_sideDetailPanel->hide();
    m_sideDetailPanel->setActiveButtonId(-1);
    m_content->setDetailPanelVisible(false);
    m_sidebar->clearSelection();

    if (!m_parameterPage->isVisible()) {
        m_parameterPage->setGeometry(kParameterPageGeometry);
        m_parameterPage->sidePanel()->setGeometry(kParameterPanelGeometry);
        resetOpacity(m_parameterPage);
        m_titleBar->setParameterNavigationVisible(false);
        return;
    }

    // 从当前的位置和透明度开始退场，切换中途返回也能接续当前画面。
    const QRect pageStart = m_parameterPage->geometry();
    const QRect panelStart = m_parameterPage->sidePanel()->geometry();
    const qreal opacityStart = currentOpacity(m_parameterPage, 1.0);

    m_pageAnimation = new QParallelAnimationGroup(this);
    m_pageAnimation->addAnimation(makeGeometryAnimation(
        m_parameterPage, pageStart, kParameterPageOffsetGeometry, 280, m_pageAnimation));
    m_pageAnimation->addAnimation(makeGeometryAnimation(
        m_parameterPage->sidePanel(), panelStart, kParameterPanelOffsetGeometry, 270, m_pageAnimation));
    m_pageAnimation->addAnimation(makeOpacityAnimation(
        m_parameterPage, opacityStart, 0.0, 240, m_pageAnimation));

    connect(m_pageAnimation, &QParallelAnimationGroup::finished, this, [this]() {
        m_parameterPage->hide();
        m_parameterPage->setGeometry(kParameterPageGeometry);
        m_parameterPage->sidePanel()->setGeometry(kParameterPanelGeometry);
        resetOpacity(m_parameterPage);
        m_titleBar->setParameterNavigationVisible(false);
        m_pageAnimation = nullptr;
    });
    m_pageAnimation->start(QAbstractAnimation::DeleteWhenStopped);
}

bool MainWindow::canOpenSettings() const
{
    // 尚未收到有效车速时允许查看、编辑，参数下发仍需确认停车。
    return m_controllerSpeedKmh <= 0.0;
}

void MainWindow::updateSettingsAccess()
{
    const bool enabled = canOpenSettings();
    m_sidebar->buttonAt(7)->setEnabled(enabled);
    // 株距快捷调整只有在收到有效的零车速时才启用。
    m_plantSpacingPage->setVehicleStopped(m_controllerSpeedKmh == 0.0);
}

void MainWindow::updateWorkStatistics()
{
    // 每次调用都重置计时基准，下一次只结算从本次调用起经过的时间。
    if (!m_workClock.isValid()) {
        m_workClock.start();
        return;
    }
    const double dt = m_workClock.nsecsElapsed() / 1000000000.0;
    m_workClock.start();
    if (!m_controllerSeeding || m_controllerSpeedKmh <= 0.0) return;

    // 用上一段已知状态结算：面积(亩) += v(km/h)/3.6 * 宽幅(cm)/100 * dt(s) / 每亩平方米数。
    // 时长只累计有效前进且整机处于播种状态的秒数，显示时换算为小时。
    m_workAreaMu += (m_controllerSpeedKmh / 3.6) * (m_appliedWidthCm / 100.0) * dt / kSquareMetersPerMu;
    m_workSeconds += dt;
    m_infoPage->setAreaValue(QString::number(m_workAreaMu, 'f', 3));
    m_infoPage->setDurationValue(QString::number(m_workSeconds / 3600.0, 'f', 3));
}

void MainWindow::showParameterPage()
{
    if (!canOpenSettings()) {
        spdlog::warn("Parameter page request ignored: stop vehicle first");
        return;
    }
    stopPageAnimation();
    stopPanelAnimation();

    m_titleBar->setParameterNavigationVisible(true);

    m_parameterPage->setGeometry(kParameterPageOffsetGeometry);
    m_parameterPage->sidePanel()->setGeometry(kParameterPanelOffsetGeometry);
    m_parameterPage->show();
    m_parameterPage->raise();

    m_pageAnimation = new QParallelAnimationGroup(this);
    m_pageAnimation->addAnimation(makeGeometryAnimation(
        m_parameterPage, kParameterPageOffsetGeometry, kParameterPageGeometry, 340, m_pageAnimation));
    m_pageAnimation->addAnimation(makeGeometryAnimation(
        m_parameterPage->sidePanel(), kParameterPanelOffsetGeometry, kParameterPanelGeometry, 380, m_pageAnimation));
    m_pageAnimation->addAnimation(makeOpacityAnimation(
        m_parameterPage, 0.0, 1.0, 300, m_pageAnimation));

    // 入场动画完成后收起主页，过渡过程中保留主页作为背景。
    connect(m_pageAnimation, &QParallelAnimationGroup::finished, this, [this]() {
        m_sidebar->hide();
        m_content->hide();
        m_content->setGeometry(kHomeContentGeometry);
        m_sideDetailPanel->hide();
        m_sideDetailPanel->setActiveButtonId(-1);
        m_content->setDetailPanelVisible(false);
        resetOpacity(m_sideDetailPanel);
        resetOpacity(m_parameterPage);
        m_pageAnimation = nullptr;
    });
    m_pageAnimation->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::showSideDetailPage(int buttonId, int pageIndex)
{
    stopPanelAnimation();

    // 从隐藏状态展开时让面板淡入，切换已打开的详情页时沿用面板当前位置。
    const bool wasHidden = !m_sideDetailPanel->isVisible();
    m_sideDetailPanel->setActiveButtonId(buttonId);
    m_sideDetailPanel->setCurrentPage(pageIndex);
    m_sideDetailPanel->setGeometry(wasHidden ? QRect(96, 48, 260, 752) : m_sideDetailPanel->geometry());
    m_sideDetailPanel->show();
    m_sideDetailPanel->raise();
    if (!wasHidden && m_sideDetailPanel->graphicsEffect() != nullptr) {
        m_sideDetailPanel->graphicsEffect()->setEnabled(false);
    }

    const QRect panelStart = wasHidden ? QRect(96, 48, 260, 752) : m_sideDetailPanel->geometry();
    const QRect panelEnd(96, 48, 276, 752);
    const QRect contentStart = m_content->geometry();
    const QRect contentEnd(372, 48, 908, 752);

    m_panelAnimation = new QParallelAnimationGroup(this);
    if (wasHidden) {
        m_panelAnimation->addAnimation(makeOpacityAnimation(
            m_sideDetailPanel, 0.0, 1.0, 140, m_panelAnimation));
    }
    m_panelAnimation->addAnimation(makeGeometryAnimation(
        m_sideDetailPanel, panelStart, panelEnd, 160, m_panelAnimation));
    m_panelAnimation->addAnimation(makeGeometryAnimation(
        m_content, contentStart, contentEnd, 160, m_panelAnimation));

    connect(m_panelAnimation, &QParallelAnimationGroup::finished, this, [this]() {
        m_content->setDetailPanelVisible(true);
        if (m_sideDetailPanel->graphicsEffect() != nullptr) {
            m_sideDetailPanel->graphicsEffect()->setEnabled(false);
        }
        m_panelAnimation = nullptr;
    });
    m_panelAnimation->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::hideSideDetailPage()
{
    stopPanelAnimation();

    m_sideDetailPanel->setActiveButtonId(-1);

    // 面板退出和主内容恢复全宽并行播放，结束后清除侧栏选中态。
    const QRect panelStart = m_sideDetailPanel->geometry();
    const QRect panelEnd(96, 48, 260, 752);
    const QRect contentStart = m_content->geometry();
    const QRect contentEnd(96, 48, 1184, 752);

    m_panelAnimation = new QParallelAnimationGroup(this);
    m_panelAnimation->addAnimation(makeGeometryAnimation(
        m_sideDetailPanel, panelStart, panelEnd, 150, m_panelAnimation));
    m_panelAnimation->addAnimation(makeOpacityAnimation(
        m_sideDetailPanel, 1.0, 0.0, 130, m_panelAnimation));
    m_panelAnimation->addAnimation(makeGeometryAnimation(
        m_content, contentStart, contentEnd, 150, m_panelAnimation));

    connect(m_panelAnimation, &QParallelAnimationGroup::finished, this, [this]() {
        m_sideDetailPanel->hide();
        m_content->setDetailPanelVisible(false);
        m_sidebar->clearSelection();
        if (m_sideDetailPanel->graphicsEffect() != nullptr) {
            m_sideDetailPanel->graphicsEffect()->setEnabled(false);
        }
        m_panelAnimation = nullptr;
    });
    m_panelAnimation->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::stopPageAnimation()
{
    if (m_pageAnimation == nullptr) {
        return;
    }

    QParallelAnimationGroup *animation = m_pageAnimation;
    m_pageAnimation = nullptr;
    animation->stop();
}

void MainWindow::stopPanelAnimation()
{
    if (m_panelAnimation == nullptr) {
        return;
    }

    QParallelAnimationGroup *animation = m_panelAnimation;
    m_panelAnimation = nullptr;
    animation->stop();
}

void MainWindow::sendMotorAction(quint32 mask, quint8 action)
{
    // Data2~4为18位行位图：bit0对应第1行，bit17对应第18行。
    // Data5动作：0充种、1清种、2正转、3停止、4复位、5反转清堵。
    // Data6~7公共参数尚未定义，填0。
    const uint8_t payload[6] = {
        static_cast<uint8_t>(mask),
        static_cast<uint8_t>(mask >> 8),
        static_cast<uint8_t>(mask >> 16), action, 0, 0
    };
    const int sequence = m_can.post_cmd(0x102, 0x20, payload);
    spdlog::info("Motor command request: seq={} rows=0x{:05X} action={}", sequence, mask, action);
}

void MainWindow::showMotorCoefficientEditor(int row)
{
    if (row < 1 || row > m_appliedRowCount) return;
    if (m_coefficientEditor && m_coefficientEditor->isVisible()) {
        m_coefficientEditor->raise();
        return;
    }
    if (m_coefficientSequence >= 0) return; // 等已发送的这一行返回，避免串行号。
    const int previous = m_rowSeedingCoefficients[row - 1];

    QWidget *editor = new QWidget(this);
    m_coefficientEditor = editor;
    editor->setObjectName("motorCoefficientEditor");
    editor->setAttribute(Qt::WA_DeleteOnClose);
    editor->setAttribute(Qt::WA_StyledBackground);
    editor->setFixedSize(300, 156);
    editor->move((width() - editor->width()) / 2, (height() - editor->height()) / 2);
    editor->setStyleSheet(
        "#motorCoefficientEditor { background: white; border: 1px solid #DDE5ED; border-radius: 12px; }"
        "#motorCoefficientEditor QLabel { background: transparent; border: none; color: #30373C; font-family: MiSans; }"
        "#motorCoefficientEditor QPushButton { background: transparent; color: #2E89C9; border: none; border-radius: 8px; font-family: MiSans; font-size: 24px; }"
        "#motorCoefficientEditor QPushButton:hover { background: #E3EDF6; }"
        "#motorCoefficientEditor QPushButton:pressed { background: #D4E5F3; }"
        "#motorCoefficientEditor QPushButton:disabled { color: #9DA2A8; }"
        "#motorCoefficientEditor #coefficientClose { background: #F2F2F2; color: #30373C; font-size: 16px; }"
        "#motorCoefficientEditor #coefficientClose:hover { background: #E3EDF6; }"
        "#motorCoefficientEditor #coefficientSave { background: #2E89C9; color: white; font-size: 16px; }"
        "#motorCoefficientEditor #coefficientSave:hover { background: #267AB5; }"
        "#motorCoefficientEditor #coefficientSave:pressed { background: #206A9E; }"
        "#motorCoefficientEditor #coefficientSave:disabled { background: #DCE3E8; color: #9DA2A8; }"
        "#coefficientControls { background: transparent; border: none; }"
        "#coefficientControls QPushButton { background: #F5F5F5; border-radius: 12px; }"
        "#coefficientControls QPushButton:pressed { background: #D4E5F3; }"
        "#coefficientValue { background: #F5F5F5; color: #2E89C9; border: none; border-radius: 12px;"
        "font-family: MiSans; font-size: 24px; font-weight: 450; font-style: normal; }");
    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(editor);
    shadow->setBlurRadius(24);
    shadow->setOffset(0, 4);
    shadow->setColor(QColor(0, 0, 0, 28));
    editor->setGraphicsEffect(shadow);
    QVBoxLayout *layout = new QVBoxLayout(editor);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);
    QHBoxLayout *header = new QHBoxLayout;
    header->setSpacing(8);
    QLabel *title = new QLabel(QString("第%1行 · 播量系数").arg(row), editor);
    title->setStyleSheet("font-size: 18px; font-weight: 500;");
    QLabel *status = new QLabel(previous == 0x7F ? "待设置" : "上次设置", editor);
    status->setObjectName("coefficientStatus");
    status->setWordWrap(false);
    status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    status->setStyleSheet("color: #7C8794; font-size: 12px;");
    header->addWidget(title, 1);
    header->addWidget(status);
    layout->addLayout(header);

    QWidget *controls = new QWidget(editor);
    controls->setObjectName("coefficientControls");
    controls->setAttribute(Qt::WA_StyledBackground);
    controls->setFixedHeight(48);
    QHBoxLayout *adjust = new QHBoxLayout(controls);
    adjust->setContentsMargins(0, 0, 0, 0);
    adjust->setSpacing(8);
    QPushButton *minus = new QPushButton("−", controls);
    QPushButton *plus = new QPushButton("+", controls);
    minus->setAccessibleName("减少1%");
    plus->setAccessibleName("增加1%");
    minus->setFixedSize(48, 48);
    plus->setFixedSize(48, 48);
    QSpinBox *value = new QSpinBox(controls);
    value->setObjectName("coefficientValue");
    value->setRange(-20, 20);
    value->setSuffix("%");
    value->setButtonSymbols(QAbstractSpinBox::NoButtons);
    value->setAlignment(Qt::AlignCenter);
    value->setReadOnly(true);
    value->setFocusPolicy(Qt::NoFocus);
    value->setFixedHeight(48);
    // 没有本地记录时从 0% 开始编辑，标题旁仍显示“待设置”。
    value->setValue(previous == 0x7F ? 0 : previous);
    value->setPrefix(value->value() > 0 ? "+" : "");
    connect(minus, &QPushButton::clicked, value, [value] { value->setValue(value->value() - 1); });
    connect(plus, &QPushButton::clicked, value, [value] { value->setValue(value->value() + 1); });
    adjust->addWidget(minus);
    adjust->addWidget(value, 1);
    adjust->addWidget(plus);
    layout->addWidget(controls);

    QHBoxLayout *footer = new QHBoxLayout;
    footer->setSpacing(8);
    connect(value, QOverload<int>::of(&QSpinBox::valueChanged), editor,
            [value, status](int percent) {
        value->setPrefix(percent > 0 ? "+" : "");
        status->setText("待保存");
        status->setStyleSheet("color: #7C8794; font-size: 12px;");
    });
    footer->addStretch();
    QPushButton *close = new QPushButton("关闭", editor);
    close->setObjectName("coefficientClose");
    close->setFixedSize(80, 32);
    connect(close, &QPushButton::clicked, editor, &QWidget::close);
    footer->addWidget(close);
    QPushButton *save = new QPushButton("保存", editor);
    save->setObjectName("coefficientSave");
    save->setFixedSize(80, 32);
    connect(save, &QPushButton::clicked, editor,
            [this, row, value] { setRowSeedingCoefficient(row, value->value()); });
    footer->addWidget(save);
    layout->addLayout(footer);
    editor->show();
    editor->raise();
    // 应用级事件过滤器可收到落在其他控件上的点击和触摸。
    qApp->installEventFilter(this);
}

void MainWindow::setRowSeedingCoefficient(int row, int percent)
{
    if (row < 1 || row > 18 || percent < -20 || percent > 20) {
        spdlog::warn("Invalid row seeding coefficient: row={} percent={}", row, percent);
        return;
    }
    if (m_coefficientSequence >= 0) return;
    // Data2为行号1~18，Data3为有符号百分比-20~20；负数按补码发送。
    const uint8_t payload[6] = {
        static_cast<uint8_t>(row), static_cast<uint8_t>(percent), 0, 0, 0, 0
    };
    const int sequence = m_can.post_cmd(0x183, 0x23, payload);
    m_coefficientSequence = sequence;
    m_pendingCoefficientRow = row;
    m_pendingCoefficientPercent = percent;
    if (sequence < 0) {
        finishRowSeedingCoefficient(-1);
        return;
    }
    // 等待主控应答时锁定数值和保存按钮，仍可关闭编辑器。
    if (m_coefficientEditor) {
        m_coefficientEditor->findChild<QWidget *>("coefficientControls")->setEnabled(false);
        m_coefficientEditor->findChild<QPushButton *>("coefficientSave")->setEnabled(false);
        QLabel *status = m_coefficientEditor->findChild<QLabel *>("coefficientStatus");
        status->setText("保存中…");
        status->setStyleSheet("color: #7C8794; font-size: 12px;");
    }
    spdlog::info("Row seeding coefficient sent: row={} percent={} seq={}", row, percent, sequence);
}

void MainWindow::finishRowSeedingCoefficient(int result)
{
    m_coefficientSequence = -1;
    // 主控确认后记录系数，再尝试落盘。编辑器提前关闭也会完成这两步。
    bool savedLocally = false;
    if (result == 0) {
        m_rowSeedingCoefficients[m_pendingCoefficientRow - 1] = m_pendingCoefficientPercent;
        if (m_profile != nullptr) {
            m_profile->set_int("coeff",
                QString("row%1").arg(m_pendingCoefficientRow).toStdString(), m_pendingCoefficientPercent);
            savedLocally = m_profile->save(m_configFilePath.toStdString());
        }
    }
    if (!m_coefficientEditor) return;
    QString message;
    if (result == 0)
        message = savedLocally ? "已生效" : "生效，未存本地";
    else if (result < 0)
        message = result == -1 ? "发送失败" : "应答超时";
    else
        message = QString("被拒绝：0x%1").arg(result, 2, 16, QLatin1Char('0'));
    QLabel *status = m_coefficientEditor->findChild<QLabel *>("coefficientStatus");
    status->setText(message);
    status->setStyleSheet(QString("color: %1; font-size: 12px;").arg(result == 0 && savedLocally ? "#169B62" : "#D84949"));
    m_coefficientEditor->findChild<QWidget *>("coefficientControls")->setEnabled(true);
    m_coefficientEditor->findChild<QPushButton *>("coefficientSave")->setEnabled(true);
}

void MainWindow::setControllerPermission(int level)
{
    if (level < 0 || level > 2) {
        spdlog::warn("Invalid controller permission: level={}", level);
        return;
    }
    if (m_permissionSequence >= 0) return;
    // Data2权限：0农户、1维修、2管理员，Data3~7保留。
    const uint8_t payload[6] = {static_cast<uint8_t>(level), 0, 0, 0, 0, 0};
    const int sequence = m_can.post_cmd(0x183, 0x04, payload);
    if (sequence < 0) {
        showSaveResult(this, "权限设置", "CAN通道未打开或队列已满，指令未发送");
        return;
    }
    m_permissionSequence = sequence;
    // 暂存请求的权限，主控应答成功后再刷新界面。
    m_pendingPermissionLevel = level;
    spdlog::info("Controller permission sent: level={} seq={}", level, sequence);
}

// CAN 打开和心跳恢复时查询参数与版本。每类查询同时最多保留一个待应答请求。
void MainWindow::queryControllerInfo()
{
    const uint8_t payload[6] = {};
    if (m_parameterQuerySequence < 0)
        m_parameterQuerySequence = m_can.post_cmd(0x184, 0x20, payload);
    if (m_versionQuerySequence < 0)
        m_versionQuerySequence = m_can.post_cmd(0x184, 0x01, payload);
}

void MainWindow::handleCanFrame(uint32_t id, const std::array<uint8_t, 8> &data)
{
    // 主控应答帧的前三个字节依次为请求序号、命令码和结果码。
    // 会更新界面或配置的应答需要匹配待处理序号。电机详情查询结果仅写日志。
    if (id == 0x142 && data[1] == 0x04) {
        if (m_permissionSequence != data[0]) return;
        m_permissionSequence = -1;
        if (data[2] == 0) {
            m_content->demoControlPanel()->setPermissionLevel(m_pendingPermissionLevel);
            spdlog::info("Controller permission accepted: seq={}", data[0]);
        } else {
            spdlog::warn("Controller permission rejected: seq={} result=0x{:02X}", data[0], data[2]);
            showSaveResult(this, "权限设置", QString("设置失败，结果码：0x%1").arg(data[2], 2, 16, QLatin1Char('0')));
        }
        return;
    }
    if (id == 0x142 && data[1] == 0x23) {
        if (m_coefficientSequence != data[0]) return;
        finishRowSeedingCoefficient(data[2]);
        return;
    }
    if (id == 0x142 && data[1] == 0x30) {
        if (data[2] != 0) {
            spdlog::warn("Motor detail query failed: seq={} result=0x{:02X}", data[0], data[2]);
            return;
        }
        // Data3行号，Data4转速，Data5电流(0.1A)，Data6温度(减40℃)，Data7状态位。
        const QString rpm = data[4] <= 100 ? QString::number(data[4]) : QString("--");
        const QString current = data[5] != 0xFF ? QString::number(data[5] / 10.0, 'f', 1) : QString("--");
        const QString temperature = data[6] != 0xFF ? QString::number(int(data[6]) - 40) : QString("--");
        spdlog::info("Motor details: row={} rpm={} current={}A temperature={}C online={} fault={} seedLow={}",
                     data[3], rpm.toStdString(), current.toStdString(), temperature.toStdString(),
                     (data[7] & 0x01) != 0, (data[7] & 0x02) != 0, (data[7] & 0x04) != 0);
        return;
    }
    if (id == 0x142 && data[1] == 0x01) {
        if (m_versionQuerySequence != data[0]) return;
        m_versionQuerySequence = -1;
        if (data[2] != 0) {
            spdlog::warn("Controller version query failed: result=0x{:02X}", data[2]);
            return;
        }
        // Data3主版本、Data4次版本、Data5构建号、Data6协议版本；Data7保留。
        m_infoPage->setControllerVersion(data[3], data[4], data[5], data[6]);
        spdlog::info("Controller version: v{}.{} build={} protocol={}", data[3], data[4], data[5], data[6]);
        return;
    }
    if (id == 0x142 && data[1] == 0x26) {
        if (m_speedSourceSequence == data[0]) {
            m_speedSourceSequence = -1;
            handleSpeedSourceResult(data[2]);
        }
        return;
    }
    if (id == 0x142 && data[1] == 0x20) {
        if (m_parameterQuerySequence != data[0]) return;
        m_parameterQuerySequence = -1;
        if (data[2] != 0) {
            spdlog::warn("Global parameter query failed: result=0x{:02X}", data[2]);
            return;
        }
        // 应答Data3~4株距(0.1cm)，Data5~6穴数，Data7行数，均为小端。
        const int spacing = qFromLittleEndian<quint16>(data.data() + 3);
        const int holes = qFromLittleEndian<quint16>(data.data() + 5);
        const int rows = data[7];
        if (spacing == 0 || spacing == 0xFFFF || holes == 0 || holes == 0xFFFF
            || rows < 1 || rows > 18) {
            spdlog::warn("Invalid global parameters: spacing={} holes={} rows={}", spacing, holes, rows);
            return;
        }
        // 宽幅不在查询应答中，继续使用本地值；读取结果不自动写入INI。
        applyParameters(m_appliedWidthCm, rows, spacing, holes);
        m_parameterPage->setParameters(m_appliedWidthCm, rows, spacing, holes);
        spdlog::info("Global parameters received: spacing={} holes={} rows={}", spacing, holes, rows);
        return;
    }
    // 参数保存应答：[原序号, 0x21, 结果, 返回数据5字节]。
    if (id == 0x142 && data[1] == 0x21) {
        if (m_parameterSaveSequence == data[0]) {
            m_parameterSaveSequence = -1;
            handleParameterSaveResult(data[2]);
        }
        return;
    }

    // 主控主动上报
    if (id == 0x1C3 && data[0] == 0x80) {
        if (m_controllerHeartbeatLost) {
            m_controllerHeartbeatLost = false;
            spdlog::info("Controller heartbeat restored: querying parameters and version");
            queryControllerInfo();
        }
        updateWorkStatistics(); // 先结算旧状态，再应用本帧的车速和播种状态。
        const quint8 machineState = data[1];
        m_controllerSeeding = machineState == 1;
        m_infoPage->setMachineState(machineState);
        m_seedFillPage->setMachineState(machineState);

        // §1.2 定义车速为 int16，§5.1 写为 uint16，待统一。
        // 当前只使用协议明确的 0~20 km/h 范围。
        const qint16 speedRaw =
            qFromLittleEndian<qint16>(data.data() + 2);
        const qint16 pressureRaw =
            qFromLittleEndian<qint16>(data.data() + 4);

        const quint8 effectiveSources = data[7] & 0x07;
        m_speedPage->setEffectiveSources(effectiveSources); // 实际有效源，与配置选择掩码分开显示。
        const bool speedValid =
            speedRaw >= 0 && speedRaw <= 2000 && effectiveSources != 0;
        m_controllerSpeedKmh = speedValid ? speedRaw / 100.0 : -1.0;
        m_content->setControllerMotion(speedValid ? m_controllerSpeedKmh : 0.0, machineState == 1);
        updateSettingsAccess();

        const bool pressureValid =
            pressureRaw >= -2000 && pressureRaw <= 0;

        m_infoPage->setSpeedValue(
            speedValid
                ? QString::number(speedRaw / 100.0, 'f', 2)
                : "--");

        m_infoPage->setPressureValue(
            pressureValid
                ? QString::number(pressureRaw / 100.0, 'f', 2)
                : "--");

        // bit0：种箱总预警；bit1~7：肥箱预警。
        // 这是预警状态，不能当作剩余粒数或空箱。
        const bool seedLow = (data[6] & 0x01) != 0;
        m_infoPage->setRemainingStatus(seedLow ? "不足" : "正常", seedLow);
        const quint8 fertilizerWarnings = data[6] >> 1;
        m_infoPage->setFertilizerWarning(fertilizerWarnings);

        spdlog::debug(
            "Controller: state={}, seedLow={}, fertilizerWarnings=0x{:02X}",
            machineState, seedLow, fertilizerWarnings);

    }
    else if (id == 0x1C3 && data[0] == 0x82) {
        // V1.2：整机累计下种量，1Hz；0xFFFFFFFF为无效值，其余保留字节忽略。
        const quint32 total = qFromLittleEndian<quint32>(data.data() + 1);
        m_infoPage->setSeededAmountValue(total == 0xFFFFFFFFu ? "--" : QString::number(total));
    }
    else if (id == 0x1C4 && data[0] >= 0x90 && data[0] <= 0x92) {
        // 卡片下标从0开始：三组的起点分别是0、6、12。
        const int firstMotor = (data[0] - 0x90) * 6;

        for (int i = 0; i < 6; ++i) {
            m_content->setMotorRpm(firstMotor + i, data[i + 1]);
        }

        // Data7 保留，忽略。
    }
    else if (id == 0x1C4 && data[0] == 0x93) {
        // 在线和正转状态各占三个字节，按低字节在前拼接，每一位对应一行电机。
        const quint32 onlineMask =
            quint32(data[1])
            | (quint32(data[2]) << 8)
            | (quint32(data[3]) << 16);

        const quint32 forwardMask =
            quint32(data[4])
            | (quint32(data[5]) << 8)
            | (quint32(data[6]) << 16);

        for (int i = 0; i < 18; ++i) {
            const bool online = (onlineMask & (1u << i)) != 0;
            const bool forward = (forwardMask & (1u << i)) != 0;
            m_content->setMotorOnline(i, online);
            m_content->setMotorDirection(i, forward);
            m_seedFillPage->setMotorStatus(i, online, forward);

        }
    } 
    else if (id == 0x1C4 && data[0] == 0x94) {
        // 这里是逐行缺种状态，用于更新各行电机卡片。
        const quint32 lowSeedMask =
            quint32(data[1])
            | (quint32(data[2]) << 8)
            | (quint32(data[3]) << 16);

        for (int i = 0; i < 18; ++i) {
            const bool insufficient = (lowSeedMask & (1u << i)) != 0;
            m_content->setMotorSeedLow(i, insufficient);
        }
    }
    else if (id == 0x0C1 && data[0] == 0x81) {
        // 故障事件帧携带行号、级别、事件类型和两字节故障码。
        const quint8 row = data[1];
        const quint8 severity = data[2];
        const quint8 event = data[3];
        const quint16 code =
            qFromLittleEndian<quint16>(data.data() + 4);
        spdlog::debug("Controller event: row={} severity={} event={} code=0x{:04X} parameter={} sequence={}",
                     row, severity, event, code, data[6], data[7]);
        // 堵转发生或解除时同步该行卡片。协议行号从 1 开始，卡片下标从 0 开始。
        if (code == 0x0003 && severity >= 1 && severity <= 3 && event <= 1)
            m_content->setMotorBlocked(int(row) - 1, event == 0);
        if (severity >= 1 && severity <= 3 && event == 0 && (code == 0x0011 || code == 0x0012)
            && row >= 1 && row <= m_appliedRowCount) {
            // 复用轨迹已有的事件去重，计数、标点和故障历史保持一致。
            if (!m_content->markSeedingEvent(row, data[6], code, data[7])) return;
            m_infoPage->setAbnormalValue(QString::number(++m_abnormalCount));
        }

        // 充种完成属于提示，不计入故障。
        if (code == 0x000F) {
            spdlog::info(
                "Priming event: row={} event={}", row, event);
            return;
        }

        m_faultPage->reportFault(row, severity, code, event);
    }

}

void MainWindow::applyParameters(int widthCm, int rowCount, int spacingTenthsCm, int holes)
{
    updateWorkStatistics(); // 参数切换前的距离仍按旧宽幅结算。
    m_appliedWidthCm = widthCm;
    m_appliedRowCount = rowCount;
    m_appliedSpacingTenthsCm = spacingTenthsCm;
    m_appliedHolesPerRotation = holes;
    // 同步充种页的行数、主页轨迹与电机卡片，以及信息页的参数显示。
    m_seedFillPage->setRowCount(m_appliedRowCount);
    m_content->setMotorRowCount(m_appliedRowCount);
    m_content->setSeedingParameters(m_appliedRowCount,
        rowSpacingMeters(m_appliedWidthCm / 100.0, m_appliedRowCount),
        m_appliedSpacingTenthsCm / 1000.0);
    m_infoPage->setWidthValue(QString::number(m_appliedWidthCm));
    m_infoPage->setRowCountValue(QString::number(m_appliedRowCount));
    m_infoPage->setPlantSpacingValue(QString::number(m_appliedSpacingTenthsCm / 10.0, 'f', 1));
    m_infoPage->setSeedingRateValue(QString::number(
        theoreticalSeedsPerMu(rowSpacingMeters(m_appliedWidthCm / 100.0, m_appliedRowCount),
                              m_appliedSpacingTenthsCm / 1000.0), 'f', 0));
}

void MainWindow::saveParameters(int widthCm, int rowCount, int spacingTenthsCm, int holes)
{
    if (m_controllerSpeedKmh > 0.0) {
        showSaveResult(this, "参数设置", "请停车后保存参数");
        return;
    }
    // Data2~3株距(0.1cm)，Data4~5种盘穴数，Data6行数，Data7保留；小端。
    const uint8_t payload[6] = {
        static_cast<uint8_t>(spacingTenthsCm), static_cast<uint8_t>(spacingTenthsCm >> 8),
        static_cast<uint8_t>(holes), static_cast<uint8_t>(holes >> 8),
        static_cast<uint8_t>(rowCount), 0
    };
    const int sequence = m_can.post_cmd(0x183, 0x21, payload);
    if (sequence < 0) {
        showSaveResult(this, "保存失败", "CAN通道未打开");
        return;
    }
    // 重复点击保存时，只处理最后一次保存的应答；未收到应答不写INI。
    m_parameterQuerySequence = -1; // 保存新参数后，不再应用启动时发出的旧查询结果。
    m_parameterSaveSequence = sequence;
    m_pendingParameters = {widthCm, rowCount, spacingTenthsCm, holes};
}

void MainWindow::handleSpeedSourceResult(int result)
{
    // 主控应答成功后更新已选测速源。实时有效性由心跳帧单独刷新。
    if (result == 0) {
        m_speedPage->setSourceMask(m_pendingSpeedSources);
        return;
    }
    showSaveResult(this, "测速源", result == -1
        ? QString("重新选择")
        : QString("结果码：0x%1").arg(result, 2, 16, QLatin1Char('0')));
}

void MainWindow::handleParameterSaveResult(int result)
{
    if (result != 0) {
        QString reason;
        switch (result) {
        case 1: reason = "参数非法"; break;
        case 2: reason = "当前状态不允许"; break;
        case 3: reason = "权限不足"; break;
        case 4: reason = "系统忙"; break;
        case 5: reason = "硬件故障"; break;
        case 0xFF: reason = "主控不支持此指令"; break;
        default: reason = QString("未知结果：%1").arg(result); break;
        }
        showSaveResult(this, "保存失败", reason);
        return;
    }

    // 主控接受参数后先应用到当前会话，再保存到本机。宽幅也随这一批参数一起保存。
    const auto parameters = m_pendingParameters;
    applyParameters(parameters.widthCm, parameters.rowCount, parameters.spacingTenthsCm, parameters.holes);
    m_parameterPage->setPlantSpacingTenthsCm(parameters.spacingTenthsCm);
    if (m_profile != nullptr) {
        m_profile->set_int("seeding", "widthCm", parameters.widthCm);
        m_profile->set_int("seeding", "rowCount", parameters.rowCount);
        m_profile->set_int("seeding", "spacingTenthsCm", parameters.spacingTenthsCm);
        m_profile->set_int("seeding", "holesPerRotation", parameters.holes);
        if (!m_profile->save(m_configFilePath.toStdString())) {
            showSaveResult(this, "保存失败", "未能保存到本机");
            return;
        }
    }
    showSaveResult(this, "保存成功", "参数已保存");
}
