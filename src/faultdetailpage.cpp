// 模块说明：故障事件显示、历史列表和故障复位操作。
#include "language.h"
#include "faultdetailpage.h"
#include <QAbstractButton>
#include <QDateTime>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QScrollArea>
#include <QScroller>
#include <QStackedWidget>
#include <QToolButton>
#include <QTimer>
#include <QShowEvent>
#include <QVariantAnimation>
#include <QVariant>
#include <QSet>

namespace {
class SlideButton : public QAbstractButton
{
public:
    explicit SlideButton(QWidget *parent = nullptr)
        : QAbstractButton(parent), m_position(0.0)
    {
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(236, 44);

        m_animation.setDuration(160);
        m_animation.setEasingCurve(QEasingCurve::InOutQuad);
        connect(&m_animation, &QVariantAnimation::valueChanged,
                this, [this](const QVariant &value) {
            m_position = value.toReal();
            update();
        });
        connect(this, &QAbstractButton::toggled, this, [this](bool checked) {
            m_animation.stop();
            m_animation.setStartValue(m_position);
            m_animation.setEndValue(checked ? 1.0 : 0.0);
            m_animation.start();
        });
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);

        painter.setBrush(QColor(243, 243, 243));
        painter.drawRoundedRect(rect(), 22, 22);

        const int sliderWidth = 118;
        const qreal sliderX = (width() - sliderWidth) * m_position;
        painter.setBrush(QColor(46, 137, 201));
        painter.drawRoundedRect(QRectF(sliderX, 0, sliderWidth, height()), 22, 22);

        QFont textFont("MiSans");
        textFont.setPixelSize(18);
        textFont.setWeight(QFont::DemiBold);
        painter.setFont(textFont);

        const QColor inactiveText(17, 17, 17);
        const QColor activeText(255, 255, 255);
        const auto blendedTextColor = [inactiveText, activeText](qreal amount) {
            return QColor(
                inactiveText.red() + (activeText.red() - inactiveText.red()) * amount,
                inactiveText.green() + (activeText.green() - inactiveText.green()) * amount,
                inactiveText.blue() + (activeText.blue() - inactiveText.blue()) * amount);
        };

        painter.setPen(blendedTextColor(1.0 - m_position));
        painter.drawText(QRect(0, 0, 118, height()), Qt::AlignCenter, Language::text("当前故障"));
        painter.setPen(blendedTextColor(m_position));
        painter.drawText(QRect(118, 0, 118, height()), Qt::AlignCenter, Language::text("最近记录"));
    }

private:
    QVariantAnimation m_animation;
    qreal m_position;
};

QLabel *addSummaryCard(QHBoxLayout *layout, QWidget *parent, const QString &title)
{
    QWidget *card = new QWidget(parent);
    card->setObjectName("summaryCard");
    card->setFixedSize(114, 73);
    card->setStyleSheet(
        "#summaryCard {"
        "    background-color: rgba(243, 243, 243, 255);"
        "    border: none;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "    border-radius: 12px;"
        "}");

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(12, 12, 12, 12);
    cardLayout->setSpacing(4);
    cardLayout->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    QLabel *titleLabel = new QLabel(title, card);
    titleLabel->setFixedHeight(21);
    titleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    titleLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 153);"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;"
        "font-style: normal;");
    if (Language::englishFlag()) titleLabel->setStyleSheet(titleLabel->styleSheet() + "font-size: 13px;");

    QLabel *valueLabel = new QLabel("0", card);
    valueLabel->setFixedHeight(24);
    valueLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    valueLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 255);"
        "font-family: MiSans;"
        "font-size: 18px;"
        "font-weight: 380;"
        "font-style: normal;");

    cardLayout->addWidget(titleLabel);
    cardLayout->addWidget(valueLabel);
    layout->addWidget(card);
    return valueLabel;
}

QLabel *addDetailCard(QHBoxLayout *layout,
                   QWidget *parent,
                   const QString &title,
                   const QString &value)
{
    QWidget *card = new QWidget(parent);
    card->setObjectName("detailCard");
    card->setFixedSize(114, 97);
    card->setStyleSheet(
        "#detailCard {"
        "    background-color: rgba(243, 243, 243, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "}");

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(12, 12, 12, 12);
    cardLayout->setSpacing(4);
    cardLayout->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    QLabel *titleLabel = new QLabel(title, card);
    titleLabel->setFixedHeight(21);
    titleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    titleLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 153);"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;"
        "font-style: normal;");
    if (Language::englishFlag()) titleLabel->setStyleSheet(titleLabel->styleSheet() + "font-size: 13px;");

    QLabel *valueLabel = new QLabel(value, card);
    valueLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    valueLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 255);"
        "font-family: MiSans;"
        "font-size: 18px;"
        "font-weight: 380;"
        "font-style: normal;");

    cardLayout->addWidget(titleLabel);
    cardLayout->addWidget(valueLabel);

    layout->addWidget(card);
    return valueLabel;
}

void addFaultListCard(QVBoxLayout *layout,
                      QWidget *parent,
                      const QString &number,
                      const QString &summary,
                      const QString &status,
                      const QString &time)
{
    QWidget *card = new QWidget(parent);
    card->setObjectName("faultListCard");
    card->setFixedSize(236, Language::englishFlag() ? 118 : 69);
    card->setStyleSheet(
        "#faultListCard {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: none;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "}");

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 12, 0, 12);
    cardLayout->setSpacing(4);

    QWidget *cardHeader = new QWidget(card);
    cardHeader->setFixedSize(236, Language::englishFlag() ? 68 : 21);
    cardHeader->setStyleSheet("background: transparent; border: none;");

    QHBoxLayout *headerLayout = new QHBoxLayout(cardHeader);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(0);

    const QString primaryTextStyle =
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 255);"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;";

    QLabel *numberLabel = new QLabel(number, cardHeader);
    numberLabel->setObjectName("faultRow");
    numberLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    numberLabel->setStyleSheet(primaryTextStyle);

    QLabel *separatorLabel = new QLabel("|", cardHeader);
    separatorLabel->setAlignment(Qt::AlignCenter);
    separatorLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 38);"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;");

    QLabel *summaryLabel = new QLabel(summary, cardHeader);
    summaryLabel->setObjectName("faultName");
    summaryLabel->setAccessibleName(summary);
    summaryLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    summaryLabel->setStyleSheet(primaryTextStyle);
    if (Language::englishFlag()) {
        summaryLabel->setWordWrap(true);
        summaryLabel->setStyleSheet(primaryTextStyle + "font-size: 14px;");
    }

    QString statusColor = "rgba(235, 41, 47, 255)";
    if (status == Language::text("报警") || status == Language::text("预警")) {
        statusColor = "rgba(252, 181, 41, 255)";
    } else if (status == Language::text("已恢复")) {
        statusColor = "rgba(0, 200, 23, 255)";
    }

    QLabel *statusLabel = new QLabel(status, cardHeader);
    statusLabel->setObjectName("faultLevel");
    statusLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    statusLabel->setStyleSheet(QString(
        "background: transparent;"
        "border: none;"
        "color: %1;"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;")
        .arg(statusColor));

    headerLayout->addWidget(numberLabel);
    headerLayout->addSpacing(4);
    headerLayout->addWidget(separatorLabel);
    headerLayout->addSpacing(4);
    headerLayout->addWidget(summaryLabel, 1);
    headerLayout->addWidget(statusLabel);

    QLabel *timeLabel = new QLabel(time, card);
    timeLabel->setObjectName("faultTime");
    timeLabel->setFixedHeight(20);
    timeLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    timeLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 102);"
        "font-family: MiSans;"
        "font-size: 14px;"
        "font-weight: 380;");

    cardLayout->addWidget(cardHeader);
    QHBoxLayout *timeRow = new QHBoxLayout;
    timeRow->setContentsMargins(0, 0, 0, 0);
    timeRow->addWidget(timeLabel, 1);
    cardLayout->addLayout(timeRow);
    layout->addWidget(card);
}
}

// 创建故障概览、历史列表和故障复位入口。
FaultDetailPage::FaultDetailPage(QWidget *parent)
    : QWidget(parent),
      m_faultCountLabel(nullptr),
      m_abnormalRowCountLabel(nullptr),
      m_currentFaultLayout(nullptr),
      m_recentFaultLayout(nullptr)
{
    setObjectName("faultDetailPage");
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(50); // 合并一批发生/清除事件，不在每条CAN回调里构建卡片。
    connect(m_refreshTimer, &QTimer::timeout, this, &FaultDetailPage::refreshFaultLists);

    QVBoxLayout *containerLayout = new QVBoxLayout(this);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->setSpacing(0);

    QWidget *titleBar = new QWidget(this);
    titleBar->setObjectName("titleBar");
    titleBar->setFixedSize(260, 52);
    titleBar->setStyleSheet(
        "#titleBar {"
        "    background-color: rgba(46, 137, 201, 255);"
        "    border: none;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "    border-top-left-radius: 12px;"
        "    border-top-right-radius: 12px;"
        "}"
    );

    QHBoxLayout *titleLayout = new QHBoxLayout(titleBar);
    titleLayout->setContentsMargins(16, 12, 16, 12);
    titleLayout->setSpacing(10);

    QLabel *title = new QLabel(Language::text("故障"), titleBar);
    title->setObjectName("title");
    title->setFixedSize(80, 28);
    title->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    title->setStyleSheet(
        "#title {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(255, 255, 255, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 520;"
        "    font-style: normal;"
        "}"
    );
    titleLayout->addWidget(title);
    titleLayout->addStretch();

    QWidget *contentArea = new QWidget(this);
    contentArea->setObjectName("contentArea");
    contentArea->setFixedSize(260, 684);
    contentArea->setAttribute(Qt::WA_StyledBackground);
    contentArea->setStyleSheet(
        "#contentArea {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: none;"
        "    border-bottom-left-radius: 12px;"
        "    border-bottom-right-radius: 12px;"
        "}"
    );

    containerLayout->addWidget(titleBar);
    containerLayout->addWidget(contentArea);

    QVBoxLayout *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(12, 12, 12, 0);
    contentLayout->setSpacing(0);
    contentLayout->setAlignment(Qt::AlignTop);

    QWidget *summaryCards = new QWidget(contentArea);
    summaryCards->setFixedSize(236, 73);
    summaryCards->setStyleSheet("background: transparent; border: none;");

    QHBoxLayout *summaryLayout = new QHBoxLayout(summaryCards);
    summaryLayout->setContentsMargins(0, 0, 0, 0);
    summaryLayout->setSpacing(8);

    m_faultCountLabel = addSummaryCard(summaryLayout, summaryCards, Language::text("故障总数"));
    m_abnormalRowCountLabel = addSummaryCard(summaryLayout, summaryCards, Language::text("异常行数"));
    m_faultCountLabel->setObjectName("faultCount");
    m_abnormalRowCountLabel->setObjectName("abnormalRowCount");

    contentLayout->addWidget(summaryCards);
    contentLayout->addSpacing(8);

    QWidget *detailCards = new QWidget(contentArea);
    detailCards->setFixedSize(236, 97);
    detailCards->setStyleSheet("background: transparent; border: none;");

    QHBoxLayout *detailLayout = new QHBoxLayout(detailCards);
    detailLayout->setContentsMargins(0, 0, 0, 0);
    detailLayout->setSpacing(8);

    m_severeFaultCountLabel = addDetailCard(detailLayout, detailCards, Language::text("严重故障"), "0");
    m_severeFaultCountLabel->setObjectName("severeFaultCount");
    m_lastReportLabel = addDetailCard(detailLayout, detailCards, Language::text("最近上报"), "--");
    m_lastReportLabel->setObjectName("lastFaultReportValue");

    contentLayout->addWidget(detailCards);
    contentLayout->addSpacing(12);

    SlideButton *slideButton = new SlideButton(contentArea);
    slideButton->setObjectName("slideButton");
    contentLayout->addWidget(slideButton);
    contentLayout->addSpacing(8);

    QStackedWidget *faultLists = new QStackedWidget(contentArea);
    faultLists->setObjectName("faultLists");
    faultLists->setFixedSize(236, 345);
    faultLists->setStyleSheet(
        "#faultLists {"
        "    background: transparent;"
        "    border: none;"
        "}");

    QScrollArea *leftFaultList = new QScrollArea(faultLists);
    leftFaultList->setObjectName("leftFaultList");
    leftFaultList->setWidgetResizable(false);
    leftFaultList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    leftFaultList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    leftFaultList->setStyleSheet(
        "#leftFaultList {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: none;"
        "}");

    QWidget *currentFaultContent = new QWidget(leftFaultList);
    currentFaultContent->setStyleSheet("background: transparent; border: none;");
    m_currentFaultLayout = new QVBoxLayout(currentFaultContent);
    m_currentFaultLayout->setContentsMargins(0, 0, 0, 0);
    m_currentFaultLayout->setSpacing(0);
    m_currentFaultLayout->setAlignment(Qt::AlignTop);
    m_currentFaultLayout->setSizeConstraint(QLayout::SetFixedSize);
    leftFaultList->setWidget(currentFaultContent);
    QScroller::grabGesture(leftFaultList->viewport(), QScroller::LeftMouseButtonGesture);

    QScrollArea *rightFaultList = new QScrollArea(faultLists);
    rightFaultList->setObjectName("rightFaultList");
    rightFaultList->setWidgetResizable(false);
    rightFaultList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rightFaultList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rightFaultList->setStyleSheet(
        "#rightFaultList {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: none;"
        "}");

    QWidget *recentFaultContent = new QWidget(rightFaultList);
    recentFaultContent->setStyleSheet("background: transparent; border: none;");
    m_recentFaultLayout = new QVBoxLayout(recentFaultContent);
    m_recentFaultLayout->setContentsMargins(0, 0, 0, 0);
    m_recentFaultLayout->setSpacing(0);
    m_recentFaultLayout->setAlignment(Qt::AlignTop);
    m_recentFaultLayout->setSizeConstraint(QLayout::SetFixedSize);
    rightFaultList->setWidget(recentFaultContent);
    QScroller::grabGesture(rightFaultList->viewport(), QScroller::LeftMouseButtonGesture);

    faultLists->addWidget(leftFaultList);
    faultLists->addWidget(rightFaultList);
    connect(slideButton, &QAbstractButton::toggled, this,
            [this, faultLists](bool rightSelected) {
        faultLists->setCurrentIndex(rightSelected ? 1 : 0);
        m_listsDirty = true; // 切换后才刷新此前隐藏的列表。
        m_refreshTimer->start();
    });

    contentLayout->addWidget(faultLists);

    m_resetAllButton = new QToolButton(contentArea);
    m_resetAllButton->setText(Language::text("整机故障复位"));
    m_resetAllButton->setFixedSize(236, 44);
    m_resetAllButton->setCursor(Qt::PointingHandCursor);
    m_resetAllButton->setStyleSheet(
        "QToolButton { background: #E6F1F9; color: #2E89C9; border: none;"
        "border-radius: 8px; font-family: MiSans; font-size: 18px; }"
        "QToolButton:disabled { background: #ECEFF1; color: #9DA2A8; }");
    contentLayout->addSpacing(8);
    contentLayout->addWidget(m_resetAllButton);
    connect(m_resetAllButton, &QToolButton::clicked, this, [this] {
        emit machineFaultResetRequested();
    });

}

void FaultDetailPage::setFaultCount(const QString &value)
{
#ifdef ELECTRICSEEDING_DEMO_WARNINGS
    // 只改变演示版的数字显示，不修改真实故障记录。
    bool valid = false;
    const int actual = value.toInt(&valid);
    if (valid) {
        m_faultCountLabel->setText(QString::number(actual + property("demoDisplayFaultCount").toInt()));
        return;
    }
#endif
    m_faultCountLabel->setText(value);
}

void FaultDetailPage::setAbnormalRowCount(const QString &value)
{
    m_abnormalRowCountLabel->setText(value);
}

// 根据行号、级别、故障码和事件记录故障或恢复状态。
bool FaultDetailPage::reportFault(int row, int severity, quint16 code, quint8 event)
{
    if (row < 0 || row > 18 || severity < 1 || severity > 3
        || code == 0 || code == 0x000F || event > 1) return false;
    const quint32 key = (quint32(row) << 16) | code;
    const auto previous = m_faults.constFind(key);
    const bool cleared = event == 1;
    const bool oneShot = code == 0x0011 || code == 0x0012;
    // 漏播、多播是一次性事件：每次发生只记历史，不进入当前故障，也不生成恢复记录。
    if (oneShot && cleared) return false;
    if (cleared && previous == m_faults.constEnd()) return false;
    if (!oneShot && !cleared && previous != m_faults.constEnd()
        && previous->severity == severity) return false;

    const QDateTime now = QDateTime::currentDateTime();
    const FaultEvent fault{row, severity, code, cleared, now.toString("MM/dd HH:mm:ss")};
    if (!oneShot) {
        if (cleared)
            m_faults.remove(key);
        else
            m_faults.insert(key, fault);
    }
    m_recentFaults.prepend(fault);
    if (m_recentFaults.size() > 100) m_recentFaults.removeLast();
    m_lastReportLabel->setText(now.toString("MM/dd\nHH:mm:ss"));
    m_listsDirty = true;
    if (isVisible() && !m_refreshTimer->isActive()) m_refreshTimer->start();
    return true;
}

// 页面显示时刷新需要更新的故障列表。
void FaultDetailPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_listsDirty) m_refreshTimer->start(); // 不用start(0)，它会把后续刷新间隔也改成0。
}

// 把当前记录整理为界面中的故障列表。
void FaultDetailPage::refreshFaultLists()
{
    if (!m_listsDirty || !isVisible()) return;
    m_listsDirty = false;
    const bool currentVisible = m_currentFaultLayout->parentWidget()->isVisible();
    // 隐藏的列表只保留数据，切换到该列表时再更新控件。
    // 当前故障以(row, code)复用卡片，复位按钮不会因列表重排而指向另一行。
    for (auto it = m_currentCards.begin(); currentVisible && it != m_currentCards.end();) {
        if (!m_faults.contains(it.key())) {
            m_currentFaultLayout->removeWidget(it.value());
            delete it.value();
            it = m_currentCards.erase(it);
        } else {
            ++it;
        }
    }
    const auto updateCard = [this](QVBoxLayout *layout, QWidget *card,
                                  const FaultEvent &fault, bool current) -> QWidget * {
        static const char *const names[] = {
            "分控ID非法", "电机离线", "严重堵塞", "电机过流", "电机过热", "吸种失效",
            "单行种箱余量不足", "负压异常", "节点ID冲突", "未配置分控上线", "已配置分控离线", "整机种箱余量不足",
            "整机肥箱余量不足", "未知原因无落种", "一键充种完成",
            "负压系统失效", "单行漏播", "单行多播"
        };
        const QString number = fault.row == 0 ? Language::text("整机") : QString::number(fault.row).rightJustified(2, '0');
        const QString name = fault.code <= 18 ? Language::text(names[fault.code - 1]) : Language::text("未知故障");
        const QString codeText = QString("0x%1").arg(fault.code, 4, 16, QLatin1Char('0')).toUpper();
        const QString level = fault.severity == 1 ? Language::text("预警") : fault.severity == 2 ? Language::text("一般") : Language::text("严重");
        const QString status = fault.cleared ? Language::text("已恢复") : level;
        const QString timeText = fault.receivedTime + "  " + codeText;
        const QString description = Language::text("%1：%2（%3），%4，%5，接收时间 %6")
            .arg(fault.row == 0 ? Language::text("整机") : Language::text("第%1行").arg(fault.row), name, codeText)
            .arg(level, fault.cleared ? Language::text("已恢复") : Language::text("发生"), fault.receivedTime);
        // 堵塞通过反转清堵处理，不提供故障复位按钮。
        const bool showReset = current && fault.row > 0 && fault.code != 0x0003;
        if (card && card->accessibleDescription() == description) return card;
        if (card == nullptr) {
            addFaultListCard(layout, layout->parentWidget(), number, name, status, timeText);
            card = layout->itemAt(layout->count() - 1)->widget();
            if (showReset) {
                card->setFixedHeight(Language::englishFlag() ? 126 : 77);
                QToolButton *reset = new QToolButton(card);
                reset->setObjectName("rowFaultResetButton");
                reset->setText(Language::text("复位"));
                reset->setFixedSize(Language::englishFlag() ? 60 : 44, 28);
                reset->setCursor(Qt::PointingHandCursor);
                reset->setStyleSheet(m_resetAllButton->styleSheet());
                auto *cardLayout = static_cast<QVBoxLayout *>(card->layout());
                cardLayout->itemAt(1)->layout()->addWidget(reset);
                const int row = fault.row;
                connect(reset, &QToolButton::clicked, this, [this, row] {
                    emit motorFaultResetRequested(1u << (row - 1));
                });
            }
        }
        card->findChild<QLabel *>("faultRow")->setText(number);
        QLabel *label = card->findChild<QLabel *>("faultName");
        label->setAccessibleName(name);
        label->setText(Language::englishFlag() ? name : label->fontMetrics().elidedText(name, Qt::ElideRight, 130));
        QLabel *statusLabel = card->findChild<QLabel *>("faultLevel");
        if (statusLabel->text() != status) {
            statusLabel->setText(status);
            const QString color = fault.cleared ? "#00C817" : fault.severity == 1 ? "#FCB529" : "#EB292F";
            statusLabel->setStyleSheet(QString(
                "background: transparent; border: none; color: %1;"
                "font-family: MiSans; font-size: 16px; font-weight: 380;").arg(color));
        }
        QLabel *timeLabel = card->findChild<QLabel *>("faultTime");
        timeLabel->setText(showReset
            ? timeLabel->fontMetrics().elidedText(timeText, Qt::ElideRight, 180) : timeText);
        card->setAccessibleDescription(description);
        return card;
    };
    QSet<int> abnormalRows;
    int severe = 0;
    int position = 0;
    for (auto it = m_faults.constBegin(); it != m_faults.constEnd(); ++it) {
        if (currentVisible) {
            QWidget *card = updateCard(m_currentFaultLayout, m_currentCards.value(it.key(), nullptr), it.value(), true);
            m_currentCards[it.key()] = card;
            if (m_currentFaultLayout->itemAt(position)->widget() != card)
                m_currentFaultLayout->insertWidget(position, card);
            ++position;
        }
        if (it.value().row > 0) abnormalRows.insert(it.value().row);
        if (it.value().severity == 3) ++severe;
    }
    // 最近记录最多100条：达到上限后仅复用、更新已有卡片，不反复销毁100组控件。
    const bool recentVisible = m_recentFaultLayout->parentWidget()->isVisible();
    for (int index = 0; recentVisible && index < m_recentFaults.size(); ++index) {
        QWidget *card = index < m_recentFaultLayout->count() ? m_recentFaultLayout->itemAt(index)->widget() : nullptr;
#ifdef ELECTRICSEEDING_DEMO_WARNINGS
        // 显示用模拟卡片不能被真实历史记录复用或覆盖。
        if (card && card->property("demoWarningCard").toBool()) card = nullptr;
#endif
        QWidget *updated = updateCard(m_recentFaultLayout, card, m_recentFaults[index], false);
#ifdef ELECTRICSEEDING_DEMO_WARNINGS
        if (m_recentFaultLayout->itemAt(index)->widget() != updated)
            m_recentFaultLayout->insertWidget(index, updated);
#else
        Q_UNUSED(updated);
#endif
    }
    setFaultCount(QString::number(m_faults.size()));
    setAbnormalRowCount(QString::number(abnormalRows.size()));
    m_severeFaultCountLabel->setText(QString::number(severe));
}
