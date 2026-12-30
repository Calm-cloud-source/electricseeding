// 模块说明：充种操作、行状态及计时进度界面。
#include "language.h"
#include "seedfilldetailpage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QScrollArea>
#include <QScroller>
#include <QTimer>
#include <QToolButton>

// 创建充种操作、单行状态和进度显示。
SeedFillDetailPage::SeedFillDetailPage(QWidget *parent)
    : QWidget(parent), m_motorOnline(18, -1), m_rowCount(18)
{
    setObjectName("seedFillDetailPage");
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

    QLabel *title = new QLabel(Language::text("充种"), titleBar);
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

    QScrollArea *contentScrollArea = new QScrollArea(this);
    contentScrollArea->setObjectName("contentScrollArea");
    contentScrollArea->setFixedSize(260, 684);

    contentScrollArea->setWidgetResizable(true);
    contentScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setStyleSheet(
        "#contentScrollArea {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: none;"
        "    border-bottom-left-radius: 12px;"
        "    border-bottom-right-radius: 12px;"
        "}"
    );

    QScroller::grabGesture(contentScrollArea->viewport(), QScroller::LeftMouseButtonGesture);

    containerLayout->addWidget(titleBar);
    containerLayout->addWidget(contentScrollArea);


    QWidget *contentArea = new QWidget(contentScrollArea);
    contentArea->setObjectName("contentArea");
    contentArea->setStyleSheet(
        "#contentArea {"
        "    background-color: transparent;"
        "    border: none;"
        "}"
    );
    QVBoxLayout *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(12, 12, 12, 12);
    contentLayout->setSpacing(12);

    QToolButton *fillButton = new QToolButton(contentArea);
    fillButton->setObjectName("startSeedFillButton");
    fillButton->setFixedSize(236, 56);
    fillButton->setText(Language::text("一键充种"));
    fillButton->setAccessibleName(Language::text("一键充种"));
    fillButton->setCursor(Qt::PointingHandCursor);
    fillButton->setStyleSheet(
        "QToolButton {"
        "    background-color: rgba(245, 245, 245, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "    color: rgba(46, 137, 201, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 450;"
        "}"
        "QToolButton:hover {"
        "    background-color: rgba(230, 241, 249, 255);"
        "}"
        "QToolButton:pressed {"
        "    background-color: rgba(46, 137, 201, 255);"
        "    color: rgba(255, 255, 255, 255);"
        "}"
        "QToolButton:disabled {"
        "    background-color: #ECEFF1;"
        "    color: #9DA2A8;"
        "}"
    );
    m_fillButton = fillButton;

    // Place the progress inside the existing button so the list and other
    // controls do not move, and touch events still reach the button.
    m_fillProgressOverlay = new QWidget(fillButton);
    m_fillProgressOverlay->setObjectName("seedFillProgressOverlay");
    m_fillProgressOverlay->setGeometry(fillButton->rect());
    m_fillProgressOverlay->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_fillProgressOverlay->setStyleSheet("background: transparent; border: none;");
    QVBoxLayout *progressLayout = new QVBoxLayout(m_fillProgressOverlay);
    progressLayout->setContentsMargins(12, 7, 12, 7);
    progressLayout->setSpacing(5);
    QHBoxLayout *progressHeading = new QHBoxLayout;
    progressHeading->setSpacing(4);
    m_fillProgressTitle = new QLabel(m_fillProgressOverlay);
    m_fillProgressTitle->setObjectName("seedFillProgressTitle");
    m_fillProgressTitle->setStyleSheet(
        "color: #227BAE; font-family: MiSans; font-size: 15px; font-weight: 600;");
    m_fillProgressDetail = new QLabel(m_fillProgressOverlay);
    m_fillProgressDetail->setObjectName("seedFillProgressDetail");
    m_fillProgressDetail->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_fillProgressDetail->setStyleSheet(
        "color: #227BAE; font-family: MiSans; font-size: 13px; font-weight: 600;");
    progressHeading->addWidget(m_fillProgressTitle, 1);
    progressHeading->addWidget(m_fillProgressDetail);
    progressLayout->addLayout(progressHeading);
    m_fillProgressBar = new QProgressBar(m_fillProgressOverlay);
    m_fillProgressBar->setObjectName("seedFillProgressBar");
    m_fillProgressBar->setRange(0, 5000);
    m_fillProgressBar->setFixedHeight(8);
    m_fillProgressBar->setTextVisible(false);
    m_fillProgressBar->setStyleSheet(
        "QProgressBar { background: #D9E9EA; border: none; border-radius: 4px; }"
        "QProgressBar::chunk { border-radius: 4px;"
        " background: qlineargradient(x1:0, y1:0, x2:1, y2:0,"
        " stop:0 #2E89C9, stop:1 #23B889); }");
    progressLayout->addWidget(m_fillProgressBar);
    m_fillProgressOverlay->hide();

    m_fillProgressTimer = new QTimer(this);
    m_fillProgressTimer->setTimerType(Qt::PreciseTimer);
    m_fillProgressTimer->setInterval(50);
    connect(m_fillProgressTimer, &QTimer::timeout, this, &SeedFillDetailPage::updateFillProgress);
    m_fillProgressDismissTimer = new QTimer(this);
    m_fillProgressDismissTimer->setSingleShot(true);
    connect(m_fillProgressDismissTimer, &QTimer::timeout, this, &SeedFillDetailPage::hideFillProgress);

    m_clearButton = new QToolButton(contentArea);
    m_clearButton->setObjectName("clearSeedButton");
    m_clearButton->setFixedSize(236, 56);
    m_clearButton->setText(Language::text("一键清种"));
    m_clearButton->setCursor(Qt::PointingHandCursor);
    m_clearButton->setStyleSheet(fillButton->styleSheet());
    connect(fillButton, &QToolButton::clicked, this, [this] {
        emit seedActionRequested(configuredMotorMask(), 0);
        startFillProgress();
    });
    connect(m_clearButton, &QToolButton::clicked, this, [this] {
        emit seedActionRequested(configuredMotorMask(), 1);
        hideFillProgress();
    });

    QVBoxLayout *motorList = new QVBoxLayout;
    motorList->setSpacing(6);
    for (int i = 1; i <= 18; ++i) {
        QWidget *card = new QWidget(contentArea);
        card->setObjectName(QString("motorFillCard%1").arg(i));
        card->setAttribute(Qt::WA_StyledBackground, true);
        card->setFixedHeight(52);
        m_cards.append(card);
        card->hide();
        card->setStyleSheet(QString(
            "#%1 { background-color: #F5F5F5; border: none; border-radius: 12px; }"
        ).arg(card->objectName()));

        QVBoxLayout *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(12, 12, 12, 12);
        cardLayout->setSpacing(10);

        QHBoxLayout *valueRow = new QHBoxLayout;
        valueRow->setSpacing(8);
        QLabel *name = new QLabel(Language::text("电机%1").arg(i), card);
        name->setStyleSheet(
            "background: transparent; border: none; color: #111111;"
            "font-family: MiSans; font-size: 16px; font-weight: 450;"
        );
        valueRow->addWidget(name);
        valueRow->addStretch();

        QLabel *status = new QLabel(Language::text("等待上报"), card);
        status->setObjectName(QString("motorFillStatus%1").arg(i));
        status->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        status->setStyleSheet("background: transparent; border: none; color: #2E89C9;"
                             "font-family: MiSans; font-size: 16px;");
        valueRow->addWidget(status);
        m_statusLabels.append(status);
        cardLayout->addLayout(valueRow);
        motorList->addWidget(card);
    }
    contentLayout->addLayout(motorList);
    contentLayout->addStretch();
    contentLayout->addWidget(fillButton);
    contentLayout->addWidget(m_clearButton);

    contentScrollArea->setWidget(contentArea);
    // Let the scroll area paint its rounded bottom corners.
    contentArea->setAutoFillBackground(false);
    contentScrollArea->viewport()->setAutoFillBackground(false);
}

// 清除已失效的行状态反馈。
void SeedFillDetailPage::resetFeedback()
{
    m_motorOnline.fill(-1);
    m_machineState = -1;
    for (QLabel *label : m_statusLabels) label->setText(Language::text("等待上报"));
    updateFillControls();
}

// 生成当前配置行数对应的电机位图。
quint32 SeedFillDetailPage::configuredMotorMask() const
{
    return (1u << m_rowCount) - 1u;
}

// 根据当前设备状态刷新充种操作控件。
void SeedFillDetailPage::updateFillControls()
{
    const bool charging = m_machineState == 3;
    m_fillButton->setText(m_fillProgressOverlay->isHidden()
                              ? (charging ? Language::text("充种中") : Language::text("一键充种")) : QString());
}

// 启动固定 5 秒的界面计时进度，不代表设备实际完成反馈。
// 该进度只反映界面固定计时，不能作为主控已完成充种的证明。
void SeedFillDetailPage::startFillProgress()
{
    m_fillProgressDismissTimer->stop();
    m_fillProgressElapsed.start();
    m_fillProgressBar->setValue(0);
    m_fillProgressTitle->setText(Language::text("充种计时中"));
    m_fillProgressDetail->setText("0%");
    m_fillButton->setAccessibleDescription(Language::text("充种计时中，0%"));
    m_fillProgressOverlay->show();
    updateFillControls();
    m_fillProgressTimer->start();
}

// 按计时更新进度；结束文字明确标识为 5 秒计时结果。
void SeedFillDetailPage::updateFillProgress()
{
    const int elapsedMs = int(qBound<qint64>(0, m_fillProgressElapsed.elapsed(), 5000));
    m_fillProgressBar->setValue(elapsedMs);
    m_fillProgressDetail->setText(QString::number(elapsedMs / 50) + "%");
    m_fillButton->setAccessibleDescription(Language::text("充种计时中，") + m_fillProgressDetail->text());
    if (elapsedMs < 5000) return;

    m_fillProgressTimer->stop();
    m_fillProgressTitle->setText(Language::text("充种完成"));
    m_fillProgressDetail->setText(Language::text("5秒计时"));
    m_fillButton->setAccessibleDescription(Language::text("充种完成，5秒计时结果"));
    m_fillProgressDismissTimer->start(4000);
}

// 隐藏已经结束的充种进度提示。
void SeedFillDetailPage::hideFillProgress()
{
    m_fillProgressTimer->stop();
    m_fillProgressDismissTimer->stop();
    m_fillProgressOverlay->hide();
    m_fillButton->setAccessibleDescription(QString());
    updateFillControls();
}

// 根据配置行数调整显示和目标位图。
void SeedFillDetailPage::setRowCount(int rowCount)
{
    const int previous = m_rowCount;
    m_rowCount = qBound(1, rowCount, m_cards.size());
    for (int row = 0; row < m_cards.size(); ++row) {
        m_cards[row]->setVisible(row < m_rowCount);
        if (row >= m_rowCount || row >= previous) {
            m_motorOnline[row] = -1;
            m_statusLabels[row]->setText(Language::text("等待上报"));
        }
    }
    updateFillControls();
}

// 调整指定电机行在页面中的可见性。
void SeedFillDetailPage::setMotorVisible(int motorIndex, bool visible)
{
    if (motorIndex < 0 || motorIndex >= m_cards.size()) return;
    m_cards[motorIndex]->setVisible(visible);
}

// 同步指定行的在线与方向反馈。
void SeedFillDetailPage::setMotorStatus(int motorIndex, bool online, bool forward)
{
    if (motorIndex < 0 || motorIndex >= m_rowCount) return;
    const QString text = !online ? Language::text("离线") : forward ? Language::text("正转") : Language::text("反转或停止");
    if (m_motorOnline[motorIndex] == int(online) && m_statusLabels[motorIndex]->text() == text) return;
    m_motorOnline[motorIndex] = int(online);
    m_statusLabels[motorIndex]->setText(text);
    updateFillControls();
}

// 根据主控整机状态刷新充种操作条件。
void SeedFillDetailPage::setMachineState(int state)
{
    const int value = state >= 0 && state <= 5 ? state : -1;
    if (m_machineState == value) return;
    m_machineState = value;
    updateFillControls();
}
