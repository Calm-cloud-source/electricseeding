// 模块说明：整机信息、作业统计和升级入口显示。
#include "language.h"
#include "infodetailpage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QScroller>
#include <QToolButton>

namespace {
QLabel *addInfoCard(QVBoxLayout *layout,
                    QWidget *parent,
                    const QString &cardName,
                    const QString &title,
                    const QString &valueName)
{
    QWidget *card = new QWidget(parent);
    card->setObjectName(cardName);
    card->setFixedSize(236, 73);
    card->setStyleSheet(
        "QWidget {"
        "    background-color: rgba(243, 243, 243, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "}");

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(12, 12, 12, 12);
    cardLayout->setSpacing(4);
    cardLayout->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    QLabel *titleLabel = new QLabel(title, card);
    titleLabel->setFixedSize(200, 21);
    titleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    titleLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 153);"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;"
        "font-style: normal;");

    QLabel *valueLabel = new QLabel("--", card);
    valueLabel->setObjectName(valueName);
    valueLabel->setFixedSize(200, 28);
    valueLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    valueLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 255);"
        "font-family: MiSans;"
        "font-size: 24px;"
        "font-weight: 450;");

    cardLayout->addWidget(titleLabel);
    cardLayout->addWidget(valueLabel);
    layout->addWidget(card);
    return valueLabel;
}

QLabel *addInfoListItem(QVBoxLayout *layout,
                        QWidget *parent,
                        const QString &name,
                        const QString &unit)
{
    QWidget *item = new QWidget(parent);
    item->setObjectName("infoListItem");
    item->setFixedSize(212, 40);
    item->setStyleSheet(
        "#infoListItem {"
        "    background: transparent;"
        "    border: none;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "}");

    QHBoxLayout *itemLayout = new QHBoxLayout(item);
    itemLayout->setContentsMargins(0, 8, 0, 8);
    itemLayout->setSpacing(4);

    QLabel *nameLabel = new QLabel(name, item);
    nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    nameLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 255);"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;");

    QLabel *valueLabel = new QLabel("--", item);
    valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    valueLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 255);"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;");

    QLabel *unitLabel = new QLabel(unit, item);
    unitLabel->setFixedHeight(20);
    unitLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    unitLabel->setStyleSheet(
        "background: transparent;"
        "border: none;"
        "color: rgba(0, 0, 0, 102);"
        "font-family: MiSans;"
        "font-size: 14px;"
        "font-weight: 380;");

    itemLayout->addWidget(nameLabel);
    itemLayout->addStretch();
    itemLayout->addWidget(valueLabel);
    itemLayout->addWidget(unitLabel);
    layout->addWidget(item);
    return valueLabel;
}
}

// 创建整机状态、工作参数和升级入口等信息区域。
InfoDetailPage::InfoDetailPage(QWidget *parent)
    : QWidget(parent),
      m_widthValueLabel(nullptr),
      m_rowCountValueLabel(nullptr),
      m_plantSpacingValueLabel(nullptr),
      m_areaValueLabel(nullptr),
      m_durationValueLabel(nullptr),
      m_speedValueLabel(nullptr),
      m_machineStateValueLabel(nullptr),
      m_pressureValueLabel(nullptr),
      m_seededAmountValueLabel(nullptr),
      m_seedingRateValueLabel(nullptr),
    m_remainingValueLabel(nullptr),
      m_fertilizerWarningLabel(nullptr),
      m_abnormalValueLabel(nullptr)
{
    setObjectName("infoDetailPage");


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

    QLabel *title = new QLabel(Language::text("信息展示"), titleBar);
    title->setObjectName("title");
    title->setFixedSize(100, 28);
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
    QToolButton *upgradeButton = new QToolButton(titleBar);
    upgradeButton->setObjectName("upgradeCenterButton");
    upgradeButton->setText(Language::text("升级中心"));
    upgradeButton->setFixedSize(84, 36);
    upgradeButton->setCursor(Qt::PointingHandCursor);
    upgradeButton->setStyleSheet(
        "QToolButton { color: white; background: rgba(255,255,255,38);"
        "border: 1px solid rgba(255,255,255,90); border-radius: 8px; font-size: 14px; }"
        "QToolButton:pressed { background: rgba(255,255,255,85); }");
    connect(upgradeButton, &QToolButton::clicked, this, &InfoDetailPage::upgradeRequested);
    titleLayout->addWidget(upgradeButton);

    QScrollArea *contentScrollArea = new QScrollArea(this);
    contentScrollArea->setObjectName("contentScrollArea");
    contentScrollArea->setFixedSize(260, 684);

    contentScrollArea->setWidgetResizable(false);
    contentScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setStyleSheet(
        "#contentScrollArea {"
        "    background-color: rgba(255, 255, 255, 255);;"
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
    contentArea->setMinimumSize(260, 920);

    QVBoxLayout *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(12, 12, 12, 0);
    contentLayout->setSpacing(0);
    contentLayout->setAlignment(Qt::AlignTop);

    m_widthValueLabel = addInfoCard(
        contentLayout, contentArea, "widthCard", Language::text("幅宽(cm)"), "widthValue");
    contentLayout->addSpacing(4);
    m_rowCountValueLabel = addInfoCard(
        contentLayout, contentArea, "rowCountCard", Language::text("行数"), "rowCountValue");
    contentLayout->addSpacing(4);
    m_plantSpacingValueLabel = addInfoCard(
        contentLayout, contentArea, "plantSpacingCard", Language::text("株距(cm)"), "plantSpacingValue");

    contentLayout->addSpacing(12);

    QWidget *infoList = new QWidget(contentArea);
    infoList->setObjectName("infoList");
    infoList->setFixedSize(236, 540);
    infoList->setStyleSheet(
        "#infoList {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: 1px solid rgba(0, 0, 0, 38);"
        "    border-radius: 12px;"
        "}");

    QVBoxLayout *infoListLayout = new QVBoxLayout(infoList);
    infoListLayout->setContentsMargins(12, 0, 12, 0);
    infoListLayout->setSpacing(0);
    infoListLayout->setAlignment(Qt::AlignTop);

    m_machineStateValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("状态"), "");
    m_areaValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("面积"), Language::text("亩"));
    m_durationValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("时长"), "h");
    m_speedValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("车速"), "km/h");
    m_pressureValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("负压"), "kPa");
    m_seededAmountValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("已播量"), Language::text("粒"));
    m_seedingRateValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("播种量"), Language::text("粒/亩"));
    m_remainingValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("种箱"), "");
    m_remainingValueLabel->setObjectName("remainingStatusValue");
    setRemainingStatus("--");
    m_fertilizerWarningLabel = addInfoListItem(infoListLayout, infoList, Language::text("肥箱"), "");
    m_fertilizerWarningLabel->setObjectName("fertilizerWarningValue");
    setFertilizerWarning(-1);
    m_abnormalValueLabel = addInfoListItem(infoListLayout, infoList, Language::text("异常"), Language::text("次"));
    m_abnormalValueLabel->setText("0");
    m_abnormalValueLabel->setStyleSheet(m_abnormalValueLabel->styleSheet() + "color: #FFBD2E;");
    m_controllerVersionLabel = addInfoListItem(infoListLayout, infoList, Language::text("主控版本"), "");
    m_controllerBuildLabel = addInfoListItem(infoListLayout, infoList, Language::text("构建号"), "");
    m_protocolVersionLabel = addInfoListItem(infoListLayout, infoList, Language::text("协议版本"), "");

    contentLayout->addWidget(infoList);

    contentScrollArea->setWidget(contentArea);


}

void InfoDetailPage::setWidthValue(const QString &value)
{
    m_widthValueLabel->setText(value);
}

void InfoDetailPage::setControllerVersion(int major, int minor, int build, int protocol)
{
    m_controllerVersionLabel->setText(QString("v%1.%2").arg(major).arg(minor));
    m_controllerBuildLabel->setText(QString::number(build));
    m_protocolVersionLabel->setText(QString::number(protocol));
}

void InfoDetailPage::setRowCountValue(const QString &value)
{
    m_rowCountValueLabel->setText(value);
}

void InfoDetailPage::setPlantSpacingValue(const QString &value)
{
    m_plantSpacingValueLabel->setText(value);
}

void InfoDetailPage::setAreaValue(const QString &value)
{
    m_areaValueLabel->setText(value);
}

void InfoDetailPage::setDurationValue(const QString &value)
{
    m_durationValueLabel->setText(value);
}

void InfoDetailPage::setSpeedValue(const QString &value)
{
    m_speedValueLabel->setText(value);
}

// 根据上报的整机状态刷新状态文字。
void InfoDetailPage::setMachineState(int state)
{
    const char *const states[] = {"待机", "播种", "抬播", "充种", "故障", "安全停机"};
    m_machineStateValueLabel->setText(
        state >= 0 && state <= 5 ? Language::text(states[state]) : QString("--"));
}

void InfoDetailPage::setPressureValue(const QString &value)
{
    m_pressureValueLabel->setText(value);
}

void InfoDetailPage::setSeededAmountValue(const QString &value)
{
    m_seededAmountValueLabel->setText(value);
}

void InfoDetailPage::setSeedingRateValue(const QString &value)
{
    m_seedingRateValueLabel->setText(value);
}

// 按主控预警位图显示肥箱预警；未上报时使用未知状态。
void InfoDetailPage::setFertilizerWarning(int warningMask)
{
    m_fertilizerWarningLabel->setText(warningMask < 0 ? "--" : warningMask == 0 ? Language::text("正常") : Language::text("预警"));
    const QString color = warningMask < 0 ? "#9DA2A8" : warningMask == 0 ? "#00B24A" : "#EB292F";
    const QString style = QString(
        "background: transparent; border: none; color: %1;"
        "font-family: MiSans; font-weight: 380; font-size: 16px;").arg(color);
    if (m_fertilizerWarningLabel->styleSheet() != style)
        m_fertilizerWarningLabel->setStyleSheet(style);
}

void InfoDetailPage::setAbnormalValue(const QString &value)
{
    m_abnormalValueLabel->setText(value);
}

// 刷新种箱状态及不足时的提示样式。
void InfoDetailPage::setRemainingStatus(const QString &value, bool insufficient)
{
    m_remainingValueLabel->setText(value);
    const QString style = QString(
        "#remainingStatusValue { background: transparent; border: none; color: %1;"
        "font-family: MiSans; font-weight: 380; font-size: 16px; }")
        .arg(insufficient ? "#EB292F" : value == "--" ? "#9DA2A8" : "#00B24A");
    if (m_remainingValueLabel->styleSheet() != style)
        m_remainingValueLabel->setStyleSheet(style);
}
