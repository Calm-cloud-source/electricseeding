// 模块说明：轨迹颜色规则与界面语言等设置。
#include "language.h"
#include "settingsdetailpage.h"
#include "rulecard.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QButtonGroup>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScroller>
#include <QStringList>
#include <QToolButton>


// 创建轨迹规则和语言等设置控件。
SettingsDetailPage::SettingsDetailPage(QWidget *parent, const QString &languagePath)
    : QWidget(parent),
      m_ruleListLayout(nullptr),
      m_addButton(nullptr),
      m_ruleSummaryText(nullptr),
      m_shutdownColorSwatch(nullptr),
      m_shutdownColor("#9DA2A8")
{
    setObjectName("settingsDetailPage");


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

    QLabel *title = new QLabel(Language::text("设置"), titleBar);
    title->setObjectName("title");
    title->setFixedSize(180, 28);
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


    containerLayout->addWidget(titleBar);


    QScrollArea *contentScrollArea = new QScrollArea(this);
    contentScrollArea->setObjectName("contentScrollArea");
    contentScrollArea->setFixedSize(260, 596);

    contentScrollArea->setWidgetResizable(false);
    contentScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setStyleSheet(
        "#contentScrollArea {"
        "    background-color: rgba(255, 255, 255, 255);;"
        "    border: none;"
        "}"
    );

    QScroller::grabGesture(contentScrollArea->viewport(), QScroller::LeftMouseButtonGesture);


    QWidget *contentArea = new QWidget(contentScrollArea);
    contentArea->setObjectName("contentArea");
    contentArea->setStyleSheet(
        "#contentArea {"
        "    background-color: transparent;"
        "    border: none;"

        "}"
    );
    contentArea->setMinimumSize(260, 1000);

    QVBoxLayout *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(12, 12, 12, 0);
    contentLayout->setSpacing(8);
    contentLayout->setAlignment(Qt::AlignTop);

    QWidget *languageCard = new QWidget(contentArea);
    languageCard->setObjectName("languageCard");
    languageCard->setFixedWidth(236);
    languageCard->setStyleSheet(
        "#languageCard { background: #F3F7FA; border: 1px solid #D8E6EE; border-radius: 8px; }"
        "#languageCard QLabel { color: #263A4A; border: none; font-size: 15px; }"
        "#languageCard QPushButton { background: white; color: #267AB5; border: 1px solid #BBD5E4;"
        " border-radius: 7px; font-size: 16px; }"
        "#languageCard QPushButton:checked { background: #2E89C9; color: white; border-color: #2E89C9; }");
    QVBoxLayout *languageLayout = new QVBoxLayout(languageCard);
    languageLayout->setContentsMargins(10, 9, 10, 9);
    languageLayout->setSpacing(6);
    languageLayout->addWidget(new QLabel(Language::text("语言 / Language"), languageCard));
    QHBoxLayout *languageButtons = new QHBoxLayout;
    QButtonGroup *languageGroup = new QButtonGroup(languageCard);
    QPushButton *chinese = new QPushButton(QString::fromUtf8("中文"), languageCard);
    QPushButton *english = new QPushButton(QStringLiteral("English"), languageCard);
    chinese->setObjectName("languageChineseButton");
    english->setObjectName("languageEnglishButton");
    for (QPushButton *button : {chinese, english}) {
        button->setCheckable(true);
        button->setFixedHeight(40);
        languageGroup->addButton(button);
        languageButtons->addWidget(button);
    }
    const QString preferencePath = languagePath.isEmpty() ? Language::defaultPath() : languagePath;
    (Language::storedLanguage(preferencePath) == QLatin1String("en") ? english : chinese)->setChecked(true);
    languageLayout->addLayout(languageButtons);
    QLabel *languageHint = new QLabel(languageCard);
    languageHint->setObjectName("languageHint");
    languageHint->setWordWrap(true);
    languageHint->hide();
    languageLayout->addWidget(languageHint);
    const auto chooseLanguage = [languageHint, chinese, english, preferencePath](const QString &code) {
        if (!Language::save(code, preferencePath)) {
            (Language::storedLanguage(preferencePath) == QLatin1String("en") ? english : chinese)->setChecked(true);
            languageHint->setText(Language::text("无法写入配置"));
        } else {
            languageHint->setText(Language::text("语言已保存，重新打开 APP 后生效。"));
        }
        languageHint->show();
    };
    connect(chinese, &QPushButton::clicked, this, [chooseLanguage] { chooseLanguage(QStringLiteral("zh")); });
    connect(english, &QPushButton::clicked, this, [chooseLanguage] { chooseLanguage(QStringLiteral("en")); });
    contentLayout->addWidget(languageCard);

    QLabel *trajectoryTitle = new QLabel(Language::text("轨迹颜色"), contentArea);
    trajectoryTitle->setStyleSheet("color: #263A4A; font-size: 16px; font-weight: 600;");
    contentLayout->addWidget(trajectoryTitle);

    QWidget *ruleList = new QWidget(contentArea);
    ruleList->setObjectName("ruleList");
    ruleList->setFixedWidth(236);
    ruleList->setStyleSheet(
        "#ruleList {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: 1px solid rgba(0, 0, 0, 38);"
        "    border-radius: 8px;"
        "}"
        "#ruleList QToolButton {"
        "    background-color: transparent;"
        "    border-bottom-left-radius: 8px;"
        "    border-bottom-right-radius: 8px;"
        "    padding: 8px;"
        "    color: rgba(46, 137, 201, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 380;"
        "    font-style: normal;"
        "    text-align: center;"
        "}"
        "#ruleList QToolButton:hover,"
        "#ruleList QToolButton:pressed {"
        "    background-color: rgba(46, 137, 201, 25);"
        "}"
    );

    m_ruleListLayout = new QVBoxLayout(ruleList);
    m_ruleListLayout->setContentsMargins(1, 1, 1, 1);
    m_ruleListLayout->setSpacing(0);



    m_addButton = new QToolButton(ruleList);
    m_addButton->setObjectName("addTrackColorButton");
    m_addButton->setFixedSize(236, 56);
    m_addButton->setText(Language::text("+ 添加规则"));
    m_addButton->setCursor(Qt::PointingHandCursor);
    m_addButton->setFocusPolicy(Qt::NoFocus);
    m_ruleListLayout->addWidget(m_addButton);

    addRule(Language::text("规则1"), QColor("#00C817"), 1, 2);
    addRule(Language::text("规则2"), QColor("#FCB529"), 1, 0);
    addRule(Language::text("规则3"), QColor("#EB292F"), 1, 1);

    connect(m_addButton, &QToolButton::clicked, this, [this]() {
        addRule(Language::text("规则%1").arg(m_ruleCards.size() + 1),
                QColor("#2E89C9"), 0, 0);
        updateRuleSummary();
        emit rulesChanged();
    });

    contentLayout->addWidget(ruleList);

    QWidget *shutdownCard = new QWidget(contentArea);
    shutdownCard->setObjectName("shutdownCard");
    shutdownCard->setAttribute(Qt::WA_StyledBackground, true);
    shutdownCard->setFixedSize(236, 64);
    shutdownCard->setStyleSheet(
        "#shutdownCard {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: 1px solid rgba(0, 0, 0, 38);"
        "    border-radius: 8px;"
        "}"
        "#shutdownCard QLabel {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(17, 17, 17, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 380;"
        "}"
        "#shutdownCard #shutdownColorBox {"
        "    background-color: rgba(245, 245, 245, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "}"
        "#shutdownCard #shutdownColorSwatch {"
        "    background-color: rgba(157, 162, 168, 255);"
        "    border: none;"
        "    border-radius: 4px;"
        "}"
    );

    QHBoxLayout *shutdownCardLayout = new QHBoxLayout(shutdownCard);
    shutdownCardLayout->setContentsMargins(8, 8, 8, 8);
    shutdownCardLayout->setSpacing(4);

    QLabel *shutdownName = new QLabel(Language::text("备用颜色"), shutdownCard);
    shutdownName->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    QWidget *shutdownColorBox = new QWidget(shutdownCard);
    shutdownColorBox->setObjectName("shutdownColorBox");
    shutdownColorBox->setAttribute(Qt::WA_StyledBackground, true);
    shutdownColorBox->setFixedSize(48, 48);

    m_shutdownColorSwatch = new QLabel(shutdownColorBox);
    m_shutdownColorSwatch->setObjectName("shutdownColorSwatch");
    m_shutdownColorSwatch->setFixedSize(24, 24);
    m_shutdownColorSwatch->move(12, 12);

    shutdownCardLayout->addWidget(shutdownName);
    shutdownCardLayout->addStretch();
    shutdownCardLayout->addWidget(shutdownColorBox);
    contentLayout->addWidget(shutdownCard);

    QWidget *ruleSummary = new QWidget(contentArea);
    ruleSummary->setObjectName("ruleSummary");
    ruleSummary->setAttribute(Qt::WA_StyledBackground, true);
    ruleSummary->setFixedSize(236, Language::englishFlag() ? 200 : 120);
    ruleSummary->setStyleSheet(
        "#ruleSummary {"
        "    background-color: transparent;"
        "    border: none;"
        "}"
        "#ruleSummary QLabel {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(17, 17, 17, 255);"
        "    font-family: MiSans;"
        "    font-size: 16px;"
        "    font-weight: 380;"
        "    font-style: normal;"
        "}"
        "#ruleSummary #ruleSummaryTitle,"
        "#ruleSummary #ruleSummaryHint {"
        "    color: rgba(0, 0, 0, 153);"
        "    font-size: 14px;"
        "    font-weight: 380;"
        "}"
    );

    QVBoxLayout *ruleSummaryLayout = new QVBoxLayout(ruleSummary);
    ruleSummaryLayout->setContentsMargins(4, 8, 4, 4);
    ruleSummaryLayout->setSpacing(4);

    QLabel *ruleSummaryTitle = new QLabel(Language::text("规则说明"), ruleSummary);
    ruleSummaryTitle->setObjectName("ruleSummaryTitle");
    ruleSummaryTitle->setFixedHeight(16);
    ruleSummaryTitle->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    m_ruleSummaryText = new QLabel(ruleSummary);
    m_ruleSummaryText->setWordWrap(true);
    m_ruleSummaryText->setAlignment(Qt::AlignJustify | Qt::AlignVCenter);

    QLabel *ruleSummaryHint = new QLabel(
        Language::text("正常色取首条等于规则，无此规则用备用色；漏播只匹配小于，多播只匹配大于，同类规则按顺序匹配，未匹配画正常色。"), ruleSummary);
    ruleSummaryHint->setObjectName("ruleSummaryHint");
    ruleSummaryHint->setWordWrap(true);
    ruleSummaryHint->setAlignment(Qt::AlignJustify | Qt::AlignVCenter);

    ruleSummaryLayout->addWidget(ruleSummaryTitle);
    ruleSummaryLayout->addWidget(m_ruleSummaryText);
    ruleSummaryLayout->addWidget(ruleSummaryHint);
    contentLayout->addWidget(ruleSummary);

    contentScrollArea->setWidget(contentArea);


    containerLayout->addWidget(contentScrollArea);

    QWidget *actionBar = new QWidget(this);
    actionBar->setObjectName("actionBar");
    actionBar->setFixedSize(260, 88);
    actionBar->setStyleSheet(
        "#actionBar {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: none;"
        "    border-top: 1px solid rgba(0, 0, 0, 38);"
        "    border-bottom-left-radius: 12px;"
        "    border-bottom-right-radius: 12px;"
        "}"
        "#actionBar QPushButton {"
        "    border: 1px solid rgba(0, 0, 0, 38);"
        "    border-radius: 8px;"
        "    padding-left: 8px;"
        "    padding-right: 8px;"
        "    background-color: rgba(255, 255, 255, 255);"
        "    color: rgba(17, 17, 17, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 380;"
        "    font-style: normal;"
        "}"
        "#actionBar QPushButton:hover,"
        "#actionBar QPushButton:pressed {"
        "    background-color: rgba(46, 137, 201, 255);"
        "    color: rgba(255, 255, 255, 255);"
        "}"
    );

    QHBoxLayout *actionBarLayout = new QHBoxLayout(actionBar);
    actionBarLayout->setContentsMargins(16, 16, 16, 16);
    actionBarLayout->setSpacing(12);

    QPushButton *returnButton = new QPushButton(Language::text("返回"), actionBar);
    returnButton->setObjectName("returnButton");
    returnButton->setFixedSize(104, 56);
    connect(returnButton, &QPushButton::clicked,
            this, &SettingsDetailPage::returnRequested);

    QPushButton *saveButton = new QPushButton(Language::text("保存"), actionBar);
    saveButton->setObjectName("saveButton");
    saveButton->setFixedSize(104, 56);
    connect(saveButton, &QPushButton::clicked,
            this, &SettingsDetailPage::saveRequested);


    actionBarLayout->addWidget(returnButton);
    actionBarLayout->addWidget(saveButton);

    containerLayout->addWidget(actionBar);

    updateRuleSummary();
}

// 收集界面中的轨迹颜色规则。
QVector<TrajectoryColorRule> SettingsDetailPage::rules() const
{
    QVector<TrajectoryColorRule> result;
    result.reserve(m_ruleCards.size());
    for (const RuleCard *card : m_ruleCards) {
        result.append(card->rule());
    }
    return result;
}

// 返回停机状态使用的颜色。
QColor SettingsDetailPage::shutdownColor() const
{
    return m_shutdownColor;
}

// 将已有轨迹规则及备用颜色载入页面。
void SettingsDetailPage::setRules(const QVector<TrajectoryColorRule> &rules,
                                  const QColor &shutdownColor)
{
    for (RuleCard *card : m_ruleCards) {
        m_ruleListLayout->removeWidget(card);
        delete card;
    }
    m_ruleCards.clear();

    for (int index = 0; index < rules.size(); ++index) {
        const TrajectoryColorRule &rule = rules[index];
        addRule(Language::text("规则%1").arg(index + 1),
                rule.color, rule.value, rule.comparison);
    }

    if (shutdownColor.isValid()) {
        m_shutdownColor = shutdownColor;
    }
    m_shutdownColorSwatch->setStyleSheet(QString(
        "background-color: %1; border: none; border-radius: 4px;")
                                             .arg(m_shutdownColor.name()));
    updateRuleSummary();
}

// 在设置页增加一条轨迹颜色规则。
void SettingsDetailPage::addRule(const QString &name,
                                 const QColor &color,
                                 int value,
                                 int comparison)
{
    RuleCard *card = new RuleCard(
        name, color, value, comparison, m_addButton->parentWidget());
    m_ruleCards.append(card);
    m_ruleListLayout->insertWidget(m_ruleListLayout->count() - 1, card);

    connect(card, &RuleCard::ruleChanged, this, [this]() {
        updateRuleSummary();
        emit rulesChanged();
    });
    connect(card, &RuleCard::removalRequested,
            this, [this](RuleCard *removedCard) {
        m_ruleCards.removeOne(removedCard);
        updateRuleSummary();
        emit rulesChanged();
    });
}

// 刷新轨迹规则概览。
void SettingsDetailPage::updateRuleSummary()
{
    if (m_ruleSummaryText == nullptr) {
        return;
    }

    const QString symbols[] = {">", "<", "="};
    QStringList descriptions;
    for (int index = 0; index < m_ruleCards.size(); ++index) {
        const RuleCard *card = m_ruleCards[index];
        const QString symbol = symbols[qBound(0, card->comparison(), 2)];
        descriptions.append(
            Language::text("规则%1%2%3")
                .arg(index + 1)
                .arg(symbol)
                .arg(card->value()));
    }
    m_ruleSummaryText->setText(descriptions.join("·"));
}
