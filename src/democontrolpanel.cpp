// 模块说明：主界面的辅助控制面板及相关状态显示。
#include "language.h"
#include "democontrolpanel.h"
#include "parameterpage.h"

#include <QFont>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSlider>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

QFont panelFont(int pixelSize, const QString &style = "Medium")
{
    QFont font("MiSans");
    font.setStyleName(style);
    font.setPixelSize(pixelSize);
    font.setLetterSpacing(QFont::AbsoluteSpacing, 0);
    return font;
}

QIcon emergencyStopIcon()
{
    QPixmap image(72, 72);
    image.setDevicePixelRatio(2);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    QPolygonF outline;
    outline << QPointF(11, 2.5) << QPointF(25, 2.5)
            << QPointF(33.5, 11) << QPointF(33.5, 25)
            << QPointF(25, 33.5) << QPointF(11, 33.5)
            << QPointF(2.5, 25) << QPointF(2.5, 11);
    painter.setPen(QPen(Qt::white, 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    painter.drawPolygon(outline);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::white);
    painter.drawRoundedRect(QRectF(12, 12, 12, 12), 1.5, 1.5);
    return QIcon(image);
}

// Keep QSlider's keyboard, wheel and accessibility support, with the design's
// 40px hit area, signed fill from zero and custom handle.
class DemoSlider : public QSlider
{
public:
    DemoSlider(bool steering, QWidget *parent)
        : QSlider(Qt::Horizontal, parent), m_steering(steering)
    {
        setFixedSize(300, 64);
        setRange(steering ? -25 : -10, steering ? 25 : 20);
        setSingleStep(1);
        setPageStep(5);
        setCursor(Qt::PointingHandCursor);
        setAccessibleName(steering ? Language::text("转向角度") : Language::text("速度"));
        setFont(panelFont(18));
    }

    int handleCenter() const
    {
        return positionForValue(value());
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        const QRectF track(0, 12, width(), 16);
        QPainterPath clip;
        clip.addRoundedRect(track, 4, 4);
        painter.setClipPath(clip);
        painter.fillRect(track, QColor(5, 80, 101, 38));

        const int zero = positionForValue(0);
        const int handle = handleCenter();
        const QColor active = m_steering ? QColor("#00A3F5")
                              : QColor(value() < 0 ? "#F58A00" : "#00C59B");
        painter.fillRect(QRectF(qMin(zero, handle), 12, qAbs(handle - zero), 16), active);
        painter.fillRect(QRectF(zero - 3, 12, 6, 16), Qt::white);
        painter.fillRect(QRectF(zero - 1, 12, 2, 16), QColor("#575E66"));
        painter.setClipping(false);

        painter.drawPixmap(QRect(handle - 20, 0, 40, 40), QPixmap(":/images/handle.png"));

        painter.setPen(QColor("#111111"));
        painter.setFont(font());
        painter.drawText(QRect(0, 40, 70, 24), Qt::AlignLeft | Qt::AlignVCenter,
                         m_steering ? "-25°" : "-10");
        if (m_steering) {
            painter.drawText(QRect(115, 40, 70, 24), Qt::AlignCenter, "0°");
        }
        painter.drawText(QRect(230, 40, 70, 24), Qt::AlignRight | Qt::AlignVCenter,
                         m_steering ? "25°" : "20");
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton || event->pos().y() >= 40) {
            event->ignore();
            return;
        }
        setFocus(Qt::MouseFocusReason);
        m_dragOffset = qAbs(event->pos().x() - handleCenter()) <= 20
                           ? event->pos().x() - handleCenter() : 0;
        setSliderDown(true);
        moveHandle(event->pos().x());
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (isSliderDown()) {
            moveHandle(event->pos().x());
            event->accept();
        } else {
            event->ignore();
        }
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && isSliderDown()) {
            moveHandle(event->pos().x());
            setSliderDown(false);
            event->accept();
        } else {
            event->ignore();
        }
    }

private:
    int positionForValue(int sliderValue) const
    {
        return 20 + QStyle::sliderPositionFromValue(m_steering ? -25 : -10,
                                                   m_steering ? 25 : 20,
                                                   sliderValue, width() - 40);
    }

    void moveHandle(int x)
    {
        setValue(QStyle::sliderValueFromPosition(m_steering ? -25 : -10,
                                                m_steering ? 25 : 20,
                                                x - m_dragOffset - 20, width() - 40));
    }

    bool m_steering;
    int m_dragOffset = 0;
};

QWidget *makeCard(const QString &name, int height, const QString &title,
                  const QString &icon, QWidget *parent)
{
    QWidget *card = new QWidget(parent);
    card->setObjectName(name);
    card->setFixedSize(332, height);
    card->setStyleSheet(QString(
        "#%1 { background: white; border: 1px solid #CDDDD3; border-radius: 12px; }")
        .arg(name));

    QLabel *image = new QLabel(card);
    image->setGeometry(12, 12, 36, 36);
    image->setAlignment(Qt::AlignCenter);
    image->setPixmap(QPixmap(":/images/" + icon));
    QLabel *label = new QLabel(title, card);
    label->setGeometry(56, 8, 160, 44);
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    label->setFont(panelFont(22));
    return card;
}

} // namespace

// 创建面板控件并连接模式、速度及辅助操作。
DemoControlPanel::DemoControlPanel(QWidget *parent)
    : QWidget(parent),
      m_raiseButton(nullptr),
      m_steeringSlider(nullptr),
      m_speedSlider(nullptr),
      m_speedBubble(new QWidget(this)),
      m_speedDirection(new QLabel(m_speedBubble)),
      m_speedValue(new QLabel(m_speedBubble)),
      m_bubbleTimer(new QTimer(this))
{
    setObjectName("demoControlPanel");
    setAttribute(Qt::WA_StyledBackground, true);
    setFixedSize(356, 600);
    setStyleSheet(
        "#demoControlPanel { background: #F0F5F2; color: #18372A; }"
        "#demoControlPanel QLabel { color: #111111; background: transparent; border: none; }");
    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setOffset(-8, 0);
    shadow->setBlurRadius(12);
    shadow->setColor(QColor(0, 0, 0, 13));
    setGraphicsEffect(shadow);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    QWidget *header = new QWidget(this);
    header->setObjectName("demoPanelHeader");
    header->setStyleSheet("#demoPanelHeader { background: #E2EEE7; border-bottom: 1px solid #C9DBD0; }");
    header->setFixedHeight(64);
    QHBoxLayout *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(20, 0, 20, 0);
    QLabel *title = new QLabel(Language::text("地头控制"), header);
    title->setFixedSize(132, 29);
    title->setFont(panelFont(22));
    headerLayout->addWidget(title);
    headerLayout->addStretch();
    QToolButton *emergencyStopButton = new QToolButton(header);
    emergencyStopButton->setObjectName("emergencyStopButton");
    emergencyStopButton->setText(Language::text("急停"));
    emergencyStopButton->setIcon(emergencyStopIcon());
    emergencyStopButton->setIconSize(QSize(36, 36));
    emergencyStopButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    emergencyStopButton->setFixedSize(148, 52);
    emergencyStopButton->setAccessibleName(Language::text("整机急停"));
    emergencyStopButton->setCursor(Qt::PointingHandCursor);
    emergencyStopButton->setFont(panelFont(24, "Demibold"));
    emergencyStopButton->setStyleSheet(
        "QToolButton {"
        " background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #DE303A, stop:1 #C21724);"
        " color: white; border: 2px solid #A50F1B; border-radius: 12px; padding: 2px 8px; }"
        "QToolButton:hover { background: qlineargradient(x1:0, y1:0, x2:0, y2:1,"
        " stop:0 #EB414A, stop:1 #CF1B28); }"
        "QToolButton:pressed { background: #AA1420; border-color: #7D0B14;"
        " padding-top: 4px; padding-bottom: 0; }");
    connect(emergencyStopButton, &QToolButton::clicked, this, &DemoControlPanel::emergencyStopRequested);
    headerLayout->addWidget(emergencyStopButton);
    layout->addWidget(header);

    QWidget *content = new QWidget(this);
    content->setFixedHeight(264);
    QVBoxLayout *cards = new QVBoxLayout(content);
    cards->setContentsMargins(12, 0, 12, 0);
    cards->setSpacing(12);
    QWidget *permissionCard = makeCard("permissionCard", 126, Language::text("权限"), "settings.png", content);
    const QString permissionNames[] = {Language::text("农户"), Language::text("维修"), Language::text("管理员")};
    for (int level = 0; level < 3; ++level) {
        QToolButton *button = new QToolButton(permissionCard);
        button->setObjectName(QString("permissionButton%1").arg(level));
        button->setText(permissionNames[level]);
        button->setAccessibleName(Language::englishFlag() ? permissionNames[level] + " access" : permissionNames[level] + Language::text("权限"));
        button->setGeometry(12 + level * 104, 60, 100, 54);
        button->setFont(panelFont(18));
        button->setCursor(Qt::PointingHandCursor);
        m_permissionButtons[level] = button;
        connect(button, &QToolButton::clicked, this, [this, level] {
            emit permissionChangeRequested(level);
        });
    }
    setPermissionLevel(-1); // 尚未设置，不假定主控当前权限。
    cards->addWidget(permissionCard);
    QWidget *implementCard = makeCard("demoImplementCard", 126, Language::text("地头"), "equipment.png", content);
    m_raiseButton = new QToolButton(implementCard);
    m_raiseButton->setObjectName("raiseImplementButton");
    m_raiseButton->setText(Language::text("抬播"));
    m_raiseButton->setGeometry(12, 60, 154, 54);
    m_lowerButton = new QToolButton(implementCard);
    m_lowerButton->setObjectName("lowerImplementButton");
    m_lowerButton->setText(Language::text("落播"));
    m_lowerButton->setGeometry(166, 60, 154, 54);
    for (QToolButton *button : {m_raiseButton, m_lowerButton}) {
        button->setCheckable(true);
        // 地头起落只显示主控状态，不接受点击或键盘切换。
        button->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        button->setFocusPolicy(Qt::NoFocus);
        button->setFont(panelFont(24));
        const QString corners = button == m_raiseButton
            ? "border-top-left-radius: 12px; border-bottom-left-radius: 12px;"
            : "border-top-right-radius: 12px; border-bottom-right-radius: 12px;";
        button->setStyleSheet(
            "QToolButton { background-color: #F2F2F2; color: #111111; border: none; padding: 0; "
            + corners + " } QToolButton:checked { background-color: #2E89C9; color: white; }"
            "QToolButton:disabled { background-color: #ECEFF1; color: #9DA2A8; }");
    }
    cards->addWidget(implementCard);

    QWidget *steeringCard = makeCard("demoSteeringCard", 136, Language::text("转向"), "turn.png", content);
    m_resetSteeringButton = new QToolButton(steeringCard);
    m_resetSteeringButton->setObjectName("resetSteeringButton");
    m_resetSteeringButton->setGeometry(264, 8, 68, 44);
    m_resetSteeringButton->setText(Language::text("重置"));
    m_resetSteeringButton->setFont(panelFont(18));
    m_resetSteeringButton->setStyleSheet(
        "QToolButton { color: #2E89C9; background: transparent; border: none; padding: 0; }"
        "QToolButton:disabled { color: #9DA2A8; }");
    m_resetSteeringButton->setCursor(Qt::PointingHandCursor);
    m_resetSteeringButton->setEnabled(false);
    m_steeringSlider = new DemoSlider(true, steeringCard);
    m_steeringSlider->setObjectName("demoSteeringSlider");
    m_steeringSlider->move(16, 60);
    m_steeringSlider->setValue(0);
    connect(m_resetSteeringButton, &QToolButton::clicked, this, [this] {
        emit steeringResetRequested();
    });
    cards->addWidget(steeringCard);
    steeringCard->hide();

    QWidget *speedCard = makeCard("demoSpeedCard", 136, Language::text("速度"), "speedometer.png", content);
    m_speedSlider = new DemoSlider(false, speedCard);
    m_speedSlider->setObjectName("demoSpeedSlider");
    m_speedSlider->move(16, 60);
    m_speedSlider->setValue(0);
    connect(m_speedSlider, &QSlider::valueChanged, this, &DemoControlPanel::updateSpeedBubble);
    connect(m_speedSlider, &QSlider::sliderPressed, this, &DemoControlPanel::updateSpeedBubble);
    connect(m_speedSlider, &QSlider::sliderReleased, this, [this] { m_bubbleTimer->start(1000); });
    cards->addWidget(speedCard);
    speedCard->hide();
    layout->addWidget(content);
    QWidget *refill = new QWidget(this);
    QHBoxLayout *refillLayout = new QHBoxLayout(refill);
    refillLayout->setContentsMargins(12, 0, 12, 0);
    refillLayout->setSpacing(8);
    QLabel *seedLabel = new QLabel(Language::text("种数"), refill);
    seedLabel->setFont(panelFont(20));
    m_seedCount = new QSpinBox(refill);
    m_seedCount->setObjectName("demoSeedRefillCount");
    m_seedCount->setRange(1, 500000);
    m_seedCount->setValue(100000);
    m_seedCount->setFixedHeight(48);
    m_seedCount->setAlignment(Qt::AlignCenter);
    m_seedCount->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_seedCount->setReadOnly(true);
    m_seedCount->setFocusPolicy(Qt::NoFocus);
    m_seedCount->setCursor(Qt::PointingHandCursor);
    m_seedCount->setAccessibleName(Language::text("补种粒数"));
    m_seedCount->setStyleSheet(
        "#demoSeedRefillCount { background-color: #F5F5F5; border: none;"
        "border-radius: 12px; color: #2E89C9; font-family: MiSans;"
        "font-size: 24px; font-weight: 450; font-style: normal; }");
    m_seedCount->installEventFilter(this);
    m_seedCount->findChild<QLineEdit *>()->installEventFilter(this);
    m_refillButton = new QToolButton(refill);
    m_refillButton->setObjectName("demoSeedRefillButton");
    m_refillButton->setText(Language::text("补种"));
    m_refillButton->setFixedSize(72, 48);
    m_refillButton->setFont(panelFont(22));
    m_refillButton->setCursor(Qt::PointingHandCursor);
    m_refillButton->setStyleSheet(
        "QToolButton { background: #00B74E; color: white; border: none; border-radius: 8px; }"
        "QToolButton:disabled { background: #9DA2A8; }");
    m_refillButton->setEnabled(false);
    refillLayout->addWidget(seedLabel);
    refillLayout->addWidget(m_seedCount, 1);
    refillLayout->addWidget(m_refillButton);
    connect(m_refillButton, &QToolButton::clicked, this, [this] {
        m_seedCount->interpretText();
        emit seedRefillRequested(static_cast<quint32>(m_seedCount->value()));
    });
    layout->addWidget(refill);
    refill->hide();
    layout->addStretch();

    m_speedBubble->setObjectName("demoSpeedBubble");
    m_speedBubble->setFixedSize(157, 56);
    m_speedBubble->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_speedBubble->setStyleSheet(
        "#demoSpeedBubble { background: #333333; border: none; border-radius: 28px; }"
        "#demoSpeedBubble QLabel { color: white; }");
    m_speedDirection->setGeometry(16, 16, 24, 24);
    m_speedValue->setGeometry(48, 12, 93, 32);
    m_speedValue->setFont(panelFont(24, "Demibold"));
    m_speedValue->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_speedBubble->hide();
    m_bubbleTimer->setSingleShot(true);
    connect(m_bubbleTimer, &QTimer::timeout, m_speedBubble, &QWidget::hide);

    const auto notifyMotionState = [this] {
        m_resetSteeringButton->setEnabled(speedKmh() != 0);
        emit motionStateChanged(speedKmh(), steeringAngle());
    };
    connect(m_speedSlider, &QSlider::valueChanged, this, notifyMotionState);
    connect(m_steeringSlider, &QSlider::valueChanged, this, notifyMotionState);
}

// 根据权限级别刷新可操作控件。
void DemoControlPanel::setPermissionLevel(int level)
{
    for (int index = 0; index < 3; ++index) {
        m_permissionButtons[index]->setStyleSheet(QString(
            "QToolButton { background: %1; color: %2; border: none; border-radius: 8px; }"
            "QToolButton:pressed { background: #D9ECF9; color: #111111; }")
            .arg(index == level ? "#2E89C9" : "#F2F2F2", index == level ? "white" : "#111111"));
    }
}

// 根据主控上报的整机状态刷新面板。
void DemoControlPanel::setMachineState(int state)
{
    // 有效整机状态中，只有2是抬播，其余均显示落播。
    m_raiseButton->setChecked(state == 2);
    m_lowerButton->setChecked(state >= 0 && state <= 5 && state != 2);
}

// 控制充种入口是否可用。
void DemoControlPanel::setRefillEnabled(bool enabled)
{
    m_refillButton->setEnabled(enabled);
}

int DemoControlPanel::steeringAngle() const
{
    return m_steeringSlider->value();
}

int DemoControlPanel::speedKmh() const
{
    return m_speedSlider->value();
}

// 触发面板的停止请求。
void DemoControlPanel::requestStop()
{
    setMotionState(0, steeringAngle());
}

// 更新面板中的速度与转向显示。
void DemoControlPanel::setMotionState(int speedKmh, int steeringDegrees)
{
    const int previousSpeed = this->speedKmh();
    const int previousSteering = steeringAngle();
    const QSignalBlocker steeringBlocker(m_steeringSlider);
    const QSignalBlocker speedBlocker(m_speedSlider);
    m_steeringSlider->setValue(steeringDegrees);
    m_speedSlider->setValue(speedKmh);
    m_resetSteeringButton->setEnabled(this->speedKmh() != 0);
    if (m_speedBubble->isVisible()) updateSpeedBubble();
    if (previousSpeed != this->speedKmh() || previousSteering != steeringAngle())
        emit motionStateChanged(this->speedKmh(), steeringAngle());
}

// 根据当前速度更新滑块旁的数值提示位置。
void DemoControlPanel::updateSpeedBubble()
{
    m_bubbleTimer->stop();
    if (m_speedSlider->parentWidget()->isHidden()) {
        m_speedBubble->hide();
        return;
    }
    m_speedDirection->setPixmap(QPixmap(speedKmh() < 0 ? ":/images/left.png" : ":/images/right.png")
                                   .scaled(24, 24, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    m_speedValue->setText(QString("%1 km/h").arg(speedKmh()));
    const DemoSlider *slider = static_cast<DemoSlider *>(m_speedSlider);
    const int center = slider->mapTo(this, QPoint(slider->handleCenter(), 0)).x();
    m_speedBubble->move(qBound(12, center - 78, width() - 12 - 157), 356);
    m_speedBubble->show();
    m_speedBubble->raise();
    if (!m_speedSlider->isSliderDown()) {
        m_bubbleTimer->start(1000);
    }
}

// 处理控件的触摸或鼠标事件。
bool DemoControlPanel::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonRelease
        && (watched == m_seedCount || watched == m_seedCount->findChild<QLineEdit *>())) {
        ParameterPage::openNumericKeypad(m_seedCount);
        return true;
    }
    return QWidget::eventFilter(watched, event);
}
