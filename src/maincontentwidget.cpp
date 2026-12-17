#include "maincontentwidget.h"

#include "seedtrajectorywidget.h"
#include "democontrolpanel.h"

#include <QIcon>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScroller>
#include <QSizePolicy>
#include <QStyle>
#include <QToolButton>
#include <QVariant>
#include <spdlog/spdlog.h>

namespace {
// The reference has one rounded outer frame around the chart and demo panel.
// Paint this above both children so OpenGL composition cannot cover the border.
class TrajectoryFrameOverlay : public QWidget
{
public:
    explicit TrajectoryFrameOverlay(QWidget *parent) : QWidget(parent)
    {
        setObjectName("trajectoryFrameOverlay");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QPainterPath corners;
        corners.setFillRule(Qt::OddEvenFill);
        corners.addRect(QRectF(rect()));
        corners.addRoundedRect(QRectF(rect()), 12, 12);
        painter.fillPath(corners, parentWidget()->palette().window());
        painter.setPen(QPen(Qt::white, 3));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(1.5, 1.5, width() - 3, height() - 3), 10.5, 10.5);
    }
};

QIcon resourceIcon(const QString &fileName)
{
    return QIcon(":/images/" + fileName);
}

QIcon coefficientSettingsIcon()
{
    // 直接绘制透明底齿轮，避免导航图标的白底和留白在小尺寸下挤占空间。
    QPixmap pixmap(40, 40);
    pixmap.setDevicePixelRatio(2);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    painter.translate(10, 10);
    for (int tooth = 0; tooth < 8; ++tooth) {
        painter.drawRoundedRect(QRectF(-1.5, -8, 3, 5), 0.6, 0.6);
        painter.rotate(45);
    }
    painter.drawEllipse(QPointF(0, 0), 6, 6);
    painter.setCompositionMode(QPainter::CompositionMode_Clear);
    painter.drawEllipse(QPointF(0, 0), 2.7, 2.7);
    painter.end();
    return QIcon(pixmap);
}

}

MainContentWidget::MainContentWidget(QWidget *parent)
    : QWidget(parent),
      m_seedingTrackChart(new SeedTrajectoryWidget(this)),
      m_demoControlPanel(new DemoControlPanel(this)),
      m_demoButton(new QToolButton(this)),
      m_trajectoryFrameOverlay(new TrajectoryFrameOverlay(this)),
      m_bottomBar(new QWidget(this)),
      m_bottomCardsScrollArea(new QScrollArea(m_bottomBar)),
      m_rightBottomPanel(new QWidget(m_bottomBar)),
      m_openAllButton(new QToolButton(m_rightBottomPanel)),
      m_closeAllButton(new QToolButton(m_rightBottomPanel)),
      m_motorRpms(18, 0xFF),
      m_motorOnline(18, -1),
      m_motorForward(18, -1),
      m_motorSeedLow(18, false),
      m_motorRowCount(18)
{
    setObjectName("content");
    setGeometry(96, 48, 1184, 752);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_seedingTrackChart->setRoundedFrameEnabled(false);

    m_demoButton->setObjectName("demoControlButton");
    m_demoButton->setFixedSize(64, 64);
    m_demoButton->setIcon(resourceIcon("steering_wheel.png"));
    m_demoButton->setIconSize(QSize(64, 64));
    m_demoButton->setCheckable(true);
    m_demoButton->setAccessibleName("演示模式设置");
    m_demoButton->setCursor(Qt::PointingHandCursor);
    m_demoButton->setStyleSheet(
        "#demoControlButton { background: white; border: none; border-radius: 32px; padding: 0; }"
        "#demoControlButton:hover { background: #F9F9F9; }"
        "#demoControlButton:pressed { background: #EAEFF2; }");
    m_demoControlPanel->hide();
    connect(m_demoButton, &QToolButton::toggled, this, [this](bool visible) {
        m_demoControlPanel->setVisible(visible);
        updateChildLayout();
    });

    m_bottomBar->setObjectName("bottomBar");

    m_bottomCardsScrollArea->setObjectName("bottomCardsScrollArea");
    m_bottomCardsScrollArea->setWidgetResizable(false);
    m_bottomCardsScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_bottomCardsScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_bottomCardsScrollArea->setStyleSheet(
        "#bottomCardsScrollArea {"
        "    background-color: transparent;"
        "    border: none;"
        "}"
    );
    QScroller::grabGesture(m_bottomCardsScrollArea->viewport(), QScroller::LeftMouseButtonGesture);

    QWidget *bottomCardsContainer = new QWidget;
    bottomCardsContainer->setObjectName("bottomCardsContainer");
    QHBoxLayout *motorCardsLayout = new QHBoxLayout(bottomCardsContainer);
    motorCardsLayout->setContentsMargins(0, 0, 0, 0);
    motorCardsLayout->setSpacing(8);
    motorCardsLayout->setSizeConstraint(QLayout::SetFixedSize);
    m_bottomCardsScrollArea->setWidget(bottomCardsContainer);

    m_rightBottomPanel->setObjectName("rightBottomPanel");
    m_rightBottomPanel->setStyleSheet(
        "#rightBottomPanel {"
        "    border-left: 1px solid rgba(0, 0, 0, 38);"
        "}"
        "#rightBottomPanel QToolButton {"
        "    background-color: #00B74E;"
        "    border: none;"
        "    border-radius: 8px;"
        "    padding: 8px;"
        "    color: white;"
        "    font-family: MiSans;"
        "    font-size: 18px;"
        "    font-weight: 450;"
        "}"
        "#rightBottomPanel QToolButton:pressed {"
        "    background-color: #007B35;"
        "    border: 2px solid #005F29;"
        "    padding: 6px;"
        "    padding-top: 8px;"
        "    padding-bottom: 4px;"
        "}"
        "#rightBottomPanel QToolButton:disabled { background-color: #9DA2A8; color: white; }"
    );

    const QString rightButtonLabels[] = {
        "一键全开",
        "一键全关"
    };

    QToolButton *const rightButtons[] = {m_openAllButton, m_closeAllButton};
    for (int i = 0; i < 2; ++i) {
        QToolButton *button = rightButtons[i];
        button->setObjectName(i == 0 ? "openAllButton" : "closeAllButton");
        button->setGeometry(12, 4 + i * 62, 96, 52);
        button->setFixedSize(96, 52);
        button->setCursor(Qt::PointingHandCursor);
        button->setText(rightButtonLabels[i]);
        connect(button, &QToolButton::clicked, this, [this, i] {
            emit seedingControlRequested(i == 0);
        });
    }

    const QIcon coefficientIcon = coefficientSettingsIcon();
    for (int i = 0; i < 18; ++i) {
        QToolButton *card = new QToolButton(bottomCardsContainer);
        card->setObjectName(QString("seedingMotorCard%1").arg(i + 1));
        card->setFixedSize(120, 120);
        motorCardsLayout->addWidget(card);
        card->setCheckable(true);
        card->setCursor(Qt::PointingHandCursor);
        card->setFocusPolicy(Qt::NoFocus);
        const QString cardSelector = "#" + card->objectName();
        card->setStyleSheet(QString(
            "%1 {"
            "    background-color: rgba(157, 162, 168, 255);"
            "    border: 1px solid rgba(0, 0, 0, 38);"
            "    border-radius: 12px;"
            "    padding: 0;"
            "}"
            "%1:checked {"
            "    background-color: qlineargradient("
            "        spread: pad, x1: 0, y1: 0, x2: 0, y2: 1,"
            "        stop: 0 #00B938, stop: 1 #095113);"
            "}"
            "%1 QLabel {"
            "    background-color: transparent;"
            "    border: none;"
            "    color: #30373C;"
            "}"
        ).arg(cardSelector));
        m_motorCards.append(card);

        QLabel *onlineIndicator = new QLabel(card);
        onlineIndicator->setObjectName(QString("motorOnlineIndicator%1").arg(i + 1));
        onlineIndicator->setGeometry(6, 8, 8, 8);
        onlineIndicator->setAttribute(Qt::WA_TransparentForMouseEvents);

        QLabel *seedWarning = new QLabel(card);
        seedWarning->setObjectName(QString("motorSeedWarning%1").arg(i + 1));
        seedWarning->setGeometry(20, 4, 16, 16);
        seedWarning->setAttribute(Qt::WA_TransparentForMouseEvents);
        seedWarning->setPixmap(resourceIcon("remaining_warning.png").pixmap(16, 16));
        seedWarning->hide();

        const auto requestStartStop = [this, i] {
            if (i >= m_motorRowCount) return;
            spdlog::info("Motor card clicked: row={} online={} rpm={}",
                         i + 1, m_motorOnline[i], m_motorRpms[i]);
            // 底色由实际转速反馈决定，点击后恢复原色，等待新回包再更新。
            m_motorCards[i]->setChecked(m_motorOnline[i] == 1
                                       && m_motorRpms[i] > 0 && m_motorRpms[i] <= 100);
            // 有有效运行反馈时发送停止；未上报或离线时默认请求正转启动。
            const bool rotating = m_motorOnline[i] == 1
                && m_motorRpms[i] > 0 && m_motorRpms[i] <= 100;
            emit motorActionRequested(i, rotating ? 3 : 2);
        };
        connect(card, &QToolButton::clicked, this, requestStartStop);

        QToolButton *speedValueButton = new QToolButton(card);
        speedValueButton->setAttribute(Qt::WA_NoMousePropagation);
        speedValueButton->setObjectName(QString("motorSpeedValue%1").arg(i + 1));
        speedValueButton->setGeometry(16, 24, 88, 36);
        speedValueButton->setFixedSize(88, 36);
        speedValueButton->setText("0");
        speedValueButton->setCursor(Qt::PointingHandCursor);
        speedValueButton->setStyleSheet(
            "QToolButton {"
            "background-color: transparent;"
            "border: none;"
            "padding: 0;"
            "color: rgba(255, 255, 255, 255);"
            "font-family: \"Bebas Neue\";"
            "font-weight: 400;"
            "font-style: normal;"
            "line-height: 30px;"
            "text-align: center;"
            "}"
            "QToolButton[blocked=\"true\"] { color: #EB292F; }"
        );
        connect(speedValueButton, &QToolButton::clicked, this, requestStartStop);

        QLabel *speedUnit = new QLabel("rpm", card);
        speedUnit->setObjectName(QString("motorSpeedUnit%1").arg(i + 1));
        speedUnit->setGeometry(38, 60, 44, 16);
        speedUnit->setAlignment(Qt::AlignCenter);
        speedUnit->setStyleSheet(
            "background-color: transparent;"
            "border: none;"
            "color: rgba(255, 255, 255, 102);"
            "font-family: MiSans;"
            "font-size: 13px;"
            "font-weight: 380;"
            "line-height: 13px;"
        );

        QToolButton *coefficientButton = new QToolButton(card);
        coefficientButton->setObjectName(QString("motorCoefficientButton%1").arg(i + 1));
        coefficientButton->setGeometry(88, 0, 28, 24);
        coefficientButton->setIcon(coefficientIcon);
        coefficientButton->setIconSize(QSize(20, 20));
        coefficientButton->setAccessibleName(QString("第%1行播量系数").arg(i + 1));
        coefficientButton->setAttribute(Qt::WA_NoMousePropagation);
        coefficientButton->setCursor(Qt::PointingHandCursor);
        coefficientButton->setStyleSheet(
            "QToolButton { background: transparent; border: none; border-radius: 6px; padding: 0; }"
            "QToolButton:hover { background: rgba(255,255,255,30); }"
            "QToolButton:pressed { background: rgba(255,255,255,65); }");
        connect(coefficientButton, &QToolButton::clicked, this, [this, i] {
            emit motorCoefficientSettingsRequested(i);
        });

        QToolButton *rotationIndicator = new QToolButton(card);
        rotationIndicator->setObjectName(QString("motorRotationIndicator%1").arg(i + 1));
        rotationIndicator->setGeometry(48, 0, 24, 24);
        rotationIndicator->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        rotationIndicator->setFocusPolicy(Qt::NoFocus);
        rotationIndicator->setIconSize(QSize(24, 24));
        rotationIndicator->setStyleSheet(
            "background-color: transparent;"
            "border: none;"
            "padding: 0;"
        );

        QToolButton *directionButton = new QToolButton(card);
        directionButton->setAttribute(Qt::WA_NoMousePropagation);
        directionButton->setObjectName(QString("motorDirectionButton%1").arg(i + 1));
        directionButton->setGeometry(4, 76, 112, 40);
        directionButton->setCursor(Qt::PointingHandCursor);
        directionButton->setText("切到反转");
        directionButton->setStyleSheet(
            "QToolButton {"
            "    background-color: rgba(255, 255, 255, 204);"
            "    border: none;"
            "    border-radius: 8px;"
            "    padding: 8px;"
            "    color: #30373C;"
            "    font-family: MiSans;"
            "    font-size: 18px;"
            "    font-weight: 450;"
            "    font-style: normal;"
            "}"
            "QToolButton:pressed {"
            "    background-color: #C8D2CA;"
            "    border: 2px solid #899B8E;"
            "    padding: 6px;"
            "    padding-top: 8px;"
            "    padding-bottom: 4px;"
            "}"
        );

        connect(directionButton, &QToolButton::clicked, this, [this, i] {
            if (i >= m_motorRowCount) return;
            // 正在反转时切回正转，否则执行反转清堵；实际方向等待回包。
            const bool reversing = m_motorOnline[i] == 1 && m_motorRpms[i] > 0
                && m_motorRpms[i] <= 100 && m_motorForward[i] == 0;
            emit motorActionRequested(i, reversing ? 2 : 5);
        });
        updateMotorCard(i);
    }

    updateChildLayout();
}

void MainContentWidget::setDetailPanelVisible(bool visible)
{
    const int contentX = visible ? 372 : 96;
    setGeometry(contentX, 48, 1280 - contentX, 752);
    updateChildLayout();
}

void MainContentWidget::setTrajectoryColorRules(
    const QVector<TrajectoryColorRule> &rules,
    const QColor &shutdownColor)
{
    QVector<TrajectoryColorRule> renderRules = rules.mid(0, SeedTrajectoryWidget::kMaximumColorRules);
    renderRules.append(TrajectoryColorRule(shutdownColor));
    m_seedingTrackChart->setRules(renderRules);
}

void MainContentWidget::setControllerMotion(double speedKmh, bool seeding)
{
    // 将主控回传的km/h换算为m/s，驱动车辆绘制。
    m_seedingTrackChart->setMotion(speedKmh / 3.6, seeding);
}

void MainContentWidget::setSeedingParameters(int rows, double rowSpacingMeters, double plantSpacingMeters)
{
    m_seedingTrackChart->setSeedingParameters(rows, rowSpacingMeters, plantSpacingMeters);
}

bool MainContentWidget::markSeedingEvent(int row, quint8 value, quint16 code, quint8 sequence)
{
    return m_seedingTrackChart->markSeedingEvent(row, value, code, sequence);
}

DemoControlPanel *MainContentWidget::demoControlPanel() const
{
    return m_demoControlPanel;
}

void MainContentWidget::setMotorRowCount(int rowCount)
{
    if (rowCount < 1 || rowCount > m_motorCards.size() || rowCount == m_motorRowCount) return;
    const int retainedRows = qMin(rowCount, m_motorRowCount);
    m_motorRowCount = rowCount;
    for (int index = 0; index < m_motorCards.size(); ++index) {
        // 被移除及重新加入的行都等待新反馈，不能沿用此前的运行状态。
        if (index >= retainedRows) {
            m_motorOnline[index] = -1;
            m_motorRpms[index] = 0xFF;
            m_motorForward[index] = -1;
            m_motorSeedLow[index] = false;
        }
        updateMotorCard(index);
    }
    updateSeedingRows();
}

void MainContentWidget::invalidateMotorReports()
{
    m_motorOnline.fill(-1);
    m_motorRpms.fill(0xFF);
    m_motorForward.fill(-1);
    m_motorSeedLow.fill(false);
    for (int index = 0; index < m_motorCards.size(); ++index) updateMotorCard(index);
    updateSeedingRows();
}

void MainContentWidget::setMotorRpm(int motorIndex, quint16 rpm)
{
    if (motorIndex < 0 || motorIndex >= m_motorCards.size()) return;
    if (m_motorRpms[motorIndex] == rpm) return;
    m_motorRpms[motorIndex] = rpm;
    updateMotorCard(motorIndex);
    updateSeedingRows();
}

void MainContentWidget::setMotorOnline(int motorIndex, bool online)
{
    if (motorIndex < 0 || motorIndex >= m_motorCards.size()) return;
    if (m_motorOnline[motorIndex] == int(online)) return;
    m_motorOnline[motorIndex] = int(online);
    if (!online) {
        m_motorRpms[motorIndex] = 0xFF; // 离线后旧转速失效。
        setMotorDirection(motorIndex, false);
    }
    updateMotorCard(motorIndex);
    updateSeedingRows();
}

void MainContentWidget::updateSeedingRows()
{
    quint32 seedingMask = 0;
    for (int i = 0; i < m_motorRowCount; ++i) {
        if (m_motorOnline[i] != 1 || m_motorRpms[i] > 100) continue;
        if (m_motorRpms[i] > 0 && m_motorForward[i] == 1) seedingMask |= 1u << i;
    }
    m_seedingTrackChart->setSeedingRows(seedingMask);
}

void MainContentWidget::setMotorDirection(int motorIndex, bool forward)
{
    if (motorIndex < 0 || motorIndex >= m_motorCards.size()) return;
    const int direction = m_motorOnline[motorIndex] == 1 ? int(forward) : -1;
    if (m_motorForward[motorIndex] == direction) return;
    m_motorForward[motorIndex] = direction;
    updateMotorCard(motorIndex);
    updateSeedingRows();
}

void MainContentWidget::setMotorBlocked(int motorIndex, bool blocked)
{
    if (motorIndex < 0 || motorIndex >= m_motorCards.size()) return;
    QToolButton *value = m_motorCards[motorIndex]->findChild<QToolButton *>(
        QString("motorSpeedValue%1").arg(motorIndex + 1));
    if (value->property("blocked").toBool() == blocked) return;
    value->setProperty("blocked", blocked);
    value->style()->unpolish(value);
    value->style()->polish(value);
    value->update();
}

void MainContentWidget::setMotorSeedLow(int motorIndex, bool insufficient)
{
    if (motorIndex < 0 || motorIndex >= m_motorCards.size()) return;
    if (m_motorSeedLow[motorIndex] == insufficient) return;
    m_motorSeedLow[motorIndex] = insufficient;
    updateMotorCard(motorIndex);
}

void MainContentWidget::updateMotorCard(int motorIndex)
{
    QToolButton *card = m_motorCards[motorIndex];
    const bool visible = motorIndex < m_motorRowCount;
    const bool visibilityChanged = card->isHidden() == visible;
    card->setVisible(visible);
    if (visibilityChanged) emit motorVisibilityChanged(motorIndex, visible);
    if (!visible) return;

    const bool unavailable = m_motorOnline[motorIndex] != 1;
    const quint16 rpm = m_motorRpms[motorIndex];
    const bool rotating = !unavailable && rpm > 0 && rpm <= 100;
    const QString onlineText = unavailable ? "离线" : "在线";
    card->setChecked(rotating);
    QLabel *onlineIndicator = card->findChild<QLabel *>(
        QString("motorOnlineIndicator%1").arg(motorIndex + 1));
    const QString onlineStyle = QString("background: %1; border: none; border-radius: 4px;")
        .arg(unavailable ? "#EB292F" : "#2E89C9");
    if (onlineIndicator->styleSheet() != onlineStyle)
        onlineIndicator->setStyleSheet(onlineStyle);
    card->setAccessibleName(QString("第%1行：%2").arg(motorIndex + 1).arg(onlineText));
    const bool seedLow = !unavailable && m_motorSeedLow[motorIndex];
    card->findChild<QLabel *>(QString("motorSeedWarning%1").arg(motorIndex + 1))->setVisible(seedLow);
    QToolButton *speedValue = card->findChild<QToolButton *>(QString("motorSpeedValue%1").arg(motorIndex + 1));
    
    // 方向位0包含反转和停止；只有有效转速大于0时才显示方向图标。
    static const QIcon forwardIcon = resourceIcon("foreward.png");
    static const QIcon reverseIcon = resourceIcon("reversal.png");
    QIcon directionIcon;
    if (rotating) {
        if (m_motorForward[motorIndex] == 1) directionIcon = forwardIcon;
        else if (m_motorForward[motorIndex] == 0) directionIcon = reverseIcon;
    }
    QToolButton *indicator = card->findChild<QToolButton *>(
        QString("motorRotationIndicator%1").arg(motorIndex + 1));
    if (indicator->icon().cacheKey() != directionIcon.cacheKey())
        indicator->setIcon(directionIcon);
    QToolButton *directionButton = card->findChild<QToolButton *>(
        QString("motorDirectionButton%1").arg(motorIndex + 1));
    directionButton->setText(rotating && m_motorForward[motorIndex] == 0 ? "切到正转" : "切到反转");
    speedValue->setText(
        unavailable || rpm > 100
            ? "--"
            : QString::number(rpm));

    QFont speedFont = speedValue->font();
    speedFont.setPixelSize(speedValue->text().size() >= 4 ? 28 : 40);
    speedValue->setFont(speedFont);
}

void MainContentWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateChildLayout();
}

void MainContentWidget::updateChildLayout()
{
    const int innerWidth = width() - 16;
    const int cardsViewportWidth = innerWidth - 112 - 8;

    const int chartWidth = innerWidth - (m_demoButton->isChecked() ? 356 : 0);
    m_seedingTrackChart->setGeometry(8, 8, chartWidth, 600);
    m_demoControlPanel->move(8 + innerWidth - 356, 8);
    m_demoButton->move(8 + chartWidth - 80, 24);
    m_demoControlPanel->raise();
    m_demoButton->raise();
    m_trajectoryFrameOverlay->setGeometry(8, 8, innerWidth, 600);
    m_trajectoryFrameOverlay->raise();
    m_bottomBar->setGeometry(8, 624, innerWidth, 120);
    m_bottomCardsScrollArea->setGeometry(0, 0, cardsViewportWidth, 120);
    m_rightBottomPanel->setGeometry(cardsViewportWidth + 8, 0, 112, 120);
}
