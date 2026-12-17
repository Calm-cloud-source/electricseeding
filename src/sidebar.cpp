#include "sidebar.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QIcon>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
const QString kSidebarLabels[] = {
    "信息",
    "模式",
    "充种",
    "株距",
    "测速",
    "故障",
    "设置",
    "参数"
};

const char *kSidebarButtonNames[] = {
    "infoButton",
    "modeButton",
    "seedFillButton",
    "plantSpacingButton",
    "speedButton",
    "faultButton",
    "settingsButton",
    "paramsButton"
};

const char *kSidebarIcons[] = {
    "info.png", "mode.png", "charge.png", "spacing_default.png",
    "speed.png", "fault.png", "settings.png", "params.png"
};

const char *kSidebarSelectedIcons[] = {
    "info_selected.png", "mode_selected.png", "charge_selected.png",
    "spacing_selected.png", "speed_selected.png", "fault_selected.png",
    "settings_selected.png", "params_selected.png"
};
}

Sidebar::Sidebar(QWidget *parent)
    : QWidget(parent),
      m_buttonGroup(new QButtonGroup(this))
{
    setObjectName("sidebar");
    setGeometry(0, 48, 96, 752);
    setStyleSheet(
        "#sidebar {"
        "    background-color: rgba(0, 0, 0, 13);"
        "    border-right: 1px solid rgba(0, 0, 0, 51);"
        "}"
        "#sidebar QToolButton {"
        "    background-color: transparent;"
        "    border: none;"
        "}"
    );

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 0);
    layout->setSpacing(8);
    layout->setAlignment(Qt::AlignTop);

    m_buttonGroup->setExclusive(true);

    for (int i = 0; i < 8; ++i) {
        QToolButton *button = new QToolButton(this);
        button->setObjectName(kSidebarButtonNames[i]);
        button->setFixedSize(80, 80);
        button->setCheckable(true);
        button->setText("");
        button->setAccessibleName(kSidebarLabels[i]);

        QIcon icon;
        icon.addFile(":/images/" + QString(kSidebarIcons[i]),
                     QSize(80, 80), QIcon::Normal, QIcon::Off);
        icon.addFile(":/images/" + QString(kSidebarSelectedIcons[i]),
                     QSize(80, 80), QIcon::Normal, QIcon::On);
        button->setIcon(icon);
        button->setIconSize(QSize(80, 80));
        m_buttonGroup->addButton(button, i);

        m_buttons.append(button);
        layout->addWidget(button);
        if (i == 1) button->hide();
    }
}

QButtonGroup *Sidebar::buttonGroup() const
{
    return m_buttonGroup;
}

QToolButton *Sidebar::buttonAt(int index) const
{
    return m_buttons.value(index, nullptr);
}

QString Sidebar::labelAt(int index) const
{
    if (index < 0 || index >= m_buttons.size()) {
        return QString();
    }

    return kSidebarLabels[index];
}

void Sidebar::clearSelection()
{
    QAbstractButton *checkedButton = m_buttonGroup->checkedButton();
    if (checkedButton == nullptr) {
        return;
    }

    m_buttonGroup->setExclusive(false);
    checkedButton->setChecked(false);
    m_buttonGroup->setExclusive(true);
}
