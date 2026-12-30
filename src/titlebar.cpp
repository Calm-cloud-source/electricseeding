// 模块说明：窗口标题栏、导航和窗口操作按钮。
#include "language.h"
#include "titlebar.h"

#include <QDateTime>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QTimer>
#include <QToolButton>

namespace {
QIcon resourceIcon(const QString &fileName)
{
    return QIcon(":/images/" + fileName);
}
}

// 创建标题、页面导航以及最小化和关闭按钮。
TitleBar::TitleBar(QWidget *parent)
    : QWidget(parent),
      m_closeButton(new QToolButton(this)),
      m_minimizeButton(new QToolButton(this)),
      m_backHomeButton(new QToolButton(this)),
      m_applicationTitleLabel(new QLabel("YISU", this)),
      m_parameterTitleLabel(new QLabel(Language::text("播种机参数设置"), this)),
      m_dateTimeLabel(new QLabel(this))
{
    setObjectName("titleBar");
    setGeometry(0, 0, 1280, 48);
    setStyleSheet(
        "#titleBar {"
        "    background-color: #203136;"
        "    border: none;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "}");

    m_applicationTitleLabel->setObjectName("applicationTitleLabel");
    m_applicationTitleLabel->setGeometry(16, 0, 300, 48);
    m_applicationTitleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_applicationTitleLabel->setStyleSheet(
        "#applicationTitleLabel {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(255, 255, 255, 255);"
        "    font-family: 'Bebas Neue';"
        "    font-size: 28px;"
        "    font-weight: 400;"
        "    font-style: normal;"
        "}"
    );

    m_closeButton->setObjectName("closeButton");
    m_closeButton->setGeometry(1240, 8, 32, 32);
    m_closeButton->setText("×");
    m_closeButton->setAccessibleName(Language::text("关闭"));
    m_closeButton->setStyleSheet(
        "#closeButton {"
        "    background-color: #FF5F57;"
        "    border: none;"
        "    border-radius: 8px;"
        "    color: rgba(255, 255, 255, 255);"
        "    font-family: sans-serif;"
        "    font-size: 24px;"
        "    font-weight: 600;"
        "    padding: 0;"
        "}"
        "#closeButton:hover { background-color: #FF746D; }"
        "#closeButton:pressed { background-color: #E64B43; }"
    );

    m_minimizeButton->setObjectName("minimizeButton");
    m_minimizeButton->setGeometry(1200, 8, 32, 32);
    m_minimizeButton->setText("−");
    m_minimizeButton->setAccessibleName(Language::text("最小化"));
    m_minimizeButton->setStyleSheet(
        "#minimizeButton {"
        "    background-color: #FFBD2E;"
        "    border: none;"
        "    border-radius: 8px;"
        "    color: #30373C;"
        "    font-family: sans-serif;"
        "    font-size: 24px;"
        "    font-weight: 600;"
        "    padding: 0;"
        "}"
        "#minimizeButton:hover { background-color: #FFCA57; }"
        "#minimizeButton:pressed { background-color: #E0A321; }"
    );

    m_dateTimeLabel->setObjectName("dateTimeLabel");
    m_dateTimeLabel->setGeometry(960, 8, 216, 32);
    m_dateTimeLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_dateTimeLabel->setStyleSheet(
        "#dateTimeLabel {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(255, 255, 255, 255);"
        "    font-family: MiSans;"
        "    font-size: 16px;"
        "    font-weight: 520;"
        "    font-style: normal;"
        "}"
    );

    QLabel *dateTimeSeparator = new QLabel("|", this);
    dateTimeSeparator->setGeometry(1184, 8, 8, 32);
    dateTimeSeparator->setAlignment(Qt::AlignCenter);
    dateTimeSeparator->setStyleSheet(
        "background-color: transparent;"
        "border: none;"
        "color: rgba(255, 255, 255, 102);"
        "font-family: MiSans;"
        "font-size: 16px;"
        "font-weight: 380;"
    );

    const auto updateDateTime = [this]() {
        m_dateTimeLabel->setText(
            QLocale(QLocale::English, QLocale::UnitedStates).toString(
                QDateTime::currentDateTime(), "MM.dd.yyyy hh:mm AP"));
    };
    updateDateTime();

    QTimer *dateTimeTimer = new QTimer(this);
    dateTimeTimer->setInterval(1000);
    connect(dateTimeTimer, &QTimer::timeout, this, updateDateTime);
    dateTimeTimer->start();

    m_backHomeButton->setObjectName("backHomeButton");
    m_backHomeButton->move(8, 0);
    m_backHomeButton->setFixedSize(64, 48);
    m_backHomeButton->setText("");
    m_backHomeButton->setIcon(resourceIcon("return.png"));
    m_backHomeButton->setIconSize(QSize(40, 40));
    m_backHomeButton->setAccessibleName(Language::text("返回主界面"));
    m_backHomeButton->setStyleSheet(
        "#backHomeButton {"
        "    background-color: transparent;"
        "    border: none;"
        "}"
        "#backHomeButton:hover, #backHomeButton:pressed { background-color: transparent; }"
    );

    m_parameterTitleLabel->setObjectName("parameterTitleLabel");
    m_parameterTitleLabel->setGeometry(360, 0, 560, 48);
    m_parameterTitleLabel->setAlignment(Qt::AlignCenter);
    m_parameterTitleLabel->setStyleSheet(
        "#parameterTitleLabel {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(255, 255, 255, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 450;"
        "    font-style: normal;"
        "}"
    );
    setParameterNavigationVisible(false);
}

QToolButton *TitleBar::closeButton() const
{
    return m_closeButton;
}

QToolButton *TitleBar::minimizeButton() const
{
    return m_minimizeButton;
}

QToolButton *TitleBar::backHomeButton() const
{
    return m_backHomeButton;
}

// 根据页面状态显示或隐藏参数导航入口。
void TitleBar::setParameterNavigationVisible(bool visible)
{
    m_applicationTitleLabel->setVisible(!visible);
    m_backHomeButton->setVisible(visible);
    m_parameterTitleLabel->setVisible(visible);
}
