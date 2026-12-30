// 模块说明：主界面、轨迹区域和各行电机卡片的显示与操作。
#include "language.h"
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
#include <QScrollBar>
#include <QScroller>
#include <QScrollerProperties>
#include <QSizePolicy>
#include <QStyle>
#include <QToolButton>
#include <QTimer>
#include <QVariant>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QtMath>
#include <spdlog/spdlog.h>

namespace {
QColor blendColor(const QColor &from, const QColor &to, qreal amount)
{
    return QColor(qRound(from.red() + (to.red() - from.red()) * amount),
                  qRound(from.green() + (to.green() - from.green()) * amount),
                  qRound(from.blue() + (to.blue() - from.blue()) * amount));
}

void setDirectionPressFeedback(QToolButton *button, bool active)
{
    if (button->property("pressFeedback").toBool() == active) return;
    button->setProperty("pressFeedback", active);
    button->style()->unpolish(button);
    button->style()->polish(button);
    button->update();
}

// 绿色显示当前整机操作状态；白底灰字显示仍可选择的另一操作。
class AllControlButton : public QToolButton
{
public:
    explicit AllControlButton(QWidget *parent) : QToolButton(parent)
    {
        QFont buttonFont("MiSans");
        buttonFont.setPixelSize(18);
        buttonFont.setWeight(QFont::DemiBold);
        setFont(buttonFont);
        m_transition.setDuration(280);
        m_transition.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_transition, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            const qreal progress = value.toReal();
            m_background = blendColor(m_startBackground, m_targetBackground, progress);
            m_textColor = blendColor(m_startText, m_targetText, progress);
            m_borderColor = blendColor(m_startBorder, m_targetBorder, progress);
            m_pulse = m_selected ? qSin(progress * 3.141592653589793) : 0.0;
            update();
        });
    }

    void setSelected(bool selected)
    {
        if (m_initialized && m_selected == selected) return;
        m_transition.stop();
        m_selected = selected;
        m_targetBackground = selected ? QColor("#00873D") : QColor("#FFFFFF");
        m_targetText = selected ? QColor("#FFFFFF") : QColor("#616970");
        m_targetBorder = selected ? QColor("#006A30") : QColor("#9CA5AB");
        if (!m_initialized) {
            m_initialized = true;
            m_background = m_targetBackground;
            m_textColor = m_targetText;
            m_borderColor = m_targetBorder;
            update();
            return;
        }
        m_startBackground = m_background;
        m_startText = m_textColor;
        m_startBorder = m_borderColor;
        m_pulse = 0.0;
        m_transition.setStartValue(0.0);
        m_transition.setEndValue(1.0);
        m_transition.start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor background = m_background;
        if (isDown() && isEnabled()) {
            background = blendColor(background, QColor("#86E2AA"), 0.55);
        }
        painter.setPen(QPen(m_borderColor, 1.5));
        painter.setBrush(background);
        painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 8, 8);
        if (m_pulse > 0.0) {
            painter.setPen(QPen(QColor(255, 255, 255, qRound(m_pulse * 220)), 2.5));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(QRectF(rect()).adjusted(4, 4, -4, -4), 6, 6);
        }
        if (hasFocus() && isEnabled()) {
            painter.setPen(QPen(QColor("#687178"), 1, Qt::DotLine));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(QRectF(rect()).adjusted(4, 4, -4, -4), 5, 5);
        }
        painter.setPen(m_textColor);
        painter.setFont(font());
        QRect textRect = rect();
        if (isDown() && isEnabled()) textRect.translate(0, 1);
        painter.drawText(textRect, Qt::AlignCenter, text());
    }

private:
    QVariantAnimation m_transition;
    QColor m_background = QColor("#FFFFFF");
    QColor m_textColor = QColor("#616970");
    QColor m_borderColor = QColor("#9CA5AB");
    QColor m_startBackground;
    QColor m_startText;
    QColor m_startBorder;
    QColor m_targetBackground;
    QColor m_targetText;
    QColor m_targetBorder;
    qreal m_pulse = 0.0;
    bool m_selected = false;
    bool m_initialized = false;
};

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
        painter.fillPath(corners, QColor("#E8EFEB"));
        painter.setPen(QPen(QColor("#FFFFFF"), 3));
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

QLabel *addDashboardCard(QHBoxLayout *layout, QWidget *parent,
                         const QString &title, const QString &unit,
                         const QString &objectName, const QString &initialValue)
{
    QWidget *card = new QWidget(parent);
    card->setObjectName("dashboardCard");
    card->setAttribute(Qt::WA_TransparentForMouseEvents);
    card->setStyleSheet(
        "#dashboardCard { background: rgba(255,255,255,238);"
        " border: 1px solid #D8E5DE; border-radius: 10px; }");
    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(12, 5, 12, 5);
    cardLayout->setSpacing(0);

    QLabel *heading = new QLabel(title, card);
    heading->setStyleSheet(
        "background: transparent; border: none; color: #52665C;"
        "font-family: MiSans; font-size: 13px; font-weight: 600;");
    cardLayout->addWidget(heading);

    QHBoxLayout *numbers = new QHBoxLayout;
    numbers->setContentsMargins(0, 0, 0, 0);
    numbers->setSpacing(5);
    QLabel *value = new QLabel(initialValue, card);
    value->setObjectName(objectName);
    value->setAccessibleName(title);
    value->setStyleSheet(
        "background: transparent; border: none; color: #173C2B;"
        "font-family: MiSans; font-size: 23px; font-weight: 700;");
    QLabel *unitLabel = new QLabel(unit, card);
    unitLabel->setStyleSheet(
        "background: transparent; border: none; color: #52665C;"
        "font-family: MiSans; font-size: 12px; font-weight: 600;");
    numbers->addWidget(value, 0, Qt::AlignBottom);
    numbers->addWidget(unitLabel, 0, Qt::AlignBottom);
    numbers->addStretch();
    cardLayout->addLayout(numbers);
    layout->addWidget(card, 1);
    return value;
}

}

// 创建主界面指标、轨迹和电机卡片，并连接用户操作。
MainContentWidget::MainContentWidget(QWidget *parent)
    : QWidget(parent),
      m_seedingTrackChart(new SeedTrajectoryWidget(this)),
      m_demoControlPanel(new DemoControlPanel(this)),
      m_demoButton(new QToolButton(this)),
      m_trajectoryFrameOverlay(new TrajectoryFrameOverlay(this)),
      m_chartHeader(new QWidget(this)),
      m_dashboard(new QWidget(this)),
      m_dashboardSpeed(nullptr),
      m_dashboardArea(nullptr),
      m_dashboardPressure(nullptr),
      m_bottomBar(new QWidget(this)),
      m_bottomCardsScrollArea(new QScrollArea(m_bottomBar)),
      m_cardScrollHint(new QLabel(this)),
      m_rightBottomPanel(new QWidget(m_bottomBar)),
      m_openAllButton(new AllControlButton(m_rightBottomPanel)),
      m_closeAllButton(new AllControlButton(m_rightBottomPanel)),
      m_motorRpms(18, 0xFF),
      m_motorOnline(18, -1),
      m_motorForward(18, -1),
      m_motorSeedLow(18, false),
      m_motorStartRequested(18, false),
      m_motorRowCount(18)
{
    setObjectName("content");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet("#content { background: #E8EFEB; }");
    setGeometry(96, 48, 1184, 752);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_seedingTrackChart->setRoundedFrameEnabled(false);

    // Reserve a separate header so the metrics do not cover trajectory points.
    m_chartHeader->setObjectName("trajectoryHeader");
    m_chartHeader->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_chartHeader->setAttribute(Qt::WA_StyledBackground, true);
    m_chartHeader->setStyleSheet("#trajectoryHeader { background: #F2F8F4; }");

    m_dashboard->setObjectName("dashboardMetrics");
    m_dashboard->setAttribute(Qt::WA_TransparentForMouseEvents);
    QHBoxLayout *dashboardLayout = new QHBoxLayout(m_dashboard);
    dashboardLayout->setContentsMargins(0, 0, 0, 0);
    dashboardLayout->setSpacing(8);
    m_dashboardSpeed = addDashboardCard(dashboardLayout, m_dashboard,
        Language::text("车速"), QStringLiteral("km/h"), "dashboardSpeed", "--");
    m_dashboardArea = addDashboardCard(dashboardLayout, m_dashboard,
        Language::text("作业面积"), Language::text("亩"), "dashboardArea", "0.000");
    m_dashboardPressure = addDashboardCard(dashboardLayout, m_dashboard,
        Language::text("负压"), QStringLiteral("kPa"), "dashboardPressure", "--");

    m_demoButton->setObjectName("demoControlButton");
    m_demoButton->setFixedSize(64, 64);
    m_demoButton->setIcon(resourceIcon("steering_wheel.png"));
    m_demoButton->setIconSize(QSize(64, 64));
    m_demoButton->setCheckable(true);
    m_demoButton->setAccessibleName(Language::text("演示模式设置"));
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
    QScroller *cardScroller = QScroller::scroller(m_bottomCardsScrollArea->viewport());
    QScrollerProperties scrollProperties = cardScroller->scrollerProperties();
    // Show a button press immediately, even for a brief tap.
    scrollProperties.setScrollMetric(QScrollerProperties::MousePressEventDelay, 0.0);
    cardScroller->setScrollerProperties(scrollProperties);
    connect(cardScroller, &QScroller::stateChanged, this, [this](QScroller::State state) {
        if (state != QScroller::Dragging) return;
        // A swipe must cancel any button already pressed, without firing its action.
        for (QToolButton *button : m_bottomCardsScrollArea->findChildren<QToolButton *>()) {
            if (!button->isDown()) continue;
            button->setDown(false);
            if (button->property("pressFeedback").isValid())
                setDirectionPressFeedback(button, false);
        }
    });
    m_cardScrollHint->setObjectName("motorCardsScrollHint");
    m_cardScrollHint->setFixedSize(310, 16);
    m_cardScrollHint->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_cardScrollHint->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_cardScrollHint->setStyleSheet(
        "background-color: #D8E6DD; color: #294B39; border: none; border-radius: 6px;"
        "padding-left: 8px; font-family: MiSans; font-size: 12px; font-weight: 600;");
    m_cardScrollHint->hide();
    connect(m_bottomCardsScrollArea->horizontalScrollBar(), &QScrollBar::rangeChanged,
            this, [this](int, int) { updateScrollHint(); });
    connect(m_bottomCardsScrollArea->horizontalScrollBar(), &QScrollBar::valueChanged,
            this, [this](int) { updateScrollHint(); });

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
    );

    const QString rightButtonLabels[] = {
        Language::text("一键全开"),
        Language::text("一键全关")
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
            setAllMotorStartRequested(i == 0);
            emit seedingControlRequested(i == 0);
        });
    }

    const QIcon coefficientIcon = coefficientSettingsIcon();
    for (int i = 0; i < 18; ++i) {
        QToolButton *card = new QToolButton(bottomCardsContainer);
        card->setObjectName(QString("seedingMotorCard%1").arg(i + 1));
        card->setFixedSize(140, 120);
        motorCardsLayout->addWidget(card);
        card->setCheckable(true);
        card->setCursor(Qt::PointingHandCursor);
        card->setFocusPolicy(Qt::NoFocus);
        const QString cardSelector = "#" + card->objectName();
        card->setStyleSheet(QString(
            "%1 {"
            "    background-color: #5C6970;"
            "    border: 1px solid #526068;"
            "    border-radius: 12px;"
            "    padding: 0;"
            "}"
            "%1:checked {"
            "    background-color: qlineargradient("
            "        spread: pad, x1: 0, y1: 0, x2: 0, y2: 1,"
            "        stop: 0 #008C45, stop: 1 #075A32);"
            "}"
            "%1:pressed { border: 2px solid #C3EED4; }"
            "%1 QLabel {"
            "    background-color: transparent;"
            "    border: none;"
            "    color: #30373C;"
            "}"
        ).arg(cardSelector));
        m_motorCards.append(card);

        QLabel *rowLabel = new QLabel(Language::text("%1行").arg(i + 1), card);
        rowLabel->setObjectName(QString("motorRowLabel%1").arg(i + 1));
        rowLabel->setGeometry(4, 3, 35, 20);
        rowLabel->setAlignment(Qt::AlignCenter);
        rowLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        rowLabel->setStyleSheet(
            "background: rgba(0,0,0,120); color: white; border: none; border-radius: 5px;"
            "font-family: MiSans; font-size: 14px; font-weight: 600;");

        QLabel *statusLabel = new QLabel(card);
        statusLabel->setObjectName(QString("motorOnlineStatus%1").arg(i + 1));
        statusLabel->setGeometry(41, 3, 60, 20);
        statusLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        statusLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        statusLabel->setStyleSheet(
            "background: rgba(0,0,0,120); color: white; border: none; border-radius: 5px;"
            "padding-right: 3px; font-family: MiSans; font-size: 14px; font-weight: 600;");
        if (Language::englishFlag())
            statusLabel->setStyleSheet(statusLabel->styleSheet() + "font-size: 12px;");

        QLabel *onlineIndicator = new QLabel(card);
        onlineIndicator->setObjectName(QString("motorOnlineIndicator%1").arg(i + 1));
        onlineIndicator->setGeometry(44, 9, 8, 8);
        onlineIndicator->setAttribute(Qt::WA_TransparentForMouseEvents);

        QLabel *seedWarning = new QLabel(card);
        seedWarning->setObjectName(QString("motorSeedWarning%1").arg(i + 1));
        seedWarning->setGeometry(102, 4, 16, 16);
        seedWarning->setAttribute(Qt::WA_TransparentForMouseEvents);
        seedWarning->setPixmap(resourceIcon("remaining_warning.png").pixmap(16, 16));
        seedWarning->hide();

        const auto requestStartStop = [this, i] {
            if (i >= m_motorRowCount || m_motorOnline[i] != 1) {
                m_motorCards[i]->setChecked(m_motorStartRequested[i]);
                return;
            }
            spdlog::info("Motor card clicked: row={} online={} rpm={}",
                         i + 1, m_motorOnline[i], m_motorRpms[i]);
            // 在线时按上次操作切换启停，无需等待转速反馈。
            m_motorStartRequested[i] = !m_motorStartRequested[i];
            m_motorCards[i]->setChecked(m_motorStartRequested[i]);
            updateAllMotorButtons();
            emit motorActionRequested(i, m_motorStartRequested[i] ? 2 : 3);
        };
        connect(card, &QToolButton::clicked, this, requestStartStop);

        QToolButton *speedValueButton = new QToolButton(card);
        speedValueButton->setAttribute(Qt::WA_NoMousePropagation);
        speedValueButton->setObjectName(QString("motorSpeedValue%1").arg(i + 1));
        speedValueButton->setGeometry(5, 24, 82, 36);
        speedValueButton->setFixedSize(82, 36);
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
            "QToolButton:pressed { background-color: rgba(255,255,255,35); border-radius: 8px; }"
            "QToolButton[blocked=\"true\"] { background-color: #A61920; color: white; border-radius: 8px; }"
            "QToolButton[blocked=\"true\"]:pressed { background-color: #C52B32; }"
        );
        connect(speedValueButton, &QToolButton::clicked, this, requestStartStop);

        QLabel *speedUnit = new QLabel("rpm", card);
        speedUnit->setObjectName(QString("motorSpeedUnit%1").arg(i + 1));
        speedUnit->setGeometry(24, 59, 44, 15);
        speedUnit->setAlignment(Qt::AlignCenter);
        speedUnit->setStyleSheet(
            "background-color: transparent;"
            "border: none;"
            "color: rgba(255, 255, 255, 230);"
            "font-family: MiSans;"
            "font-size: 13px;"
            "font-weight: 380;"
            "line-height: 13px;"
        );

        QToolButton *coefficientButton = new QToolButton(card);
        coefficientButton->setObjectName(QString("motorCoefficientButton%1").arg(i + 1));
        coefficientButton->setGeometry(92, 26, 44, 44);
        coefficientButton->setIcon(coefficientIcon);
        coefficientButton->setIconSize(QSize(20, 20));
        coefficientButton->setAccessibleName(Language::text("第%1行播量系数").arg(i + 1));
        coefficientButton->setAttribute(Qt::WA_NoMousePropagation);
        coefficientButton->setCursor(Qt::PointingHandCursor);
        coefficientButton->setStyleSheet(
            "QToolButton { background: rgba(0,0,0,65); border: none; border-radius: 8px; padding: 0; }"
            "QToolButton:hover { background: rgba(255,255,255,30); }"
            "QToolButton:pressed { background: rgba(255,255,255,65); }");
        connect(coefficientButton, &QToolButton::clicked, this, [this, i] {
            emit motorCoefficientSettingsRequested(i);
        });

        QToolButton *rotationIndicator = new QToolButton(card);
        rotationIndicator->setObjectName(QString("motorRotationIndicator%1").arg(i + 1));
        rotationIndicator->setGeometry(119, 3, 20, 20);
        rotationIndicator->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        rotationIndicator->setFocusPolicy(Qt::NoFocus);
        rotationIndicator->setIconSize(QSize(20, 20));
        rotationIndicator->setStyleSheet(
            "background-color: transparent;"
            "border: none;"
            "padding: 0;"
        );

        QToolButton *directionButton = new QToolButton(card);
        directionButton->setAttribute(Qt::WA_NoMousePropagation);
        directionButton->setObjectName(QString("motorDirectionButton%1").arg(i + 1));
        directionButton->setGeometry(5, 74, 130, 44);
        directionButton->setCursor(Qt::PointingHandCursor);
        directionButton->setText(Language::text("切到反转"));
        directionButton->setProperty("pressFeedback", false);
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
            "QToolButton:pressed, QToolButton[pressFeedback=\"true\"] {"
            "    background-color: #276F9F;"
            "    color: white;"
            "    border: 2px solid #19567F;"
            "    padding: 6px;"
            "    padding-top: 8px;"
            "    padding-bottom: 4px;"
            "}"
        );

        QTimer *directionReleaseTimer = new QTimer(directionButton);
        directionReleaseTimer->setSingleShot(true);
        directionReleaseTimer->setInterval(140);
        connect(directionButton, &QToolButton::pressed, directionButton,
                [directionButton, directionReleaseTimer] {
            directionReleaseTimer->stop();
            setDirectionPressFeedback(directionButton, true);
        });
        connect(directionButton, &QToolButton::released, directionReleaseTimer,
                QOverload<>::of(&QTimer::start));
        connect(directionReleaseTimer, &QTimer::timeout, directionButton,
                [directionButton] { setDirectionPressFeedback(directionButton, false); });

        connect(directionButton, &QToolButton::clicked, this, [this, i] {
            if (i >= m_motorRowCount || m_motorOnline[i] != 1) return;
            // 正在反转时切回正转，否则执行反转清堵；实际方向等待回包。
            const bool reversing = m_motorRpms[i] > 0
                && m_motorRpms[i] <= 100 && m_motorForward[i] == 0;
            m_motorStartRequested[i] = true;
            m_motorCards[i]->setChecked(true);
            updateAllMotorButtons();
            emit motorActionRequested(i, reversing ? 2 : 5);
        });
        updateMotorCard(i);
    }

    updateAllMotorButtons();
    updateChildLayout();
}

// 侧边详情展开时调整主界面可用空间。
void MainContentWidget::setDetailPanelVisible(bool visible)
{
    const int contentX = visible ? 372 : 96;
    setGeometry(contentX, 48, 1280 - contentX, 752);
    updateChildLayout();
}

// 将设置中的轨迹规则同步到绘图控件。
void MainContentWidget::setTrajectoryColorRules(
    const QVector<TrajectoryColorRule> &rules,
    const QColor &shutdownColor)
{
    QVector<TrajectoryColorRule> renderRules = rules.mid(0, SeedTrajectoryWidget::kMaximumColorRules);
    renderRules.append(TrajectoryColorRule(shutdownColor));
    m_seedingTrackChart->setRules(renderRules);
}

// 把主控反馈的速度和播种状态送到轨迹模块。
void MainContentWidget::setControllerMotion(double speedKmh, bool seeding)
{
    // 将主控回传的km/h换算为m/s，驱动车辆绘制。
    m_seedingTrackChart->setMotion(speedKmh / 3.6, seeding);
}

void MainContentWidget::setDashboardSpeed(const QString &value)
{
    m_dashboardSpeed->setText(value);
}

void MainContentWidget::setDashboardArea(const QString &value)
{
    m_dashboardArea->setText(value);
}

void MainContentWidget::setDashboardPressure(const QString &value)
{
    m_dashboardPressure->setText(value);
}

// 同步行数、行距和株距，用于轨迹点计算。
void MainContentWidget::setSeedingParameters(int rows, double rowSpacingMeters, double plantSpacingMeters)
{
    m_seedingTrackChart->setSeedingParameters(rows, rowSpacingMeters, plantSpacingMeters);
}

// 向轨迹模块提交异常事件并返回是否为新事件。
bool MainContentWidget::markSeedingEvent(int row, quint8 value, quint16 code, quint8 sequence)
{
    return m_seedingTrackChart->markSeedingEvent(row, value, code, sequence);
}

DemoControlPanel *MainContentWidget::demoControlPanel() const
{
    return m_demoControlPanel;
}

// 调整配置行数并处理不再有效的行反馈。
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
            m_motorStartRequested[index] = false;
        }
        updateMotorCard(index);
    }
    updateSeedingRows();
    updateAllMotorButtons();
    updateScrollHint();
}

// 记录全体启停请求并更新按钮状态；请求本身不是设备反馈。
void MainContentWidget::setAllMotorStartRequested(bool start)
{
    m_motorStartRequested.fill(start);
    for (QToolButton *card : m_motorCards)
        card->setChecked(start);
    updateAllMotorButtons();
}

// 根据记录的启停请求刷新全开、全关按钮的外观与可用性。
void MainContentWidget::updateAllMotorButtons()
{
    bool allStarted = true;
    bool allStopped = true;
    for (int index = 0; index < m_motorRowCount; ++index) {
        allStarted = allStarted && m_motorStartRequested[index];
        allStopped = allStopped && !m_motorStartRequested[index];
    }
    m_openAllButton->setEnabled(!allStarted);
    m_closeAllButton->setEnabled(!allStopped);
    static_cast<AllControlButton *>(m_openAllButton)->setSelected(allStarted);
    static_cast<AllControlButton *>(m_closeAllButton)->setSelected(allStopped);
}

// 清除失效的电机反馈，让界面等待新的上报。
void MainContentWidget::invalidateMotorReports()
{
    m_motorOnline.fill(-1);
    m_motorRpms.fill(0xFF);
    m_motorForward.fill(-1);
    m_motorSeedLow.fill(false);
    for (int index = 0; index < m_motorCards.size(); ++index) updateMotorCard(index);
    updateSeedingRows();
}

// 接收指定行转速并刷新卡片。
void MainContentWidget::setMotorRpm(int motorIndex, quint16 rpm)
{
    if (motorIndex < 0 || motorIndex >= m_motorCards.size()) return;
    if (m_motorRpms[motorIndex] == rpm) return;
    m_motorRpms[motorIndex] = rpm;
    updateMotorCard(motorIndex);
    updateSeedingRows();
}

// 接收指定行在线状态，并同步轨迹所需的运行行掩码。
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

// 按各行反馈生成参与轨迹绘制的行位图。
void MainContentWidget::updateSeedingRows()
{
    // 轨迹仅使用已上报在线、正转且转速在有效范围内的行。
    quint32 seedingMask = 0;
    for (int i = 0; i < m_motorRowCount; ++i) {
        if (m_motorOnline[i] != 1 || m_motorRpms[i] > 100) continue;
        if (m_motorRpms[i] > 0 && m_motorForward[i] == 1) seedingMask |= 1u << i;
    }
    m_seedingTrackChart->setSeedingRows(seedingMask);
}

// 接收指定行方向反馈并刷新相关显示。
void MainContentWidget::setMotorDirection(int motorIndex, bool forward)
{
    if (motorIndex < 0 || motorIndex >= m_motorCards.size()) return;
    const int direction = m_motorOnline[motorIndex] == 1 ? int(forward) : -1;
    if (m_motorForward[motorIndex] == direction) return;
    m_motorForward[motorIndex] = direction;
    updateMotorCard(motorIndex);
    updateSeedingRows();
}

// 记录指定行堵转故障状态。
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

// 记录指定行种箱不足反馈。
void MainContentWidget::setMotorSeedLow(int motorIndex, bool insufficient)
{
    if (motorIndex < 0 || motorIndex >= m_motorCards.size()) return;
    if (m_motorSeedLow[motorIndex] == insufficient) return;
    m_motorSeedLow[motorIndex] = insufficient;
    updateMotorCard(motorIndex);
}

// 综合在线、转速、方向和故障信息刷新单行卡片。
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
    const QString onlineText = m_motorOnline[motorIndex] < 0 ? Language::text("未上报")
        : (unavailable ? Language::text("离线") : Language::text("在线"));
    card->setChecked(m_motorStartRequested[motorIndex]);
    QLabel *onlineIndicator = card->findChild<QLabel *>(
        QString("motorOnlineIndicator%1").arg(motorIndex + 1));
    const QString onlineStyle = QString("background: %1; border: none; border-radius: 4px;")
        .arg(m_motorOnline[motorIndex] < 0 ? "#FFBD2E" : (unavailable ? "#FF5F57" : "#36B7FF"));
    if (onlineIndicator->styleSheet() != onlineStyle)
        onlineIndicator->setStyleSheet(onlineStyle);
    card->findChild<QLabel *>(QString("motorOnlineStatus%1").arg(motorIndex + 1))->setText(onlineText);
    card->setAccessibleName(Language::text("第%1行：%2").arg(motorIndex + 1).arg(onlineText));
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
    directionButton->setText(rotating && m_motorForward[motorIndex] == 0 ? Language::text("切到正转") : Language::text("切到反转"));
    speedValue->setText(
        unavailable || rpm > 100
            ? "--"
            : QString::number(rpm));

    QFont speedFont = speedValue->font();
    speedFont.setPixelSize(speedValue->text().size() >= 4 ? 28 : 40);
    speedValue->setFont(speedFont);
}

// 窗口尺寸变化时重新计算子控件布局。
void MainContentWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateChildLayout();
}

// 根据电机列表的滚动范围调整提示。
void MainContentWidget::updateScrollHint()
{
    const QScrollBar *scroll = m_bottomCardsScrollArea->horizontalScrollBar();
    const bool overflowing = scroll->maximum() > 0;
    m_cardScrollHint->setVisible(overflowing);
    if (!overflowing) return;

    const int left = scroll->value();
    const int right = left + m_bottomCardsScrollArea->viewport()->width();
    int first = 0;
    int last = 0;
    for (int i = 0; i < m_motorRowCount && i < m_motorCards.size(); ++i) {
        const QRect bounds = m_motorCards[i]->geometry();
        if (bounds.right() >= left && bounds.left() < right) {
            if (first == 0) first = i + 1;
            last = i + 1;
        }
    }
    if (first > 0) {
        m_cardScrollHint->setText(Language::text("第 %1–%2 行 / 共 %3 行   ← 左右滑动 →")
            .arg(first).arg(last).arg(m_motorRowCount));
    }
}

// 按照当前窗口和侧栏尺寸调整主界面布局。
void MainContentWidget::updateChildLayout()
{
    const int innerWidth = width() - 16;
    const int cardsViewportWidth = innerWidth - 112 - 8;

    const int chartWidth = innerWidth - (m_demoButton->isChecked() ? 356 : 0);
    m_chartHeader->setGeometry(8, 8, chartWidth, 78);
    m_seedingTrackChart->setGeometry(8, 86, chartWidth, 522);
    m_dashboard->setGeometry(22, 22, qMin(570, qMax(0, chartWidth - 112)), 64);
    m_demoControlPanel->move(8 + innerWidth - 356, 8);
    m_demoButton->move(8 + chartWidth - 80, 24);
    m_chartHeader->raise();
    m_demoControlPanel->raise();
    m_demoButton->raise();
    m_trajectoryFrameOverlay->setGeometry(8, 8, innerWidth, 600);
    m_trajectoryFrameOverlay->raise();
    m_dashboard->raise();
    m_cardScrollHint->move(16, 608);
    m_cardScrollHint->raise();
    m_bottomBar->setGeometry(8, 624, innerWidth, 120);
    m_bottomCardsScrollArea->setGeometry(0, 0, cardsViewportWidth, 120);
    m_rightBottomPanel->setGeometry(cardsViewportWidth + 8, 0, 112, 120);
    updateScrollHint();
}
