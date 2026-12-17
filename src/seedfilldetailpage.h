#ifndef SEEDFILLDETAILPAGE_H
#define SEEDFILLDETAILPAGE_H

#include <QWidget>
#include <QVector>

class QLabel;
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
    quint32 configuredMotorMask() const;
    QVector<QWidget *> m_cards;
    QVector<QLabel *> m_statusLabels;
    QVector<int> m_motorOnline;
    int m_machineState = -1; // 协议整机状态0~5，-1表示尚未收到有效状态。
    QToolButton *m_fillButton;
    QToolButton *m_clearButton;
    int m_rowCount;
};

#endif
