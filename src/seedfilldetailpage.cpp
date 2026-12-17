#include "seedfilldetailpage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QScroller>
#include <QToolButton>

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

    QLabel *title = new QLabel("充种", titleBar);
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
    fillButton->setText("一键充种");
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

    m_clearButton = new QToolButton(contentArea);
    m_clearButton->setObjectName("clearSeedButton");
    m_clearButton->setFixedSize(236, 56);
    m_clearButton->setText("一键清种");
    m_clearButton->setCursor(Qt::PointingHandCursor);
    m_clearButton->setStyleSheet(fillButton->styleSheet());
    connect(fillButton, &QToolButton::clicked, this, [this] {
        emit seedActionRequested(configuredMotorMask(), 0);
    });
    connect(m_clearButton, &QToolButton::clicked, this, [this] {
        emit seedActionRequested(configuredMotorMask(), 1);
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
        QLabel *name = new QLabel(QString("电机%1").arg(i), card);
        name->setStyleSheet(
            "background: transparent; border: none; color: #111111;"
            "font-family: MiSans; font-size: 16px; font-weight: 450;"
        );
        valueRow->addWidget(name);
        valueRow->addStretch();

        QLabel *status = new QLabel("等待上报", card);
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

void SeedFillDetailPage::resetFeedback()
{
    m_motorOnline.fill(-1);
    m_machineState = -1;
    for (QLabel *label : m_statusLabels) label->setText("等待上报");
    updateFillControls();
}

quint32 SeedFillDetailPage::configuredMotorMask() const
{
    return (1u << m_rowCount) - 1u;
}

void SeedFillDetailPage::updateFillControls()
{
    const bool charging = m_machineState == 3;
    m_fillButton->setText(charging ? "充种中" : "一键充种");
}

void SeedFillDetailPage::setRowCount(int rowCount)
{
    const int previous = m_rowCount;
    m_rowCount = qBound(1, rowCount, m_cards.size());
    for (int row = 0; row < m_cards.size(); ++row) {
        m_cards[row]->setVisible(row < m_rowCount);
        if (row >= m_rowCount || row >= previous) {
            m_motorOnline[row] = -1;
            m_statusLabels[row]->setText("等待上报");
        }
    }
    updateFillControls();
}

void SeedFillDetailPage::setMotorVisible(int motorIndex, bool visible)
{
    if (motorIndex < 0 || motorIndex >= m_cards.size()) return;
    m_cards[motorIndex]->setVisible(visible);
}

void SeedFillDetailPage::setMotorStatus(int motorIndex, bool online, bool forward)
{
    if (motorIndex < 0 || motorIndex >= m_rowCount) return;
    const QString text = !online ? "离线" : forward ? "正转" : "反转或停止";
    if (m_motorOnline[motorIndex] == int(online) && m_statusLabels[motorIndex]->text() == text) return;
    m_motorOnline[motorIndex] = int(online);
    m_statusLabels[motorIndex]->setText(text);
    updateFillControls();
}

void SeedFillDetailPage::setMachineState(int state)
{
    const int value = state >= 0 && state <= 5 ? state : -1;
    if (m_machineState == value) return;
    m_machineState = value;
    updateFillControls();
}
