#include "sidedetailpanel.h"

#include <QStackedWidget>
#include <QVBoxLayout>

SideDetailPanel::SideDetailPanel(QWidget *parent)
    : QWidget(parent),
      m_activeButtonId(-1),
      m_pages(new QStackedWidget(this))
{
    setObjectName("sideDetailPanel");
    setGeometry(96, 48, 276, 752);
    setStyleSheet(
        "#sideDetailPanel {"
        "    background-color: #E4ECE7;"
        "    border-right: 1px solid #C4D4C9;"
        "}"
    );

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(0);

    m_pages->setObjectName("sideDetailPages");
    layout->addWidget(m_pages, 1);

    hide();
}

int SideDetailPanel::activeButtonId() const
{
    return m_activeButtonId;
}

void SideDetailPanel::setActiveButtonId(int id)
{
    m_activeButtonId = id;
}

int SideDetailPanel::addPage(QWidget *page)
{
    return m_pages->addWidget(page);
}

void SideDetailPanel::setCurrentPage(int index)
{
    m_pages->setCurrentIndex(index);
}
