// 模块说明：播种参数编辑、触屏输入和参数保存请求。
#include "language.h"
#include "parameterpage.h"

#include <QApplication>
#include <QIcon>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPixmap>
#include <QPushButton>
#include <QSharedPointer>
#include <QSignalBlocker>
#include <QSize>
#include <QSpinBox>
#include <QToolButton>
#include <QTouchEvent>
#include <QVBoxLayout>

namespace {

class ParameterNumberPad : public QWidget
{
public:
    explicit ParameterNumberPad(QWidget *parent)
        : QWidget(parent)
    {
        // 使用主窗口内的键盘，避免设备上独立Popup不可见却接管全部触摸。
        qApp->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (isVisible() && event->type() == QEvent::MouseButtonPress) {
            const auto *mouse = static_cast<QMouseEvent *>(event);
            if (!rect().contains(mapFromGlobal(mouse->globalPos()))) close();
        } else if (isVisible() && event->type() == QEvent::TouchBegin) {
            const auto *touch = static_cast<QTouchEvent *>(event);
            if (!touch->touchPoints().isEmpty()
                && !rect().contains(mapFromGlobal(touch->touchPoints().first().screenPos().toPoint()))) close();
        }
        return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(QColor(0, 0, 0, 38), 1.0));
        painter.setBrush(Qt::white);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);
    }
};

QIcon resourceIcon(const QString &fileName)
{
    return QIcon(":/images/" + fileName);
}

QLabel *makeParameterLabel(const QString &text,
                           QWidget *parent,
                           int fontSize,
                           const QString &color,
                           int weight)
{
    QLabel *label = new QLabel(text, parent);
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    label->setStyleSheet(QString(
        "background-color: transparent;"
        "border: none;"
        "color: %1;"
        "font-family: MiSans;"
        "font-size: %2px;"
        "font-weight: %3;"
    ).arg(color).arg(fontSize).arg(weight));
    return label;
}

QToolButton *makeAdjustButton(const QString &objectName,
                              const QString &iconName,
                              const QString &accessibleName,
                              QWidget *parent)
{
    QToolButton *button = new QToolButton(parent);
    button->setObjectName(objectName);
    button->setFixedSize(48, 48);
    button->setIcon(resourceIcon(iconName));
    button->setIconSize(QSize(24, 24));
    button->setAccessibleName(accessibleName);
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::NoFocus);
    return button;
}

QWidget *makeParameterCard(const QString &name,
                           const QString &unit,
                           QWidget *parent,
                           bool decimal = false)
{
    QWidget *parameterCard = new QWidget(parent);
    parameterCard->setObjectName("parameterCard");
    parameterCard->setAttribute(Qt::WA_StyledBackground, true);
    parameterCard->setFixedSize(344, 100);
    parameterCard->setStyleSheet(
        "#parameterCard {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: 1px solid rgba(0, 0, 0, 38);"
        "    border-radius: 12px;"
        "}"
    );

    QVBoxLayout *parameterCardLayout = new QVBoxLayout(parameterCard);
    parameterCardLayout->setContentsMargins(0, 0, 0, 0);
    parameterCardLayout->setSpacing(0);

    QWidget *parameterCardHeader = new QWidget(parameterCard);
    parameterCardHeader->setObjectName("parameterCardHeader");
    parameterCardHeader->setFixedSize(344, 44);
    parameterCardHeader->setStyleSheet(
        "#parameterCardHeader {"
        "    background-color: transparent;"
        "    border: none;"
        "    border-radius: 16px;"
        "}"
    );

    QHBoxLayout *parameterCardHeaderLayout = new QHBoxLayout(parameterCardHeader);
    parameterCardHeaderLayout->setContentsMargins(8, 0, 8, 0);
    parameterCardHeaderLayout->setSpacing(8);

    QLabel *parameterNameLabel = makeParameterLabel(
        name, parameterCardHeader, 20, "rgba(17, 17, 17, 255)", 330);
    parameterNameLabel->setMinimumWidth(40);
    parameterCardHeaderLayout->addWidget(parameterNameLabel);

    if (!unit.isEmpty()) {
        QLabel *parameterUnitLabel = makeParameterLabel(
            unit, parameterCardHeader, 16, "rgba(153, 153, 153, 255)", 330);
        parameterCardHeaderLayout->addWidget(parameterUnitLabel);
    }
    parameterCardHeaderLayout->addStretch();

    QWidget *parameterCardControls = new QWidget(parameterCard);
    parameterCardControls->setObjectName("parameterCardControls");
    parameterCardControls->setFixedSize(344, 56);
    parameterCardControls->setStyleSheet(
        "#parameterCardControls {"
        "    background-color: transparent;"
        "    border: none;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "    border-bottom-left-radius: 12px;"
        "    border-bottom-right-radius: 12px;"
        "}"
        "#parameterCardControls QToolButton {"
        "    background-color: rgba(245, 245, 245, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "}"
        "#parameterCardControls QToolButton:hover {"
        "    background-color: rgba(230, 241, 249, 255);"
        "}"
        "#parameterCardControls QToolButton:pressed {"
        "    background-color: rgba(221, 237, 249, 255);"
        "}"
    );

    QHBoxLayout *parameterCardControlsLayout = new QHBoxLayout(parameterCardControls);
    parameterCardControlsLayout->setContentsMargins(8, 0, 8, 8);
    parameterCardControlsLayout->setSpacing(12);

    QToolButton *decreaseButton = makeAdjustButton(
        "parameterDecreaseButton", "sub.png", name + Language::text("减少"), parameterCardControls);

    QAbstractSpinBox *parameterValueSpinBox = decimal
        ? static_cast<QAbstractSpinBox *>(new QDoubleSpinBox(parameterCardControls))
        : static_cast<QAbstractSpinBox *>(new QSpinBox(parameterCardControls));
    parameterValueSpinBox->setObjectName("parameterValueSpinBox");
    parameterValueSpinBox->setFixedSize(208, 48);
    if (decimal) {
        QDoubleSpinBox *box = static_cast<QDoubleSpinBox *>(parameterValueSpinBox);
        box->setDecimals(1);
        box->setRange(0.0, 9999.0);
        box->setSingleStep(0.1);
    } else {
        static_cast<QSpinBox *>(parameterValueSpinBox)->setRange(0, 9999);
    }
    parameterValueSpinBox->setAlignment(Qt::AlignCenter);
    parameterValueSpinBox->setButtonSymbols(QAbstractSpinBox::NoButtons);
    parameterValueSpinBox->setReadOnly(true);
    parameterValueSpinBox->setFocusPolicy(Qt::NoFocus);
    parameterValueSpinBox->setStyleSheet(
        "#parameterValueSpinBox {"
        "    background-color: rgba(245, 245, 245, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "    color: rgba(46, 137, 201, 255);"
        "    font-family: MiSans;"
        "    font-size: 24px;"
        "    font-weight: 450;"
        "    font-style: normal;"
        "}"
    );

    QToolButton *increaseButton = makeAdjustButton(
        "parameterIncreaseButton", "add.png", name + Language::text("增加"), parameterCardControls);

    parameterCardControlsLayout->addWidget(decreaseButton);
    parameterCardControlsLayout->addWidget(parameterValueSpinBox);
    parameterCardControlsLayout->addWidget(increaseButton);

    QObject::connect(decreaseButton, &QToolButton::clicked, parameterValueSpinBox, [parameterValueSpinBox]() {
        if (QDoubleSpinBox *decimalBox = qobject_cast<QDoubleSpinBox *>(parameterValueSpinBox)) {
            decimalBox->setValue(decimalBox->value() - decimalBox->singleStep());
        } else {
            QSpinBox *integerBox = static_cast<QSpinBox *>(parameterValueSpinBox);
            integerBox->setValue(integerBox->value() - integerBox->singleStep());
        }
    });
    QObject::connect(increaseButton, &QToolButton::clicked, parameterValueSpinBox, [parameterValueSpinBox]() {
        if (QDoubleSpinBox *decimalBox = qobject_cast<QDoubleSpinBox *>(parameterValueSpinBox)) {
            decimalBox->setValue(decimalBox->value() + decimalBox->singleStep());
        } else {
            QSpinBox *integerBox = static_cast<QSpinBox *>(parameterValueSpinBox);
            integerBox->setValue(integerBox->value() + integerBox->singleStep());
        }
    });

    parameterCardLayout->addWidget(parameterCardHeader);
    parameterCardLayout->addWidget(parameterCardControls);
    return parameterCard;
}

} // namespace

// 创建播种参数输入控件与保存入口。
ParameterPage::ParameterPage(QWidget *parent)
    : QWidget(parent),
    m_sidePanel(new QWidget(this)),
    m_rowSpacing(nullptr),
    m_rowCount(nullptr),
    m_width(nullptr),
    m_plantSpacing(nullptr),
    m_holes(nullptr)
{
    setObjectName("parameterSettingsPage");
    setGeometry(0, 48, 1280, 752);
    setStyleSheet(
        "#parameterSettingsPage {"
        "    background-color: rgba(244, 244, 244, 255);"
        "}"
    );

    QWidget *parameterMainPanel = new QWidget(this);
    parameterMainPanel->setObjectName("parameterMainPanel");
    parameterMainPanel->setGeometry(8, 8, 888, 736);
    parameterMainPanel->setStyleSheet(
        "#parameterMainPanel {"
        "    background-color: rgba(244, 244, 244, 255);"
        "    border: 3px solid rgba(255, 255, 255, 255);"
        "    border-radius: 12px;"
        "}"
        "#parameterMainPanel QLabel {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: #30373C;"
        "    font-family: MiSans;"
        "    font-size: 24px;"
        "    font-weight: 450;"
        "}"
    );

    QVBoxLayout *parameterMainLayout = new QVBoxLayout(parameterMainPanel);
    parameterMainLayout->setContentsMargins(0, 0, 0, 0);
    parameterMainLayout->setSpacing(0);

    QLabel *parameterSeederImage = new QLabel(parameterMainPanel);
    parameterSeederImage->setObjectName("parameterSeederImage");
    parameterSeederImage->setFixedSize(888, 736);
    parameterSeederImage->setAlignment(Qt::AlignCenter);
    parameterSeederImage->setScaledContents(true);

    QPixmap seederPixmap(":/images/seeder.png");
    parameterSeederImage->setPixmap(seederPixmap);
    parameterMainLayout->addWidget(parameterSeederImage);

    QWidget *parameterSidePanel = m_sidePanel;
    parameterSidePanel->setObjectName("parameterSidePanel");
    parameterSidePanel->setGeometry(904, 0, 376, 752);
    parameterSidePanel->setStyleSheet(
        "#parameterSidePanel {"
        "    background-color: transparent;"
        "    border-left: 1px solid rgba(0, 0, 0, 38);"
        "}"
    );

    QVBoxLayout *parameterSideLayout = new QVBoxLayout(parameterSidePanel);
    parameterSideLayout->setContentsMargins(8, 8, 8, 8);
    parameterSideLayout->setSpacing(10);

    QWidget *parameterContainer = new QWidget(parameterSidePanel);
    parameterContainer->setObjectName("parameterContainer");
    parameterContainer->setAttribute(Qt::WA_StyledBackground, true);
    parameterContainer->setFixedSize(360, 736);
    parameterContainer->setStyleSheet(
        "#parameterContainer {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border-radius: 12px;"
        "}"
    );
    parameterSideLayout->addWidget(parameterContainer);

    QVBoxLayout *parameterContainerLayout = new QVBoxLayout(parameterContainer);
    parameterContainerLayout->setContentsMargins(0, 0, 0, 0);
    parameterContainerLayout->setSpacing(0);

    QWidget *parameterSideBar = new QWidget(parameterContainer);
    parameterSideBar->setObjectName("parameterSideBar");
    parameterSideBar->setFixedSize(360, 52);
    parameterSideBar->setStyleSheet(
        "#parameterSideBar {"
        "    background-color: rgba(46, 137, 201, 255);"
        "    border: none;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "    border-top-left-radius: 12px;"
        "    border-top-right-radius: 12px;"
        "}"
    );

    QHBoxLayout *parameterSideBarLayout = new QHBoxLayout(parameterSideBar);
    parameterSideBarLayout->setContentsMargins(16, 12, 16, 12);
    parameterSideBarLayout->setSpacing(10);

    QLabel *parameterSideBarTitle = new QLabel(Language::text("参数"), parameterSideBar);
    parameterSideBarTitle->setObjectName("parameterSideBarTitle");
    parameterSideBarTitle->setFixedSize(40, 28);
    parameterSideBarTitle->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    parameterSideBarTitle->setStyleSheet(
        "#parameterSideBarTitle {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(255, 255, 255, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 520;"
        "    font-style: normal;"
        "}"
    );
    parameterSideBarLayout->addWidget(parameterSideBarTitle);
    parameterSideBarLayout->addStretch();

    parameterContainerLayout->addWidget(parameterSideBar);
    parameterContainerLayout->addSpacing(8);

    QWidget *rowSpacingCard = makeParameterCard(Language::text("行距"), "(cm)", parameterContainer, true);
    m_rowSpacing = rowSpacingCard->findChild<QDoubleSpinBox *>();
    rowSpacingCard->findChild<QToolButton *>("parameterDecreaseButton")->setEnabled(false);
    rowSpacingCard->findChild<QToolButton *>("parameterIncreaseButton")->setEnabled(false);
    parameterContainerLayout->addWidget(rowSpacingCard, 0, Qt::AlignHCenter);
    parameterContainerLayout->addSpacing(8);
    QWidget *rowCountCard = makeParameterCard(Language::text("行数"), Language::text("(行)"), parameterContainer);
    m_rowCount = rowCountCard->findChild<QSpinBox *>();
    m_rowCount->setRange(1, 18);
    parameterContainerLayout->addWidget(rowCountCard, 0, Qt::AlignHCenter);
    parameterContainerLayout->addSpacing(8);
    QWidget *widthCard = makeParameterCard(Language::text("宽幅"), "(cm)", parameterContainer);
    m_width = widthCard->findChild<QSpinBox *>();
    m_width->setRange(1, 9999);
    parameterContainerLayout->addWidget(widthCard, 0, Qt::AlignHCenter);
    parameterContainerLayout->addSpacing(8);
    QWidget *plantSpacingCard = makeParameterCard(Language::text("株距"), "(cm)", parameterContainer, true);
    m_plantSpacing = plantSpacingCard->findChild<QDoubleSpinBox *>();
    m_plantSpacing->setRange(0.1, 6553.5);
    parameterContainerLayout->addWidget(plantSpacingCard, 0, Qt::AlignHCenter);
    parameterContainerLayout->addSpacing(8);
    QWidget *holesCard = makeParameterCard(Language::text("种盘穴数"), Language::text("(穴)"), parameterContainer);
    m_holes = holesCard->findChild<QSpinBox *>();
    m_holes->setRange(1, 65535);
    parameterContainerLayout->addWidget(holesCard, 0, Qt::AlignHCenter);
    parameterContainerLayout->addStretch();

    for (QAbstractSpinBox *box : {static_cast<QAbstractSpinBox *>(m_rowCount),
                                   static_cast<QAbstractSpinBox *>(m_width),
                                   static_cast<QAbstractSpinBox *>(m_plantSpacing),
                                   static_cast<QAbstractSpinBox *>(m_holes)}) {
        box->installEventFilter(this);
        box->findChild<QLineEdit *>()->installEventFilter(this);
    }

    QWidget *parameterActionBar = new QWidget(parameterContainer);
    parameterActionBar->setObjectName("parameterActionBar");
    parameterActionBar->setFixedSize(360, 88);
    parameterActionBar->setStyleSheet(
        "#parameterActionBar {"
        "    background-color: transparent;"
        "    border: none;"
        "    border-top: 1px solid rgba(0, 0, 0, 38);"
        "}"
        "#parameterActionBar QPushButton {"
        "    border: 1px solid rgba(0, 0, 0, 38);"
        "    border-radius: 8px;"
        "    padding-left: 32px;"
        "    padding-right: 32px;"
        "    background-color: rgba(255, 255, 255, 255);"
        "    color: rgba(17, 17, 17, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 380;"
        "    font-style: normal;"
        "}"
        "#parameterActionBar QPushButton:pressed {"
        "    background-color: rgba(46, 137, 201, 255);"
        "    color: rgba(255, 255, 255, 255);"
        "}"
    );

    QHBoxLayout *parameterActionBarLayout = new QHBoxLayout(parameterActionBar);
    parameterActionBarLayout->setContentsMargins(16, 16, 16, 16);
    parameterActionBarLayout->setSpacing(12);

    QPushButton *restoreDefaultsButton = new QPushButton(Language::text("恢复默认"), parameterActionBar);
    restoreDefaultsButton->setObjectName("restoreDefaultsButton");
    restoreDefaultsButton->setFixedSize(158, 56);

    QPushButton *saveParametersButton = new QPushButton(Language::text("保存参数"), parameterActionBar);
    saveParametersButton->setObjectName("saveParametersButton");
    saveParametersButton->setFixedSize(158, 56);

    parameterActionBarLayout->addWidget(restoreDefaultsButton);
    parameterActionBarLayout->addWidget(saveParametersButton);
    parameterContainerLayout->addWidget(parameterActionBar);

    connect(m_width, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &ParameterPage::updateRowSpacing);
    connect(m_rowCount, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &ParameterPage::updateRowSpacing);
    connect(m_plantSpacing, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            this, [this]() { emit plantSpacingChanged(plantSpacingTenthsCm()); });
    connect(restoreDefaultsButton, &QPushButton::clicked, this, &ParameterPage::restoreDefaults);
    connect(saveParametersButton, &QPushButton::clicked, this, &ParameterPage::saveRequested);
    setParameters(480, 8, 200, 24);

    hide();
}

// 将页面参数恢复为预设值，并发出保存请求。
void ParameterPage::restoreDefaults()
{
    setParameters(480, 8, 200, 24);
    emit saveRequested();
}

QWidget *ParameterPage::sidePanel() const
{
    return m_sidePanel;
}

int ParameterPage::widthCm() const { return m_width->value(); }
int ParameterPage::rowCount() const { return m_rowCount->value(); }
int ParameterPage::plantSpacingTenthsCm() const { return qRound(m_plantSpacing->value() * 10); }
int ParameterPage::holesPerRotation() const { return m_holes->value(); }
double ParameterPage::rowSpacingCm() const { return double(widthCm()) / rowCount(); }

// 按 0.1 厘米单位同步株距输入框。
void ParameterPage::setPlantSpacingTenthsCm(int spacingTenthsCm)
{
    m_plantSpacing->setValue(spacingTenthsCm / 10.0);
}

// 将当前应用的参数载入编辑控件。
void ParameterPage::setParameters(int widthCm, int rowCount, int spacingTenthsCm, int holes)
{
    m_width->setValue(widthCm);
    m_rowCount->setValue(rowCount);
    setPlantSpacingTenthsCm(spacingTenthsCm);
    m_holes->setValue(holes);
    updateRowSpacing();
}

// 按宽幅与行数计算并刷新行距。
void ParameterPage::updateRowSpacing()
{
    m_rowSpacing->setValue(rowSpacingCm());
    emit rowSpacingChanged(rowSpacingCm());
}

// 拦截需要触屏数字键盘的输入事件。
bool ParameterPage::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonRelease) {
        QAbstractSpinBox *box = qobject_cast<QAbstractSpinBox *>(watched);
        if (box == nullptr) {
            QLineEdit *editor = qobject_cast<QLineEdit *>(watched);
            box = editor != nullptr
                ? qobject_cast<QAbstractSpinBox *>(editor->parentWidget()) : nullptr;
        }
        if (box != nullptr) {
            openNumericKeypad(box);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

// 为当前数值输入框打开数字键盘。
void ParameterPage::openNumericKeypad(QAbstractSpinBox *box)
{
    QWidget *window = box->window();
    QWidget *numberPad = new ParameterNumberPad(window);
    numberPad->setAttribute(Qt::WA_DeleteOnClose);
    numberPad->setObjectName("numberPad");
    QDoubleSpinBox *decimalBox = qobject_cast<QDoubleSpinBox *>(box);
    numberPad->setFixedSize(208, decimalBox ? 272 : 220);
    numberPad->setStyleSheet(
        "#numberPad QPushButton { background-color: white; border: none; border-radius: 4px;"
        " color: #111; font-family: MiSans; font-size: 24px; font-weight: 450; }"
        "#numberPad QPushButton:hover, #numberPad QPushButton:pressed {"
        " background-color: rgba(46, 137, 201, 25); }");

    QGridLayout *keys = new QGridLayout(numberPad);
    keys->setContentsMargins(6, 10, 6, 10);
    keys->setHorizontalSpacing(8);
    keys->setVerticalSpacing(8);
    const QString labels[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "←", "0", "OK"};
    const QString originalText = decimalBox
        ? QString::number(decimalBox->value(), 'f', decimalBox->decimals())
        : QString::number(static_cast<QSpinBox *>(box)->value());
    const QSharedPointer<QString> input(new QString(originalText));
    const QSharedPointer<bool> replaceOnDigit(new bool(true));
    QPointer<QAbstractSpinBox> target(box);
    QPointer<QLineEdit> editor(box->findChild<QLineEdit *>());
    QPushButton *confirm = new QPushButton("OK", numberPad);
    const double minimum = decimalBox ? decimalBox->minimum()
        : static_cast<QSpinBox *>(box)->minimum();
    const double maximum = decimalBox ? decimalBox->maximum()
        : static_cast<QSpinBox *>(box)->maximum();
    const auto validInput = [input, minimum, maximum, decimalBox]() {
        bool valid = false;
        const double value = input->toDouble(&valid);
        const int pointIndex = input->indexOf('.');
        return valid && value >= minimum && value <= maximum
            && (pointIndex < 0 || (decimalBox
                && input->size() - pointIndex - 1 <= decimalBox->decimals()));
    };
    const auto refreshDraft = [input, editor, confirm, validInput]() {
        if (editor) {
            const QSignalBlocker blocker(editor.data());
            editor->setText(*input);
        }
        confirm->setEnabled(validInput());
    };
    connect(numberPad, &QObject::destroyed, box,
            [target, editor, decimalBox]() {
        if (target && editor) {
            const QSignalBlocker blocker(editor.data());
            editor->setText(decimalBox
                ? decimalBox->textFromValue(decimalBox->value())
                : QString::number(static_cast<QSpinBox *>(target.data())->value()));
        }
    });
    for (int index = 0; index < 12; ++index) {
        QPushButton *key = labels[index] == "OK"
            ? confirm : new QPushButton(labels[index], numberPad);
        key->setFixedSize(60, 44);
        key->setCursor(Qt::PointingHandCursor);
        key->setFocusPolicy(Qt::NoFocus);
        keys->addWidget(key, index / 3, index % 3);
        connect(key, &QPushButton::clicked, numberPad,
                [numberPad, input, replaceOnDigit, target, decimalBox, key, validInput, refreshDraft]() {
            if (!target || !target->isEnabled()) {
                numberPad->close();
                return;
            }
            if (key->text() == "OK") {
                if (!validInput()) {
                    return;
                }
                if (decimalBox) {
                    decimalBox->setValue(input->toDouble());
                } else {
                    static_cast<QSpinBox *>(target.data())->setValue(input->toInt());
                }
                numberPad->close();
                return;
            }
            if (key->text() == "←") {
                input->chop(1);
            } else {
                if (*replaceOnDigit) {
                    input->clear();
                }
                input->append(key->text());
            }
            *replaceOnDigit = false;
            refreshDraft();
        });
    }
    if (decimalBox) {
        QPushButton *point = new QPushButton(".", numberPad);
        point->setFixedSize(60, 44);
        point->setFocusPolicy(Qt::NoFocus);
        keys->addWidget(point, 4, 1);
        connect(point, &QPushButton::clicked, numberPad, [input, replaceOnDigit, refreshDraft]() {
            if (*replaceOnDigit) {
                input->clear();
            }
            *replaceOnDigit = false;
            if (!input->contains('.')) {
                if (input->isEmpty()) {
                    *input = "0";
                }
                input->append('.');
            }
            refreshDraft();
        });
    }
    connect(box, &QObject::destroyed, numberPad, &QWidget::close);
    QPoint popupPosition = box->mapTo(window,
        QPoint(box->width() - numberPad->width(), box->height() + 8));
    const QRect available = window->rect().adjusted(8, 8, -8, -8);
    if (popupPosition.y() + numberPad->height() > available.bottom()) {
        popupPosition.setY(box->mapTo(window, QPoint(0, -numberPad->height() - 8)).y());
    }
    popupPosition.setX(qBound(available.left(), popupPosition.x(),
                               available.right() - numberPad->width() + 1));
    popupPosition.setY(qBound(available.top(), popupPosition.y(),
                               available.bottom() - numberPad->height() + 1));
    numberPad->move(popupPosition);
    numberPad->show();
    numberPad->raise();
}
