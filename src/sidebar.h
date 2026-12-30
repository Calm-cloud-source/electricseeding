// 模块说明：主界面侧边导航按钮及选中状态。
#ifndef SIDEBAR_H
#define SIDEBAR_H

#include <QList>
#include <QString>
#include <QWidget>

class QButtonGroup;
class QToolButton;

class Sidebar : public QWidget
{
public:
    explicit Sidebar(QWidget *parent = nullptr);

    QButtonGroup *buttonGroup() const;
    QToolButton *buttonAt(int index) const;
    QString labelAt(int index) const;
    void clearSelection();

private:
    QButtonGroup *m_buttonGroup;
    QList<QToolButton *> m_buttons;
};

#endif
