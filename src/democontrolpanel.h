#ifndef DEMOCONTROLPANEL_H
#define DEMOCONTROLPANEL_H

#include <QWidget>

class QLabel;
class QSlider;
class QTimer;
class QToolButton;
class QSpinBox;

class DemoControlPanel : public QWidget
{
    Q_OBJECT

public:
    explicit DemoControlPanel(QWidget *parent = nullptr);

    bool implementRaised() const;
    void raiseImplement();
    void setImplementLoweringEnabled(bool enabled);
    void setRefillEnabled(bool enabled);
    int steeringAngle() const;
    // Signed ground speed: negative means reversing, independent of steering.
    int speedKmh() const;
    void requestStop();
    void setMotionState(int speedKmh, int steeringDegrees);
    void setPermissionLevel(int level);

signals:
    void permissionChangeRequested(int level);
    void emergencyStopRequested();
    void implementRaisedChanged(bool raised);
    void motionStateChanged(int speedKmh, int steeringDegrees);
    void steeringResetRequested();
    void seedRefillRequested(quint32 count);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void updateSpeedBubble();

    QToolButton *m_permissionButtons[3] = {};
    QToolButton *m_raiseButton;
    QToolButton *m_lowerButton;
    QSlider *m_steeringSlider;
    QToolButton *m_resetSteeringButton;
    QSlider *m_speedSlider;
    QWidget *m_speedBubble;
    QLabel *m_speedDirection;
    QLabel *m_speedValue;
    QTimer *m_bubbleTimer;
    QSpinBox *m_seedCount;
    QToolButton *m_refillButton;
};

#endif
