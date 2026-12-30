// 模块说明：主界面、轨迹区域和各行电机卡片的显示与操作。
#ifndef MAINCONTENTWIDGET_H
#define MAINCONTENTWIDGET_H

#include "rulecard.h"

#include <QVector>
#include <QWidget>

class QColor;
class DemoControlPanel;
class QLabel;
class QScrollArea;
class QToolButton;
class SeedTrajectoryWidget;

class MainContentWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MainContentWidget(QWidget *parent = nullptr);

    void setDetailPanelVisible(bool visible);
    void setTrajectoryColorRules(const QVector<TrajectoryColorRule> &rules,
                                 const QColor &shutdownColor);
    void setControllerMotion(double speedKmh, bool seeding);
    void setDashboardSpeed(const QString &value);
    void setDashboardArea(const QString &value);
    void setDashboardPressure(const QString &value);
    void setSeedingParameters(int rows, double rowSpacingMeters, double plantSpacingMeters);
    bool markSeedingEvent(int row, quint8 value, quint16 code, quint8 sequence);
    void setMotorRowCount(int rowCount);
    void setAllMotorStartRequested(bool start);
    void invalidateMotorReports();
    void setMotorRpm(int motorIndex, quint16 rpm);
    void setMotorOnline(int motorIndex, bool online);
    void setMotorDirection(int motorIndex, bool forward);
    void setMotorSeedLow(int motorIndex, bool insufficient);
    void setMotorBlocked(int motorIndex, bool blocked);
    DemoControlPanel *demoControlPanel() const;

signals:
    void motorActionRequested(int motorIndex, quint8 action);
    void motorCoefficientSettingsRequested(int motorIndex);
    void motorVisibilityChanged(int motorIndex, bool visible);
    void seedingControlRequested(bool start);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateChildLayout();
    void updateMotorCard(int motorIndex);
    void updateAllMotorButtons();
    void updateSeedingRows();
    void updateScrollHint();

    SeedTrajectoryWidget *m_seedingTrackChart;
    DemoControlPanel *m_demoControlPanel;
    QToolButton *m_demoButton;
    QWidget *m_trajectoryFrameOverlay;
    QWidget *m_chartHeader;
    QWidget *m_dashboard;
    QLabel *m_dashboardSpeed;
    QLabel *m_dashboardArea;
    QLabel *m_dashboardPressure;
    QWidget *m_bottomBar;
    QScrollArea *m_bottomCardsScrollArea;
    QLabel *m_cardScrollHint;
    QWidget *m_rightBottomPanel;
    QToolButton *m_openAllButton;
    QToolButton *m_closeAllButton;
    QVector<QToolButton *> m_motorCards;
    QVector<quint16> m_motorRpms;
    QVector<int> m_motorOnline; // -1 未上报，0 离线，1 在线。
    QVector<int> m_motorForward; // -1 未知，0 反转或停止，1 正转。
    QVector<bool> m_motorSeedLow;
    QVector<bool> m_motorStartRequested; // 仅记录启停操作，用于下次点击切换，不代表实际运行状态。
    int m_motorRowCount;
};

#endif
