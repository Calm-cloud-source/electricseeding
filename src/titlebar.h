#ifndef TITLEBAR_H
#define TITLEBAR_H

#include <QWidget>

class QToolButton;
class QLabel;

class TitleBar : public QWidget
{
public:
    explicit TitleBar(QWidget *parent = nullptr);

    QToolButton *closeButton() const;
    QToolButton *minimizeButton() const;
    QToolButton *backHomeButton() const;
    void setParameterNavigationVisible(bool visible);

private:
    QToolButton *m_closeButton;
    QToolButton *m_minimizeButton;
    QToolButton *m_backHomeButton;
    QLabel *m_applicationTitleLabel;
    QLabel *m_parameterTitleLabel;
    QLabel *m_dateTimeLabel;
};

#endif
