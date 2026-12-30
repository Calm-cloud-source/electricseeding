// 模块说明：株距调整与相关播种参数显示。
#include "language.h"
#include "plantspacingdetailpage.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QScrollArea>
#include <QScroller>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

const char *kBlue = "#2E89C9";
const char *kText = "#111111";
const char *kMutedText = "#999999";

QLabel *makeLabel(const QString &text, QWidget *parent, int fontSize = 16,
                  const QString &color = kText, int weight = 380)
{
    QLabel *label = new QLabel(text, parent);
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    label->setStyleSheet(QString(
        "background: transparent; border: none;"
        "color: %1; font-family: MiSans; font-size: %2px; font-weight: %3;"
    ).arg(color).arg(fontSize).arg(weight));
    return label;
}

QToolButton *makeStepButton(const QString &text, bool checked, QWidget *parent)
{
    QToolButton *button = new QToolButton(parent);
    button->setFixedSize(73, 40);
    button->setText(text);
    button->setCheckable(true);
    button->setAutoExclusive(true);
    button->setChecked(checked);
    button->setAccessibleName(Language::text("调节步长 ") + text + " cm");
    button->setCursor(Qt::PointingHandCursor);
    button->setStyleSheet(
        "QToolButton {"
        "    background-color: #F5F5F5; border: none; outline: none;"
        "    border-radius: 12px; color: #111111;"
        "    font-family: MiSans; font-size: 16px; font-weight: 450;"
        "}"
        "QToolButton:hover, QToolButton:focus { background-color: #E6F1F9; }"
        "QToolButton:checked {"
        "    background-color: #2E89C9; color: #FFFFFF;"
        "}"
        "QToolButton:checked:hover, QToolButton:checked:focus, QToolButton:pressed {"
        "    background-color: #2479B5; color: #FFFFFF;"
        "}"
    );
    return button;
}

QToolButton *makeAdjustButton(const QString &text, QWidget *parent)
{
    QToolButton *button = new QToolButton(parent);
    button->setFixedSize(114, 48);
    button->setText(text);
    button->setCursor(Qt::PointingHandCursor);
    button->setStyleSheet(
        "QToolButton {"
        "    background-color: #F5F5F5; border: none; outline: none;"
        "    border-radius: 12px; color: #2E89C9;"
        "    font-family: MiSans; font-size: 20px; font-weight: 450;"
        "}"
        "QToolButton:hover, QToolButton:focus { background-color: #E6F1F9; }"
        "QToolButton:pressed { background-color: #2E89C9; color: #FFFFFF; }"
        "QToolButton:disabled { background-color: #F5F5F5; color: #9DA2A8; }"
    );
    return button;
}

QWidget *makeComparisonCard(const QString &name, const QString &title, const QString &unit, QWidget *parent)
{
    QWidget *row = new QWidget(parent);
    row->setObjectName(name);
    row->setAttribute(Qt::WA_StyledBackground, true);
    row->setFixedHeight(80);
    row->setStyleSheet(QString(
        "#%1 {"
        "    background-color: #F5F5F5; border: none; border-radius: 12px;"
        "}"
    ).arg(name));
    QVBoxLayout *layout = new QVBoxLayout(row);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(8);

    QHBoxLayout *header = new QHBoxLayout;
    header->setSpacing(4);
    header->addWidget(makeLabel(title, row, 14, kText, 450));
    if (!unit.isEmpty()) {
        header->addWidget(makeLabel(unit, row, 12, kMutedText));
    }
    header->addStretch();
    QLabel *deltaLabel = makeLabel("", row, 13, kBlue, 450);
    deltaLabel->setObjectName("changeValue");
    deltaLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    header->addWidget(deltaLabel);
    layout->addLayout(header);

    QHBoxLayout *values = new QHBoxLayout;
    values->setSpacing(8);
    for (int i = 0; i < 2; ++i) {
        QLabel *value = makeLabel("", row, 24,
                                  i == 0 ? kText : kBlue, 450);
        value->setObjectName(i == 0 ? "beforeValue" : "afterValue");
        value->setAccessibleName(i == 0 ? Language::text("调整前") : Language::text("调整后"));
        values->addWidget(value, 1);
        if (i == 0) {
            QFrame *separator = new QFrame(row);
            separator->setFixedSize(1, 28);
            separator->setStyleSheet("background: #DDDDDD; border: none;");
            values->addWidget(separator, 0, Qt::AlignVCenter);
        }
    }
    layout->addLayout(values);
    return row;
}

} // namespace

// 创建株距调节控件与参数展示。
PlantSpacingDetailPage::PlantSpacingDetailPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("plantSpacingDetailPage");

    QVBoxLayout *containerLayout = new QVBoxLayout(this);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->setSpacing(0);

    QWidget *titleBar = new QWidget(this);
    titleBar->setObjectName("titleBar");
    titleBar->setFixedSize(260, 52);
    titleBar->setStyleSheet(
        "#titleBar {"
        "    background-color: rgba(46, 137, 201, 255);"
        "    border: none; border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "    border-top-left-radius: 12px; border-top-right-radius: 12px;"
        "}"
    );

    QHBoxLayout *titleLayout = new QHBoxLayout(titleBar);
    titleLayout->setContentsMargins(16, 12, 16, 12);
    titleLayout->setSpacing(10);
    QLabel *title = makeLabel(Language::text("株距"), titleBar, 20, "#FFFFFF", 520);
    title->setFixedSize(80, 28);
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
        "    background-color: #FFFFFF; border: none;"
        "    border-bottom-left-radius: 12px; border-bottom-right-radius: 12px;"
        "}"
    );
    QScroller::grabGesture(contentScrollArea->viewport(), QScroller::LeftMouseButtonGesture);

    QWidget *contentArea = new QWidget(contentScrollArea);
    contentArea->setObjectName("contentArea");
    contentArea->setStyleSheet("#contentArea { background: transparent; border: none; }");

    QVBoxLayout *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(12, 12, 12, 12);
    contentLayout->setSpacing(12);

    QWidget *targetCard = new QWidget(contentArea);
    targetCard->setObjectName("targetSpacingCard");
    targetCard->setAttribute(Qt::WA_StyledBackground, true);
    targetCard->setFixedHeight(104);
    targetCard->setStyleSheet(
        "#targetSpacingCard {"
        "    background-color: #EEF6FC; border: 1px solid #D6E8F5;"
        "    border-radius: 12px;"
        "}"
    );
    QVBoxLayout *overview = new QVBoxLayout(targetCard);
    overview->setContentsMargins(12, 10, 12, 10);
    overview->setSpacing(6);
    QHBoxLayout *targetHeader = new QHBoxLayout;
    targetHeader->setSpacing(4);
    targetHeader->addWidget(makeLabel(Language::text("目标株距"), targetCard, 14, "#666666"));
    targetHeader->addWidget(makeLabel("(cm)", targetCard, 12, kMutedText));
    targetHeader->addStretch();
    targetHeader->addWidget(makeLabel("0.1~6553.5", targetCard, 12, "#777777"));
    overview->addLayout(targetHeader);

    QHBoxLayout *targetRow = new QHBoxLayout;
    targetRow->setSpacing(6);
    m_targetSpacing = makeLabel("", targetCard, 36, kBlue, 450);
    m_targetSpacing->setObjectName("targetPlantSpacingValue");
    targetRow->addWidget(m_targetSpacing);
    targetRow->addStretch();

    QLabel *lastChange = makeLabel("", targetCard, 13, kBlue, 450);
    m_lastChange = lastChange;
    lastChange->setObjectName("lastSpacingChange");
    lastChange->setFixedSize(56, 28);
    lastChange->setAlignment(Qt::AlignCenter);
    lastChange->setStyleSheet(
        "#lastSpacingChange {"
        "    background-color: #DDEDF9; border: none; border-radius: 6px;"
        "    color: #2E89C9; font-family: MiSans; font-size: 13px; font-weight: 450;"
        "}"
    );
    targetRow->addWidget(lastChange, 0, Qt::AlignVCenter);
    overview->addLayout(targetRow);
    contentLayout->addWidget(targetCard);

    QVBoxLayout *quickStep = new QVBoxLayout;
    quickStep->setSpacing(8);

    QWidget *stepRow = new QWidget(contentArea);
    QHBoxLayout *stepLayout = new QHBoxLayout(stepRow);
    stepLayout->setContentsMargins(0, 0, 0, 0);
    stepLayout->setSpacing(8);
    QToolButton *halfStep = makeStepButton("0.5", false, stepRow);
    QToolButton *oneStep = makeStepButton("1.0", true, stepRow);
    QToolButton *twoStep = makeStepButton("2.0", false, stepRow);
    halfStep->setObjectName("halfSpacingStepButton");
    oneStep->setObjectName("oneSpacingStepButton");
    twoStep->setObjectName("twoSpacingStepButton");
    stepLayout->addWidget(halfStep);
    stepLayout->addWidget(oneStep);
    stepLayout->addWidget(twoStep);
    quickStep->addWidget(stepRow);

    QHBoxLayout *adjustRow = new QHBoxLayout;
    adjustRow->setSpacing(8);
    QToolButton *decrease = makeAdjustButton("- 1.0", contentArea);
    QToolButton *increase = makeAdjustButton("+ 1.0", contentArea);
    decrease->setObjectName("decreasePlantSpacingButton");
    increase->setObjectName("increasePlantSpacingButton");
    adjustRow->addWidget(decrease);
    adjustRow->addWidget(increase);
    quickStep->addLayout(adjustRow);
    contentLayout->addLayout(quickStep);

    for (QToolButton *step : {halfStep, oneStep, twoStep}) {
        connect(step, &QToolButton::clicked, this, [this, step, decrease, increase]() {
            m_stepTenthsCm = qRound(step->text().toDouble() * 10.0);
            decrease->setText("- " + step->text());
            increase->setText("+ " + step->text());
        });
    }
    connect(decrease, &QToolButton::clicked, this, [this]() {
        const int spacing = qMax(1, m_spacingTenthsCm - m_stepTenthsCm);
        if (spacing != m_spacingTenthsCm) emit spacingChangeRequested(spacing);
    });
    connect(increase, &QToolButton::clicked, this, [this]() {
        const int spacing = qMin(65535, m_spacingTenthsCm + m_stepTenthsCm);
        if (spacing != m_spacingTenthsCm) emit spacingChangeRequested(spacing);
    });

    QVBoxLayout *comparison = new QVBoxLayout;
    comparison->setSpacing(8);

    m_densityCard = makeComparisonCard("theoreticalDensityCard", Language::text("理论株数"), Language::text("(粒/ha)"), contentArea);
    m_singleRowCard = makeComparisonCard("singleRowCountCard", Language::text("单行100米"), Language::text("(粒)"), contentArea);
    comparison->addWidget(m_densityCard);
    comparison->addWidget(m_singleRowCard);
    contentLayout->addLayout(comparison);
    contentLayout->addStretch();

    contentScrollArea->setWidget(contentArea);
    // Keep the viewport and its content from covering the scroll area's rounded corners.
    contentArea->setAutoFillBackground(false);
    contentScrollArea->viewport()->setAutoFillBackground(false);
    containerLayout->addWidget(titleBar);
    containerLayout->addWidget(contentScrollArea);
    updateValues();
}

int PlantSpacingDetailPage::plantSpacingTenthsCm() const
{
    return m_spacingTenthsCm;
}

// 同步已应用的株距和行距。
void PlantSpacingDetailPage::setParameters(int spacingTenthsCm, double rowSpacingCm)
{
    const int spacing = qBound(1, spacingTenthsCm, 65535);
    if (rowSpacingCm <= 0.0) return;
    if (!m_parametersInitialized) {
        m_previousSpacingTenthsCm = m_spacingTenthsCm = spacing;
        m_previousRowSpacingCm = m_rowSpacingCm = rowSpacingCm;
        m_parametersInitialized = true;
    } else if (spacing != m_spacingTenthsCm || rowSpacingCm != m_rowSpacingCm) {
        m_previousSpacingTenthsCm = m_spacingTenthsCm;
        m_previousRowSpacingCm = m_rowSpacingCm;
        m_spacingTenthsCm = spacing;
        m_rowSpacingCm = rowSpacingCm;
    }
    updateValues();
}

// 根据车辆是否停车更新可调整状态。
void PlantSpacingDetailPage::setVehicleStopped(bool stopped)
{
    if (m_vehicleStopped == stopped) return;
    m_vehicleStopped = stopped;
    updateValues();
}

// 刷新当前株距及由它计算的显示值。
void PlantSpacingDetailPage::updateValues()
{
    m_targetSpacing->setText(QString::number(m_spacingTenthsCm / 10.0, 'f', 1));
    const int difference = m_spacingTenthsCm - m_previousSpacingTenthsCm;
    m_lastChange->setText((difference > 0 ? "+" : "") + QString::number(difference / 10.0, 'f', 1));
    m_lastChange->setAccessibleName(Language::text("上次变化 ") + m_lastChange->text() + " cm");
    findChild<QToolButton *>("decreasePlantSpacingButton")->setEnabled(m_vehicleStopped && m_spacingTenthsCm > 1);
    findChild<QToolButton *>("increasePlantSpacingButton")->setEnabled(m_vehicleStopped && m_spacingTenthsCm < 65535);
    const QLocale numbers(QLocale::English, QLocale::UnitedStates);
    const auto updateComparison = [&numbers](QWidget *card, double before, double after) {
        const qint64 previous = qRound64(before);
        const qint64 current = qRound64(after);
        card->findChild<QLabel *>("beforeValue")->setText(numbers.toString(previous));
        card->findChild<QLabel *>("afterValue")->setText(numbers.toString(current));
        card->findChild<QLabel *>("changeValue")->setText(
            (current > previous ? "+" : "") + numbers.toString(current - previous));
    };
    updateComparison(m_densityCard,
        10000.0 / ((m_previousRowSpacingCm / 100.0) * (m_previousSpacingTenthsCm / 1000.0)),
        10000.0 / ((m_rowSpacingCm / 100.0) * (m_spacingTenthsCm / 1000.0)));
    updateComparison(m_singleRowCard, 100000.0 / m_previousSpacingTenthsCm,
                     100000.0 / m_spacingTenthsCm);
}
