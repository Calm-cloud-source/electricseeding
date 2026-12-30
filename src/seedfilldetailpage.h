// 模块说明：充种操作、行状态及计时进度界面。
#ifndef SEEDFILLDETAILPAGE_H
#define SEEDFILLDETAILPAGE_H

#include <QWidget>
#include <QElapsedTimer>
#include <QVector>

class QLabel;
class QProgressBar;
class QTimer;
class QToolButton;

class SeedFillDetailPage : public QWidget
{
    Q_OBJECT

public:
    explicit SeedFillDetailPage(QWidget *parent = nullptr);
    void setRowCount(int rowCount);
    void setMotorVisible(int motorIndex, bool visible);
    void setMotorStatus(int motorIndex, bool online, bool forward);
    void setMachineState(int state);
    void resetFeedback();

signals:
    void seedActionRequested(quint32 motorMask, quint8 action);

private:
    void updateFillControls();
    void startFillProgress();
    void updateFillProgress();
    void hideFillProgress();
    quint32 configuredMotorMask() const;
    QVector<QWidget *> m_cards;
    QVector<QLabel *> m_statusLabels;
    QVector<int> m_motorOnline;
    int m_machineState = -1; // 协议整机状态0~5，-1表示尚未收到有效状态。
    QToolButton *m_fillButton;
    QToolButton *m_clearButton;
    QWidget *m_fillProgressOverlay;
    QLabel *m_fillProgressTitle;
    QLabel *m_fillProgressDetail;
    QProgressBar *m_fillProgressBar;
    QTimer *m_fillProgressTimer;
    QTimer *m_fillProgressDismissTimer;
    QElapsedTimer m_fillProgressElapsed;
    int m_rowCount;
};

#endif
