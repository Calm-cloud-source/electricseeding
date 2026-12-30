// 模块说明：侧边详情页面容器和页面切换。
#ifndef SIDEDETAILPANEL_H
#define SIDEDETAILPANEL_H

#include <QWidget>

class QStackedWidget;

class SideDetailPanel : public QWidget
{
public:
    explicit SideDetailPanel(QWidget *parent = nullptr);

    int activeButtonId() const;
    void setActiveButtonId(int id);
    int addPage(QWidget *page);
    void setCurrentPage(int index);

private:
    int m_activeButtonId;
    QStackedWidget *m_pages;
};

#endif
