// 模块说明：作业模式详情页面及用户操作入口。
#include "language.h"
#include "modedetailpage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QScroller>
#include <QToolButton>

// 创建作业模式页面和相关操作。
ModeDetailPage::ModeDetailPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("modeDetailPage");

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

    QLabel *title = new QLabel(Language::text("模式选择"), titleBar);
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
    contentArea->setMinimumSize(260, 800);

    QVBoxLayout *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(12, 12, 12, 0);
    contentLayout->setSpacing(8);
    contentLayout->setAlignment(Qt::AlignTop);

    contentArea->setStyleSheet(
        "#contentArea {"
        "    background-color: transparent;"
        "    border: none;"
        "}"
        "#contentArea QToolButton {"
        "    background-color: rgba(243, 243, 243, 255);"
        "    border: none;"
        "    border-radius: 12px;"
        "    padding: 16px 12px;"
        "    color: rgba(17, 17, 17, 255);"
        "    font-family: MiSans;"
        "    font-size: 18px;"
        "    font-weight: 450;"
        "    text-align: left;"
        "}"
        "#contentArea QToolButton:checked {"
        "    border: 1px solid rgba(46, 137, 201, 255);"
        "}"
    );

    QToolButton *modeOneCard = new QToolButton(contentArea);
    modeOneCard->setObjectName("modeOneCard");
    modeOneCard->setFixedSize(236, 160);
    modeOneCard->setText("");
    modeOneCard->setCheckable(true);
    modeOneCard->setAutoExclusive(true);
    modeOneCard->setChecked(true);
    modeOneCard->setCursor(Qt::PointingHandCursor);

    QToolButton *modeTwoCard = new QToolButton(contentArea);
    modeTwoCard->setObjectName("modeTwoCard");
    modeTwoCard->setFixedSize(236, 160);
    modeTwoCard->setText("");
    modeTwoCard->setCheckable(true);
    modeTwoCard->setAutoExclusive(true);
    modeTwoCard->setCursor(Qt::PointingHandCursor);

    contentLayout->addWidget(modeOneCard);
    contentLayout->addWidget(modeTwoCard);

    contentScrollArea->setWidget(contentArea);

}
