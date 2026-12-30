// 模块说明：播种轨迹颜色规则的编辑卡片。
#include "language.h"
#include "rulecard.h"
#include "parameterpage.h"

#include <QApplication>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QSpinBox>
#include <QTouchEvent>
#include <QVBoxLayout>

namespace {


QString colorSwatchStyle(const QColor &color)
{
    return QString(
               "background-color: rgba(%1, %2, %3, %4);"
               "border: none;"
               "border-radius: 4px;")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(color.alpha());
}

QString paletteItemStyle(bool selected)
{
    return QString(
        "QPushButton {"
        "    background-color: %1;"
        "    border: none;"
        "    border-radius: 4px;"
        "}"
        "QPushButton:hover {"
        "    background-color: rgba(46, 137, 201, 25);"
        "}")
        .arg(selected ? "rgba(46, 137, 201, 25)"
                      : "rgba(255, 255, 255, 255)");
}

QString comparisonItemStyle(bool selected)
{
    return QString(
        "QPushButton {"
        "    background-color: %1;"
        "    border: none;"
        "    color: rgba(17, 17, 17, 255);"
        "    font-family: MiSans;"
        "    font-size: 24px;"
        "    font-weight: 450;"
        "    font-style: normal;"
        "    text-align: center;"
        "    border-radius: 4px;"
        "}"
        "QPushButton:hover {"
        "    background-color: rgba(46, 137, 201, 25);"
        "}")
        .arg(selected ? "rgba(46, 137, 201, 25)"
                      : "rgba(255, 255, 255, 255)");
}

}

// 创建一条轨迹颜色规则的编辑控件。
RuleCard::RuleCard(const QString &name,
                   const QColor &color,
                   int value,
                   int comparison,
                   QWidget *parent)
    : QWidget(parent),
      m_name(name),
      m_color(color),
      m_value(value),
      m_comparison(comparison),
      m_valueSpinBox(nullptr)
{
    setObjectName("ruleCard");
    setFixedSize(236, 108);
    setStyleSheet(QString(
        "#ruleCard {"
        "    background-color: transparent;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "}"
        "#ruleCard QLabel {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(17, 17, 17, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 380;"
        "}"
        "#ruleCard #ruleValue {"
        "    color: rgba(17, 17, 17, 128);"
        "    font-size: 14px;"
        "    font-weight: 380;"
        "}"
        "#ruleCard #cardBottom {"
        "    background-color: transparent;"
        "    border: none;"
        "}"
        "#ruleCard #deleteButton {"
        "    background-color: transparent;"
        "    border: none;"
        "    border-radius: 4px;"
        "}"
        "#ruleCard #deleteButton:hover,"
        "#ruleCard #deleteButton:pressed {"
        "    background-color: rgba(0, 0, 0, 13);"
        "}"
        "#ruleCard #cmpButton {"
        "    background-color: rgba(245, 245, 245, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "    font-family: MiSans;"
        "    font-size: 24px;"
        "    font-weight: 450;"
        "}"
        "#ruleCard #colorButton {"
        "    background-color: rgba(245, 245, 245, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "}"
        "#ruleCard #valueSpinBox {"
        "    background-color: rgba(245, 245, 245, 255);"
        "    color: rgba(46, 137, 201, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "    font-family: MiSans;"
        "    font-size: 24px;"
        "    font-weight: 450;"
        "    font-style: normal;"
        "}"

    ));

    QVBoxLayout *cardLayout = new QVBoxLayout(this);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    QWidget *cardTop = new QWidget(this);
    cardTop->setFixedHeight(44);
    QHBoxLayout *topLayout = new QHBoxLayout(cardTop);

    QLabel *nameLabel = new QLabel(name, cardTop);
    nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    topLayout->addWidget(nameLabel);

    QPushButton *deleteButton = new QPushButton(cardTop);
    deleteButton->setObjectName("deleteButton");
    deleteButton->setFixedSize(28, 28);
    deleteButton->setIcon(QIcon(":/images/delete.png"));
    deleteButton->setIconSize(QSize(24, 24));
    deleteButton->setAccessibleName(Language::text("删除规则"));
    deleteButton->setCursor(Qt::PointingHandCursor);
    deleteButton->setFocusPolicy(Qt::NoFocus);
    topLayout->addWidget(deleteButton);

    connect(deleteButton, &QPushButton::clicked, this, [this]() {
        emit removalRequested(this);
        deleteLater();
    });

    QWidget *cardBottom = new QWidget(this);
    cardBottom->setObjectName("cardBottom");
    cardBottom->setFixedHeight(48);
    QHBoxLayout *bottomLayout = new QHBoxLayout(cardBottom);
    bottomLayout->setContentsMargins(0, 0, 0, 0);
    bottomLayout->setSpacing(12);

    QPushButton *cmpButton = new QPushButton(cardBottom);
    cmpButton->setObjectName("cmpButton");
    cmpButton->setFixedSize(48, 48);
    cmpButton->setCursor(Qt::PointingHandCursor);
    const QString comparisonSymbols[] = {">", "<", "="};
    const int initialComparison = qBound(0, m_comparison, 2);
    m_comparison = initialComparison;
    cmpButton->setText(comparisonSymbols[m_comparison]);
    bottomLayout->addWidget(cmpButton);

    connect(cmpButton, &QPushButton::clicked, this, [this, cmpButton]() {
        QWidget *comparisonPanel = createPopup(cmpButton, 72, 168);
        comparisonPanel->setObjectName("comparisonPanel");
        comparisonPanel->setStyleSheet(
            "#comparisonPanel {"
            "    background-color: rgba(255, 255, 255, 255);"
            "    border: 1px solid rgba(0, 0, 0, 38);"
            "    border-radius: 8px;"
            "}");

        QVBoxLayout *comparisonLayout = new QVBoxLayout(comparisonPanel);
        comparisonLayout->setContentsMargins(6, 10, 6, 10);
        comparisonLayout->setSpacing(8);

        const QString symbols[] = {">", "<", "="};
        for (int i = 0; i < 3; ++i) {
            QPushButton *symbolButton = new QPushButton(symbols[i], comparisonPanel);
            symbolButton->setFixedSize(60, 44);
            symbolButton->setCursor(Qt::PointingHandCursor);
            symbolButton->setStyleSheet(comparisonItemStyle(i == m_comparison));
            comparisonLayout->addWidget(symbolButton);

            const QString selectedSymbol = symbols[i];
            connect(symbolButton, &QPushButton::clicked, comparisonPanel,
                    [this, cmpButton, comparisonPanel, i, selectedSymbol]() {
                m_comparison = i;
                cmpButton->setText(selectedSymbol);
                emit ruleChanged();
                comparisonPanel->close();
            });
        }

        comparisonPanel->show();
        comparisonPanel->raise();
    });

    m_valueSpinBox = new QSpinBox(cardBottom);
    m_valueSpinBox->setObjectName("valueSpinBox");
    m_valueSpinBox->setFixedSize(100, 48);
    m_valueSpinBox->setRange(0, 255);
    m_valueSpinBox->setValue(value);
    m_value = m_valueSpinBox->value();
    m_valueSpinBox->setAlignment(Qt::AlignCenter);
    m_valueSpinBox->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_valueSpinBox->setReadOnly(true);
    m_valueSpinBox->installEventFilter(this);
    if (QLineEdit *editor = m_valueSpinBox->findChild<QLineEdit *>()) {
        editor->installEventFilter(this);
    }
    connect(m_valueSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, [this](int newValue) {
        m_value = newValue;
        emit ruleChanged();
    });
    
    bottomLayout->addWidget(m_valueSpinBox);

    QPushButton *colorButton = new QPushButton(cardBottom);
    colorButton->setObjectName("colorButton");
    colorButton->setFixedSize(48, 48);
    colorButton->setCursor(Qt::PointingHandCursor);

    QLabel *currentColorSwatch = new QLabel(colorButton);
    currentColorSwatch->setFixedSize(24, 24);
    currentColorSwatch->move(12, 12);
    currentColorSwatch->setAttribute(Qt::WA_TransparentForMouseEvents);
    currentColorSwatch->setStyleSheet(colorSwatchStyle(m_color));
    bottomLayout->addWidget(colorButton);

    connect(colorButton, &QPushButton::clicked, this,
            [this, colorButton, currentColorSwatch]() {
        QWidget *palette = createPopup(colorButton, 280, 112);
        palette->setObjectName("colorPalette");
        palette->setStyleSheet(
            "#colorPalette {"
            "    background-color: rgba(255, 255, 255, 255);"
            "    border: 1px solid rgba(0, 0, 0, 38);"
            "    border-radius: 8px;"
            "}"
            "#colorPalette QPushButton {"
            "    border: none;"
            "    border-radius: 4px;"
            "}");

        QGridLayout *paletteLayout = new QGridLayout(palette);
        paletteLayout->setContentsMargins(8, 8, 8, 8);
        paletteLayout->setHorizontalSpacing(16);
        paletteLayout->setVerticalSpacing(16);

        const QColor colors[] = {
            QColor("#00C817"), QColor("#FCB529"), QColor("#EB292F"),
            QColor("#8DDD0C"), QColor("#C98A00"), QColor("#C319EF"),
            QColor("#08B8B2"), QColor("#7165F4"), QColor("#2AB8ED"),
            QColor("#2E89C9")
        };

        for (int i = 0; i < 10; ++i) {
            QPushButton *colorItem = new QPushButton(palette);
            colorItem->setFixedSize(40, 40);
            colorItem->setCursor(Qt::PointingHandCursor);
            colorItem->setStyleSheet(paletteItemStyle(colors[i] == m_color));

            QLabel *swatch = new QLabel(colorItem);
            swatch->setFixedSize(24, 24);
            swatch->move(8, 8);
            swatch->setAttribute(Qt::WA_TransparentForMouseEvents);
            swatch->setStyleSheet(colorSwatchStyle(colors[i]));
            paletteLayout->addWidget(colorItem, i / 5, i % 5);

            const QColor selectedColor = colors[i];
            connect(colorItem, &QPushButton::clicked, palette,
                    [this, currentColorSwatch, palette, selectedColor]() {
                m_color = selectedColor;
                currentColorSwatch->setStyleSheet(colorSwatchStyle(m_color));
                emit ruleChanged();
                palette->close();
            });
        }

        palette->show();
        palette->raise();
    });

    cardLayout->addWidget(cardTop);
    cardLayout->addWidget(cardBottom);
    qApp->installEventFilter(this);
}

QWidget *RuleCard::createPopup(QWidget *anchor, int width, int height)
{
    if (m_popup) m_popup->close();
    QWidget *panel = new QWidget(window()); // 普通子控件，不使用Qt::Popup抓取输入。
    m_popup = panel;
    panel->setAttribute(Qt::WA_DeleteOnClose);
    panel->setFixedSize(width, height);
    connect(this, &QObject::destroyed, panel, &QWidget::close);
    QPoint position = anchor->mapTo(window(), QPoint(anchor->width() - width, anchor->height() + 8));
    if (position.y() + height > window()->height() - 8)
        position.setY(anchor->mapTo(window(), QPoint(0, -height - 8)).y());
    position.setX(qBound(8, position.x(), qMax(8, window()->width() - width - 8)));
    position.setY(qBound(8, position.y(), qMax(8, window()->height() - height - 8)));
    panel->move(position);
    return panel;
}

QString RuleCard::name() const
{
    return m_name;
}

QColor RuleCard::color() const
{
    return m_color;
}

int RuleCard::value() const
{
    return m_value;
}

int RuleCard::comparison() const
{
    return m_comparison;
}

// 汇总当前颜色、比较方式和阈值为一条规则。
TrajectoryColorRule RuleCard::rule() const
{
    return TrajectoryColorRule(m_color, m_value, m_comparison);
}

// 处理规则卡片中数值控件的输入事件。
bool RuleCard::eventFilter(QObject *watched, QEvent *event)
{
    if (m_popup && m_popup->isVisible()) {
        if (watched == this && event->type() == QEvent::Hide) m_popup->close();
        if (event->type() == QEvent::MouseButtonPress) {
            const auto *mouse = static_cast<QMouseEvent *>(event);
            if (!m_popup->rect().contains(m_popup->mapFromGlobal(mouse->globalPos()))) m_popup->close();
        } else if (event->type() == QEvent::TouchBegin) {
            const auto *touch = static_cast<QTouchEvent *>(event);
            if (!touch->touchPoints().isEmpty()
                && !m_popup->rect().contains(m_popup->mapFromGlobal(touch->touchPoints().first().screenPos().toPoint())))
                m_popup->close();
        }
    }
    QWidget *watchedWidget = qobject_cast<QWidget *>(watched);
    if (m_valueSpinBox
        && (watched == m_valueSpinBox
            || (watchedWidget && m_valueSpinBox->isAncestorOf(watchedWidget)))
        && event->type() == QEvent::MouseButtonRelease) {
        ParameterPage::openNumericKeypad(m_valueSpinBox);
        return true;
    }

    return QWidget::eventFilter(watched, event);
}
